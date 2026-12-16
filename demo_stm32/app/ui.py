"""Giao diện PySide6: bốn màn hình, phím tắt thanh ghi, đo hiệu năng (kế hoạch mục 4.1, 4.2, 4.5).

Luồng giao diện không đọc/ghi cổng COM: dữ liệu đến qua hub.ui (lấy 10 lần/giây),
việc có chờ (lệnh SPI, áp dụng cấu hình, đo trễ, quét) chạy trên một luồng nền `self.bg`.
"""
import queue
import time
from concurrent.futures import ThreadPoolExecutor

from PySide6.QtCore import Qt, QTimer
from PySide6.QtGui import QFont
from PySide6.QtWidgets import (QApplication, QButtonGroup, QCheckBox, QComboBox, QDoubleSpinBox, QFileDialog,
                               QGridLayout, QGroupBox, QHBoxLayout, QLabel, QLineEdit, QMainWindow, QMessageBox,
                               QPlainTextEdit, QPushButton, QRadioButton, QSplitter, QTableWidget,
                               QTableWidgetItem, QVBoxLayout, QWidget)

import ports
import regs
from runner import (CSV_COLS, Conf, Hub, Runner, apply_config, fault_break, fault_hold, fault_parity,
                    rts_required, save_csv)

try:
    import pyqtgraph as pg
except ImportError:                     # thiếu pyqtgraph: vẫn chạy, chỉ không có đồ thị
    pg = None

MAX_LINES = 5000
MEASURE_LINES_NOTE = "đang đo, hiển thị rút gọn"
FRAMES = [f"{n}{p}{s}" for n in (8, 7) for s in (1, 2) for p in "NEO"]   # FT232RL: chỉ 7 và 8 bit
GREEN, RED, GREY = "#2e7d32", "#c62828", "#9e9e9e"


def now_text(t=None) -> str:
    t = time.time() if t is None else t
    return time.strftime("%H:%M:%S", time.localtime(t)) + f".{int(t * 1000) % 1000:03d}"


def spin(lo, hi, val, suffix=""):
    """Ô số nguyên: đặt min/max trước value để value không bị kẹp theo giới hạn mặc định."""
    w = QDoubleSpinBox()
    w.setDecimals(0)
    w.setRange(lo, hi)
    w.setValue(val)
    w.setSuffix(suffix)
    return w


def timer(parent, ms, fn):
    t = QTimer(parent)
    t.setInterval(ms)
    t.timeout.connect(fn)
    return t


def show_bytes(data: bytes, hex_mode: bool) -> str:
    if hex_mode:
        return data.hex(" ").upper()
    return regs.show_text(data)


class Lamp(QLabel):
    """Đèn tròn có chữ."""

    def __init__(self, text):
        super().__init__(f"● {text}")
        self.set(None)

    def set(self, on):
        color = GREY if on is None else (GREEN if on else RED)
        self.setStyleSheet(f"color: {color}; font-weight: bold;")


# =====================================================================
class Pane(QGroupBox):
    """Một màn hình log: ASCII/HEX, giờ, Xóa, Lưu log, tối đa 5000 dòng. Có thể kèm ô nhập."""

    def __init__(self, title, with_input=False, filters=None):
        super().__init__(title)
        lay = QVBoxLayout(self)
        bar = QHBoxLayout()
        self.hex = QCheckBox("HEX")
        self.stamp = QCheckBox("giờ")
        self.stamp.setChecked(True)
        self.filters = {}
        for key, text in (filters or []):
            cb = QCheckBox(text)
            cb.setChecked(True)
            self.filters[key] = cb
            bar.addWidget(cb)
        clear, save = QPushButton("Xóa"), QPushButton("Lưu log")
        clear.clicked.connect(self.clear)
        save.clicked.connect(self.save)
        for w in (self.hex, self.stamp):
            bar.addWidget(w)
        bar.addStretch()
        # Màn hình nhận (② ④) đếm byte đã nhận: gửi N byte ở ① / ③ thì so được ngay có đủ N không.
        self.count = None if with_input else QLabel()
        if self.count is not None:
            self.count.setFont(QFont("Consolas", 9, QFont.Bold))
            bar.addWidget(self.count)
        bar.addWidget(clear)
        bar.addWidget(save)
        lay.addLayout(bar)
        self.view = QPlainTextEdit()
        self.view.setReadOnly(True)
        self.view.setMaximumBlockCount(MAX_LINES)
        self.view.setFont(QFont("Consolas", 9))
        lay.addWidget(self.view)
        self.pending = bytearray()      # byte chờ in ở lần flush tới
        self.total = 0
        self.text = regs.TextView()     # giữ nửa chữ UTF-8 bị cắt giữa hai lần nhận
        self._show_count()
        if with_input:
            row = QHBoxLayout()
            self.edit = QLineEdit()
            self.edit.setPlaceholderText("dữ liệu gửi...")
            self.in_hex = QComboBox()
            self.in_hex.addItems(["ASCII", "HEX"])
            self.send_btn, self.file_btn = QPushButton("Gửi"), QPushButton("File")
            self.repeat = QCheckBox("Lặp (ms)")
            self.period = spin(10, 60000, 500)
            for w in (self.edit, self.in_hex, self.send_btn, self.file_btn, self.repeat, self.period):
                row.addWidget(w)
            lay.addLayout(row)

    def _show_count(self):
        if self.count is not None:
            self.count.setText(f"Đã nhận: {self.total} byte")

    def clear(self):
        """Nút Xóa: xóa log và đưa bộ đếm byte về 0."""
        self.view.clear()
        self.pending = bytearray()
        self.total = 0
        self.text.reset()
        self._show_count()

    def want(self, key) -> bool:
        cb = self.filters.get(key)
        return cb is None or cb.isChecked()

    def line(self, text, t=None):
        self.view.appendPlainText((now_text(t) + "  " if self.stamp.isChecked() else "") + text)

    def data(self, data: bytes):
        self.pending += data
        self.total += len(data)

    def flush(self, measuring: bool):
        """In dữ liệu dồn lại. Khi đo chỉ in một dòng mỗi lần (10 dòng/giây), bộ đo vẫn nhận đủ."""
        if not self.pending:
            return
        data, self.pending = bytes(self.pending), bytearray()
        self._show_count()
        if measuring:
            self.line(f"{show_bytes(data[:16], self.hex.isChecked())} ... (+{len(data)} byte, "
                      f"tổng {self.total})  [{MEASURE_LINES_NOTE}]")
            return
        for i in range(0, len(data), 32):
            chunk = data[i:i + 32]
            if self.hex.isChecked():
                self.line(show_bytes(chunk, True))
            else:
                text = self.text.feed(chunk)
                if text:                    # mẩu chỉ có nửa chữ: chờ mẩu sau
                    self.line(text)

    def save(self):
        path, _ = QFileDialog.getSaveFileName(self, "Lưu log", self.title() + ".txt", "Text (*.txt)")
        if path:
            with open(path, "w", encoding="utf-8") as f:
                f.write(self.view.toPlainText())


# =====================================================================
class MainWindow(QMainWindow):
    def __init__(self, sim=False, drop=0.0, flip=0.0):
        super().__init__()
        self.setWindowTitle("Demo APB-UART: STM32F103 + FPGA" + ("  [GIẢ LẬP]" if sim else ""))
        self.sim = sim
        if sim:
            self.hw = ports.SimHw(drop=drop, flip=flip)
            uart, stm = ports.SimUart(self.hw), ports.SimStm(self.hw)
        else:
            self.hw = None
            uart, stm = ports.UartPort(), ports.StmPort()
        self.hub = Hub(uart, stm)
        self.hub.start()
        self.runner = Runner(self.hub)
        self.pool = ThreadPoolExecutor(max_workers=1)     # việc có chờ chạy tuần tự trên một luồng nền
        self.done = queue.Queue()
        self.hold = False
        self.plot_t0 = time.monotonic()
        self.plot_data = {"A": [], "B": []}
        self._history_shown = 0
        self._build()
        self._refresh_ports()
        timer(self, 100, self._tick).start()            # lấy dữ liệu 10 lần/giây
        timer(self, 50, self._cts_tick).start()         # đèn PC CTS: 20 mẫu/giây
        timer(self, 2000, self._verify_tick).start()

    # ---------- dựng giao diện ----------
    def _build(self):
        root = QWidget()
        main = QVBoxLayout(root)
        self.setCentralWidget(root)

        # Hàng 1: cổng và đèn
        top = QHBoxLayout()
        self.uart_cb, self.stm_cb = QComboBox(), QComboBox()
        self.uart_btn, self.stm_btn = QPushButton("Kết nối"), QPushButton("Kết nối")
        self.uart_lamp, self.stm_lamp = Lamp(""), Lamp("")
        refresh = QPushButton("↻")
        refresh.clicked.connect(self._refresh_ports)
        self.uart_btn.clicked.connect(self._toggle_uart)
        self.stm_btn.clicked.connect(self._toggle_stm)
        self.cts_lamp = Lamp("PC CTS")
        self.pin_lamps = {k: Lamp(k) for k in ("rx_done", "tx_done", "irq", "parity")}
        for w in (QLabel("FT232RL:"), self.uart_cb, self.uart_btn, self.uart_lamp, QLabel("   STM32:"), self.stm_cb,
                  self.stm_btn, self.stm_lamp, refresh, QLabel("   "), self.cts_lamp, *self.pin_lamps.values()):
            top.addWidget(w)
        top.addStretch()
        main.addLayout(top)

        # Hàng 2: cấu hình
        cfg = QHBoxLayout()
        self.baud_cb = QComboBox()
        self.baud_cb.addItems([str(b) for b in regs.BAUD])
        self.baud_cb.setCurrentText("115200")
        self.bits_cb, self.par_cb, self.stop_cb = QComboBox(), QComboBox(), QComboBox()
        self.bits_cb.addItems(["8", "7"])
        self.par_cb.addItems(["N", "E", "O"])
        self.stop_cb.addItems(["1", "2"])
        self.rts_cb = QCheckBox("RTS/CTS")
        self.baud_cb.currentTextChanged.connect(self._baud_changed)
        self.apply_btn = QPushButton("Áp dụng cho PC + IP")
        self.apply_btn.clicked.connect(self._apply)
        self.badge = QLabel("PC ≠ IP")
        for w in (QLabel("Cấu hình: Baud"), self.baud_cb, QLabel("Data"), self.bits_cb, QLabel("Parity"), self.par_cb,
                  QLabel("Stop"), self.stop_cb, self.rts_cb, self.apply_btn, self.badge):
            cfg.addWidget(w)
        cfg.addStretch()
        main.addLayout(cfg)

        # Bốn màn hình: mỗi hàng một chiều truyền
        self.p1 = Pane("① UART: PC gửi (vào rx của IP)  —  Chiều A: PC → IP → STM32", with_input=True)
        self.p4 = Pane("④ STM32: nhận về (đọc RXDATA, trả lời lệnh)",
                       filters=[("data", "dữ liệu"), ("reply", "trả lời lệnh"), ("err", "lỗi")])
        self.p3 = Pane("③ STM32: gửi đi (dữ liệu TX, lệnh thanh ghi)  —  Chiều B: STM32 → IP → PC", with_input=True)
        self.p2 = Pane("② UART: PC nhận (từ tx của IP)")
        self.panes = (self.p1, self.p2, self.p3, self.p4)
        grid = QGridLayout()
        grid.addWidget(self.p1, 0, 0)
        grid.addWidget(self.p4, 0, 1)
        grid.addWidget(self.p3, 1, 0)
        grid.addWidget(self.p2, 1, 1)
        gw = QWidget()
        gw.setLayout(grid)
        self.p1.send_btn.clicked.connect(lambda: self._send_text(self.p1))
        self.p3.send_btn.clicked.connect(lambda: self._send_text(self.p3))
        self.p1.file_btn.clicked.connect(lambda: self._send_file(self.p1))
        self.p3.file_btn.clicked.connect(lambda: self._send_file(self.p3))
        self.rep1 = timer(self, 500, lambda: self._send_text(self.p1, quiet=True))
        self.rep3 = timer(self, 500, lambda: self._send_text(self.p3, quiet=True))
        self.p1.repeat.toggled.connect(lambda on: self._repeat(self.rep1, self.p1, on))
        self.p3.repeat.toggled.connect(lambda on: self._repeat(self.rep3, self.p3, on))

        # Phím tắt
        sc = QHBoxLayout()
        self.sc_widgets = []

        def btn(text, fn):
            b = QPushButton(text)
            b.clicked.connect(fn)
            sc.addWidget(b)
            self.sc_widgets.append(b)
            return b
        btn("Đọc STAT", lambda: self._xfer(regs.read(regs.STAT)))
        btn("Đọc tất cả", self._read_all)
        btn("Soft reset", self._soft_reset)
        self.sc_baud = QComboBox()
        self.sc_baud.addItems([str(b) for b in regs.BAUD])
        btn("Ghi BAUD", lambda: self._xfer(regs.write(regs.BAUD_REG, regs.BAUD[int(self.sc_baud.currentText())])))
        sc.addWidget(self.sc_baud)
        self.sc_frame = QComboBox()
        self.sc_frame.addItems(FRAMES)
        btn("Ghi khung", self._write_frame)
        sc.addWidget(self.sc_frame)
        self.sc_ier = QComboBox()
        self.sc_ier.addItems([f"0x{v:X} {regs.bits_text(v, regs.IER_BITS)}" for v in range(8)])
        self.sc_ier.setCurrentIndex(4)
        btn("Ghi IER", lambda: self._xfer(regs.write(regs.IER, self.sc_ier.currentIndex())))
        sc.addWidget(self.sc_ier)
        btn("TX on/off", lambda: self._toggle_cfg_bit(0x20))
        btn("RX on/off", lambda: self._toggle_cfg_bit(0x40))
        self.hold_btn = btn("HOLD RX", self._toggle_hold)
        self.hold_btn.setCheckable(True)
        self.sc_widgets += [self.sc_baud, self.sc_frame, self.sc_ier]
        sc.addStretch()
        sc2 = QHBoxLayout()
        self.raw = QLineEdit()
        self.raw.setPlaceholderText("Khung SPI tự nhập: 7 byte HEX, vd 10 00 00 00 00 00 00")
        raw_btn = QPushButton("Gửi khung SPI")
        raw_btn.clicked.connect(self._send_raw)
        self.usb_cb = QCheckBox("Hiện khung USB")
        self.usb_cb.toggled.connect(lambda on: setattr(self.hub, "show_usb", on))
        self.sc_widgets += [self.raw, raw_btn]
        for w in (self.raw, raw_btn, self.usb_cb):
            sc2.addWidget(w)
        if self.sim:
            sw0 = QCheckBox("SW0 (giả lập: chặn phát)")
            sw0.toggled.connect(lambda on: setattr(self.hw, "sw0", on))
            sc2.addWidget(sw0)
        sc2.addStretch()

        # Hiệu năng
        perf = QGroupBox("Hiệu năng")
        pl = QVBoxLayout(perf)
        r1 = QHBoxLayout()
        self.dir_group = QButtonGroup(self)
        self.dir_btns = {}
        for i, (key, text) in enumerate((("A", "Chiều A"), ("B", "Chiều B"), ("AB", "Song công"))):
            rb = QRadioButton(text)
            self.dir_group.addButton(rb, i)
            self.dir_btns[key] = rb
            r1.addWidget(rb)
        self.dir_btns["A"].setChecked(True)
        self.secs = spin(1, 36000, 10, " s")
        self.start_btn, self.stop_btn = QPushButton("Bắt đầu"), QPushButton("Dừng")
        self.reset_btn, self.csv_btn = QPushButton("Reset số đo"), QPushButton("Lưu CSV")
        self.sweep_btn, self.lat_btn = QPushButton("Quét tự động"), QPushButton("Đo trễ 1 byte")
        self.sweep_all = QCheckBox("quét cả 12 khung")
        self.force = QCheckBox("Vẫn chạy (cố ý overrun)")
        self.f_par, self.f_brk, self.f_hold = QPushButton("Parity lệch"), QPushButton("BREAK"), QPushButton("HOLD không RTS")
        self.start_btn.clicked.connect(self._start)
        self.stop_btn.clicked.connect(self._stop)
        self.reset_btn.clicked.connect(self._reset)
        self.csv_btn.clicked.connect(self._save_csv)
        self.sweep_btn.clicked.connect(self._sweep)
        self.lat_btn.clicked.connect(self._latency)
        self.f_par.clicked.connect(lambda: self._fault(lambda c: fault_parity(self.hub, c)))
        self.f_brk.clicked.connect(lambda: self._fault(lambda c: fault_break(self.hub)))
        self.f_hold.clicked.connect(lambda: self._fault(lambda c: fault_hold(self.hub, c)))
        for w in (self.secs, self.start_btn, self.stop_btn, self.reset_btn, self.csv_btn, self.sweep_btn,
                  self.sweep_all, self.lat_btn, self.force, QLabel(" Gây lỗi:"), self.f_par, self.f_brk, self.f_hold):
            r1.addWidget(w)
        r1.addStretch()
        pl.addLayout(r1)
        r2 = QHBoxLayout()
        self.metrics = QTableWidget(0, 3)
        self.metrics.setHorizontalHeaderLabels(["Thông số", "Chiều A", "Chiều B"])
        self.metrics.verticalHeader().hide()
        r2.addWidget(self.metrics, 2)
        if pg is not None:
            self.plot = pg.PlotWidget(title="Throughput tức thời (byte/s)")
            self.plot.addLegend()
            self.curves = {"A": self.plot.plot(pen="c", name="A"), "B": self.plot.plot(pen="m", name="B")}
            r2.addWidget(self.plot, 3)
        pl.addLayout(r2)
        self.hist = QTableWidget(0, len(CSV_COLS))
        self.hist.setHorizontalHeaderLabels(CSV_COLS)
        pl.addWidget(QLabel("Lịch sử các lần đo"))
        pl.addWidget(self.hist)

        split = QSplitter(Qt.Vertical)
        split.addWidget(gw)
        sw = QWidget()
        sl = QVBoxLayout(sw)
        sl.setContentsMargins(0, 0, 0, 0)
        sl.addLayout(sc)
        sl.addLayout(sc2)
        sl.addWidget(perf)
        split.addWidget(sw)
        main.addWidget(split)
        self.status = self.statusBar()

        # Mọi phần tử đổi được bằng nút bị khóa khi đo, trừ Dừng (task A5).
        self.lock_widgets = [self.uart_cb, self.stm_cb, self.uart_btn, self.stm_btn, self.baud_cb, self.bits_cb,
                             self.par_cb, self.stop_cb, self.rts_cb, self.apply_btn, self.p1.send_btn,
                             self.p1.file_btn, self.p3.send_btn, self.p3.file_btn, self.secs, self.start_btn,
                             self.reset_btn, self.csv_btn, self.sweep_btn, self.sweep_all, self.lat_btn, self.force,
                             self.f_par, self.f_brk, self.f_hold, *self.dir_btns.values(), *self.sc_widgets]
        self.stop_btn.setEnabled(False)

    # ---------- tiện ích ----------
    def bg(self, fn, *args, done=None):
        """Chạy fn trên luồng nền; done(kết_quả) hoặc báo lỗi chạy lại trên luồng giao diện."""
        def job():
            try:
                self.done.put((done, fn(*args), None))
            except Exception as e:
                self.done.put((done, None, e))
        self.pool.submit(job)

    def msg(self, text):
        self.status.showMessage(text, 8000)

    def conf_from_ui(self) -> Conf:
        return Conf(int(self.baud_cb.currentText()), int(self.bits_cb.currentText()), self.par_cb.currentText(),
                    int(self.stop_cb.currentText()), self.rts_cb.isChecked())

    def nbits(self) -> int:
        return (self.hub.conf or self.conf_from_ui()).nbits

    def need(self, uart=False, stm=False) -> bool:
        if uart and not self.hub.uart.is_open:
            self.msg("Chưa kết nối FT232RL")
            return False
        if stm and not self.hub.stm.is_open:
            self.msg("Chưa kết nối STM32")
            return False
        return True

    def _lock(self, running):
        for w in self.lock_widgets:
            w.setEnabled(not running)
        self.stop_btn.setEnabled(running)

    # ---------- cổng ----------
    def _refresh_ports(self):
        names = ["SIM"] if self.sim else []
        if not self.sim:
            try:
                from serial.tools import list_ports
                names = [p.device for p in list_ports.comports()]
            except ImportError:
                self.msg("Chưa cài pyserial")
        for cb in (self.uart_cb, self.stm_cb):
            cur = cb.currentText()
            cb.clear()
            cb.addItems(names)
            if cur in names:
                cb.setCurrentText(cur)

    def _toggle_uart(self):
        u = self.hub.uart
        if u.is_open:
            u.close()
            self._port_state()
            return
        c = self.conf_from_ui()
        try:
            u.open(self.uart_cb.currentText(), c.baud, c.nbits, c.parity, c.stop, c.rtscts)
        except Exception as e:
            QMessageBox.warning(self, "FT232RL", str(e))
        self.hub.match = False
        self._port_state()

    def _toggle_stm(self):
        s = self.hub.stm
        if s.is_open:
            s.close()
            self._port_state()
            return
        try:
            s.open(self.stm_cb.currentText())
        except Exception as e:
            QMessageBox.warning(self, "STM32", str(e))
            return
        self._port_state()
        self.bg(self.hub.hello, done=lambda h: self.msg(f"STM32: giao thức v{h['ver']}, SCLK {h['sclk_khz']} kHz, "
                                                        f"hàng đợi TX {h['txq_size']} byte"))

    def _port_state(self):
        for port, btn, lamp in ((self.hub.uart, self.uart_btn, self.uart_lamp),
                                (self.hub.stm, self.stm_btn, self.stm_lamp)):
            btn.setText("Ngắt" if port.is_open else "Kết nối")
            lamp.set(port.is_open)

    # ---------- cấu hình ----------
    def _baud_changed(self, text):
        c = self.conf_from_ui()
        if rts_required(int(text), c.nbits, c.parity, c.stop):
            self.rts_cb.setChecked(True)            # 460800, 921600: tự bật RTS/CTS (mục 4.3)

    def _apply(self):
        if not self.need(uart=True, stm=True):
            return
        self.runner.stop()
        self.bg(apply_config, self.hub, self.conf_from_ui(), done=self._applied)

    def _applied(self, res):
        ok, text = res
        self.msg(text)
        if not ok and "SW0" in text:
            if QMessageBox.question(self, "IP đang chờ CTS", text + "\n\nSoft reset IP?") == QMessageBox.Yes:
                self._soft_reset()

    # ---------- màn hình ① ③ ----------
    def _send_text(self, pane, quiet=False):
        try:
            data = regs.parse_input(pane.edit.text(), pane.in_hex.currentText() == "HEX", self.nbits())
        except ValueError as e:
            pane.repeat.setChecked(False)
            if not quiet:
                QMessageBox.warning(self, "Dữ liệu sai", str(e))
            return
        self._send_bytes(pane, data)

    def _send_file(self, pane):
        path, _ = QFileDialog.getOpenFileName(self, "Gửi file")
        if not path:
            return
        with open(path, "rb") as f:
            data = f.read()
        bad = [b for b in data if b >> self.nbits()]
        if bad:
            QMessageBox.warning(self, "File", f"Khung {self.nbits()} bit không gửi được byte 0x{bad[0]:02X}")
            return
        self._send_bytes(pane, data)

    def _send_bytes(self, pane, data):
        if not data:
            return
        if pane is self.p1:
            if self.need(uart=True):
                self.hub.uart.send(data)
                pane.line(f"{show_bytes(data, pane.hex.isChecked())}  ({len(data)} byte)")
            return
        if not self.need(stm=True):
            return

        def job():
            sent = 0
            for i in range(0, len(data), 200):
                acc, free = self.hub.tx_data(data[i:i + 200])
                if not acc:
                    return sent, free
                sent += acc
            return sent, free
        pane.line(f"TX_DATA {show_bytes(data, pane.hex.isChecked())}  ({len(data)} byte)")
        self.bg(job, done=lambda r: r[0] < len(data) and self.msg(f"Hàng đợi TX đầy: gửi {r[0]}/{len(data)} byte"))

    def _repeat(self, timer, pane, on):
        timer.stop()
        if on:
            timer.start(int(pane.period.value()))

    # ---------- phím tắt ----------
    def _xfer(self, mosi, name=None):
        if self.need(stm=True):
            self.bg(self.hub.xfer, mosi, name)

    def _read_all(self):
        if not self.need(stm=True):
            return
        idxs = [regs.TXDATA, regs.CFG, regs.STAT, regs.BAUD_REG, regs.IER] + ([regs.RXDATA] if self.hold else [])
        self.bg(lambda: [self.hub.read_reg(i, internal=True) for i in idxs])

    def _soft_reset(self):
        self._xfer(regs.write(regs.CTRL, 0x100), "GHI CTRL.soft_rst (IP về 115200 5N1)")

    def _write_frame(self):
        f = self.sc_frame.currentText()
        self._xfer(regs.write(regs.CFG, regs.cfg(int(f[0]), f[1], int(f[2]))))

    def _toggle_cfg_bit(self, bit):
        if not self.need(stm=True):
            return

        def job():
            v = self.hub.read_reg(regs.CFG)
            if v is not None:
                self.hub.xfer(regs.write(regs.CFG, v ^ bit), internal=True)
        self.bg(job)

    def _toggle_hold(self):
        """HOLD RX: firmware ngừng tự đọc RXDATA; byte nằm lại trong IP, rts_n = 1."""
        self.hold = self.hold_btn.isChecked()
        rts = bool(self.hub.conf and self.hub.conf.rtscts)
        if self.need(stm=True):
            self.bg(self.hub.set_mode, not self.hold, rts,
                    done=lambda f: self.msg("HOLD RX: firmware không đọc RX" if self.hold else "Bỏ HOLD RX"))

    def _send_raw(self):
        try:
            mosi = bytes.fromhex(self.raw.text())
            if len(mosi) != 7:
                raise ValueError
        except ValueError:
            QMessageBox.warning(self, "Khung SPI", "Cần đúng 7 byte HEX")
            return
        self._xfer(mosi, "KHUNG TỰ NHẬP " + regs.describe(mosi, None))

    # ---------- đo ----------
    def _direction(self) -> str:
        return next(k for k, b in self.dir_btns.items() if b.isChecked())

    def _check_rts(self, conf, direction) -> bool:
        if ("A" in direction and not conf.rtscts and rts_required(conf.baud, conf.nbits, conf.parity, conf.stop)
                and not self.force.isChecked()):
            QMessageBox.warning(self, "RTS/CTS", "Ký tự ngắn hơn 35 µs mà RTS tắt: chiều A sẽ overrun.\n"
                                "Bật RTS/CTS và áp dụng lại, hoặc chọn \"Vẫn chạy\" để cố ý demo overrun.")
            return False
        return True

    def _start(self):
        if not self.need(uart=True, stm=True):
            return
        conf, d = self.hub.conf, self._direction()
        if conf is None or not self.hub.match:
            self.msg("PC ≠ IP: bấm \"Áp dụng cho PC + IP\" trước")
            return
        if not self._check_rts(conf, d):
            return
        self.plot_data = {"A": [], "B": []}
        self.plot_t0 = time.monotonic()
        for p in self.panes:
            p.line(f"--- bắt đầu đo chiều {d} ({MEASURE_LINES_NOTE}) ---")
        self._lock(True)
        self.bg(lambda: (self.runner.start(d, self.secs.value()), self.runner.wait()), done=lambda r: self._finished())

    def _stop(self):
        self.runner.stop()

    def _finished(self):
        self._lock(False)
        if self.runner.error:
            self.msg("Đo dừng: " + self.runner.error)
        self._show_history()

    def _reset(self):
        if self.need(stm=True):
            self.bg(self.runner.reset, done=lambda r: (self.msg("Đã reset số đo"), self._show_metrics()))

    def _save_csv(self):
        path, _ = QFileDialog.getSaveFileName(self, "Lưu CSV", "ket_qua_do.csv", "CSV (*.csv)")
        if path:
            save_csv(path, self.runner.history)

    def _sweep(self):
        if not self.need(uart=True, stm=True):
            return
        base, d = self.conf_from_ui(), self._direction()
        frames = FRAMES if self.sweep_all.isChecked() else [base.name()]
        items = []
        for f in frames:
            for b in regs.BAUD:
                rts = rts_required(b, int(f[0]), f[1], int(f[2])) or base.rtscts
                items.append((Conf(b, int(f[0]), f[1], int(f[2]), rts), d))
        self._lock(True)
        self.msg(f"Quét {len(items)} cấu hình, mỗi cấu hình {self.secs.value():.0f} s")
        self.bg(lambda: [None for _ in self.runner.sweep(items, self.secs.value())], done=lambda r: self._finished())

    def _latency(self):
        if not self.need(uart=True, stm=True):
            return
        d = "B" if self._direction() == "B" else "A"

        def show(r):
            if r["n"]:
                self.msg(f"Trễ 1 byte chiều {d} (gồm cả USB, {r['n']} mẫu): min {r['min_ms']:.2f} ms, "
                         f"TB {r['avg_ms']:.2f} ms, p95 {r['p95_ms']:.2f} ms")
            else:
                self.msg("Không nhận được byte nào")
        self.bg(self.runner.latency, d, done=show)

    def _fault(self, fn):
        if not self.need(uart=True, stm=True) or self.hub.conf is None:
            self.msg("Kết nối và áp dụng cấu hình trước")
            return
        self.bg(fn, self.hub.conf, done=self.msg)

    # ---------- nhịp giao diện ----------
    def _tick(self):
        measuring = self.runner.running
        for _ in range(5000):
            try:
                ev = self.hub.ui.get_nowait()
            except queue.Empty:
                break
            self._event(ev)
        for p in self.panes:
            p.flush(measuring)
        while not self.done.empty():
            cb, res, err = self.done.get_nowait()
            if err is not None:
                self.msg(f"Lỗi: {err}")
            elif cb:
                cb(res)
        ok = self.hub.match
        self.badge.setText(self.hub.badge() + (" ✔" if ok else ""))
        self.badge.setStyleSheet(f"color: white; background: {GREEN if ok else RED}; padding: 2px 6px;")
        if measuring or self.runner.finished:
            self._show_metrics()
        self._port_state()

    def _event(self, ev):
        kind = ev[0]
        if kind == "uart_rx":
            self.p2.data(ev[1])
        elif kind == "stm_rx":
            if self.p4.want("data"):
                self.p4.data(ev[1])
        elif kind == "stm_err":
            if self.p4.want("err"):
                self.p4.line(f"LỖI RX byte #{ev[1]}: {regs.value_text(regs.STAT, ev[2])}")
        elif kind == "stats":
            pins = ev[1]["pins"]
            for i, k in enumerate(("rx_done", "tx_done", "irq", "parity")):
                self.pin_lamps[k].set(bool(pins >> i & 1))
        elif kind == "log":
            _, which, text, spi, t = ev
            pane = self.p3 if which == 3 else self.p4
            if which == 3 or pane.want("reply"):
                pane.line(f"{text:<40} SPI {spi.hex(' ').upper()}", t)
        elif kind == "usb":
            _, side, frame, _t = ev
            (self.p3 if side == "③" else self.p4).line("USB " + frame.hex(" ").upper())
        elif kind == "disconnected":
            self.runner.stop()
            for r in (self.rep1, self.rep3):
                r.stop()
            name = "FT232RL" if ev[1] == "uart" else "STM32"
            # Không mở hộp thoại modal ở đây: _tick vẫn chạy trong vòng lặp của hộp thoại, dễ mở chồng.
            text = f"MẤT KẾT NỐI {name}: {ev[2]}. Cắm lại rồi bấm Kết nối."
            self.msg(text)
            for p in self.panes:
                p.line(text)
        elif kind == "warn":
            self.msg(ev[1])

    def _show_metrics(self):
        res = self.runner.result()
        rows = [("Byte gửi", "sent"), ("Byte nhận", "received"), ("Byte mất", "lost_bytes"),
                ("Throughput TB (B/s)", "throughput"), ("Tức thời 1 s (B/s)", "instant"),
                ("Trần lý thuyết (B/s)", "ceiling"), ("Hiệu suất", "efficiency"), ("Bits", "bits"),
                ("Bit lỗi", "bit_err"), ("BER", "ber_text"), ("PER", "per"), ("Gói mất", "lost_packets"),
                ("parity_cnt", "parity"), ("frame_cnt", "frame_err"), ("overrun_cnt", "overrun"),
                ("rx_lat_max (µs)", "rx_lat_max_us"), ("rx_drop (phải = 0)", "rx_drop"),
                ("Mất ở UART/IP", "lost_uart_ip"), ("Mất trên USB (phải = 0)", "lost_usb")]
        self.metrics.setRowCount(len(rows))
        for i, (label, key) in enumerate(rows):
            self.metrics.setItem(i, 0, QTableWidgetItem(label))
            for j, d in enumerate("AB"):
                v = res.get(d, {}).get(key, "")
                if isinstance(v, float):
                    v = f"{v:.1%}" if key in ("efficiency", "per") else f"{v:,.0f}"
                self.metrics.setItem(i, j + 1, QTableWidgetItem(str(v)))
        if pg is not None and self.runner.running:
            t = time.monotonic() - self.plot_t0
            for d in "AB":
                if d in res and d in self.runner.dirs:
                    pts = self.plot_data[d]
                    pts.append((t, res[d]["instant"]))
                    del pts[:-600]                      # giữ 60 s: RAM không tăng mãi
                    self.curves[d].setData([p[0] for p in pts], [p[1] for p in pts])

    def _show_history(self):
        h = self.runner.history
        del h[:-1000]                                   # đo lâu / quét nhiều: giới hạn bảng
        self.hist.setRowCount(len(h))
        for i, row in enumerate(h):
            for j, c in enumerate(CSV_COLS):
                self.hist.setItem(i, j, QTableWidgetItem(str(row.get(c, ""))))

    def _cts_tick(self):
        u = self.hub.uart
        self.cts_lamp.set(u.cts if u.is_open else None)

    def _verify_tick(self):
        """Đọc lại CFG, BAUD mỗi 2 s khi không đo, để phát hiện người dùng nhấn KEY0."""
        if (not self.runner.running and self.hub.match and self.hub.stm.is_open
                and self.pool._work_queue.empty()):
            self.bg(self.hub.verify)

    def closeEvent(self, e):
        self.runner.stop()
        self.hub.close()
        if self.hw:
            self.hw.close()
        self.pool.shutdown(wait=False, cancel_futures=True)
        super().closeEvent(e)


def run(sim=False, drop=0.0, flip=0.0):
    import sys
    app = QApplication.instance() or QApplication(sys.argv)
    w = MainWindow(sim=sim, drop=drop, flip=flip)
    w.resize(1500, 950)
    w.show()
    return app.exec()
