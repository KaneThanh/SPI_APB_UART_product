"""Điều phối hai cổng (Hub), áp dụng cấu hình PC + IP, đo hiệu năng, quét tự động, CSV
(kế hoạch mục 4.3, 4.4, 4.5, task A5, A6). Không phụ thuộc giao diện: test được bằng SimHw."""
import csv
import queue
import statistics
import struct
import threading
import time
from collections import deque
from dataclasses import dataclass

import bert
import link
import regs

SCLK_KHZ = 2250


@dataclass(frozen=True)
class Conf:
    baud: int = 115200
    nbits: int = 8
    parity: str = "N"
    stop: int = 1
    rtscts: bool = False

    def cfg(self) -> int:
        return regs.cfg(self.nbits, self.parity, self.stop)

    def name(self) -> str:
        return f"{self.nbits}{self.parity}{self.stop}"

    def char_bits(self) -> int:
        return 1 + self.nbits + (self.parity != "N") + self.stop


def rts_required(baud, nbits, parity, stop) -> bool:
    """Không RTS mà một ký tự ngắn hơn 35 µs thì chiều A overrun (mục 4.3): 460800, 921600."""
    return (1 + nbits + (parity != "N") + stop) / baud < 35e-6


NO_LOCK = "KHÔNG KHÓA ĐƯỢC GÓI (mất byte quá nặng)"


def ber_text(bit_err: int, bits: int) -> str:
    """0 lỗi thì hiện cận trên 3/bits (tin cậy 95%), không hiện 0."""
    if not bits:
        return "-"
    return f"< {3 / bits:.1e}" if bit_err == 0 else f"{bit_err / bits:.1e}"


# =====================================================================
class Hub:
    """Một luồng điều phối gom sự kiện của hai cổng, ghép trả lời với lệnh theo (TYPE, SEQ),
    và đẩy mọi thứ giao diện cần vào `ui` (giao diện lấy ra 10 lần/giây, không chạm cổng COM)."""

    def __init__(self, uart, stm):
        self.uart, self.stm = uart, stm
        self.ui = queue.Queue()
        self.stats = {}                 # STATS mới nhất
        self.conf = None                # cấu hình đã áp dụng cho cả PC và IP
        self.match = False              # badge PC = IP
        self.show_usb = False           # in cả bản tin A5 ... ra màn hình
        self.uart_sink = None           # f(data, t): byte UART nhận, cho bộ đo
        self.stm_sink = None            # f(data, first_index, t): byte RX_DATA, cho bộ đo
        self._seq = 0
        self._lock = threading.Lock()
        self._wait = {}
        self._stop = threading.Event()
        self._thread = threading.Thread(target=self._loop, daemon=True)

    def start(self):
        self._thread.start()

    def close(self):
        self._stop.set()
        if self._thread.is_alive():
            self._thread.join(timeout=1)
        self.uart.close()
        self.stm.close()

    # ---------- luồng điều phối ----------
    def _loop(self):
        while not self._stop.is_set():
            idle = True
            for name, port in (("uart", self.uart), ("stm", self.stm)):
                while True:
                    try:
                        ev = port.events.get_nowait()
                    except queue.Empty:
                        break
                    idle = False
                    self._dispatch(name, ev)
            if idle:
                time.sleep(0.002)

    def _dispatch(self, name, ev):
        kind = ev[0]
        if kind == "rx":
            _, data, t = ev
            if self.uart_sink:
                self.uart_sink(data, t)
            self.ui.put(("uart_rx", data, t))
        elif kind == "msg":
            _, typ, seq, pl, t = ev
            if self.show_usb and typ != link.STATS:
                self.ui.put(("usb", "④", link.encode(typ, seq, pl), t))
            if typ == link.RX_DATA and len(pl) >= 4:
                first = struct.unpack_from("<I", pl)[0]
                if self.stm_sink:
                    self.stm_sink(pl[4:], first, t)
                self.ui.put(("stm_rx", pl[4:], first, t))
            elif typ == link.RX_ERROR and len(pl) == 5:
                self.ui.put(("stm_err", struct.unpack_from("<I", pl)[0], pl[4], t))
            elif typ == link.STATS and len(pl) == 62:
                self.stats = link.parse_stats(pl)
                self.ui.put(("stats", self.stats))
            elif typ & 0x80:
                with self._lock:
                    w = self._wait.pop((typ, seq), None)
                if w:
                    w[1] = pl
                    w[0].set()
        elif kind == "disconnected":
            self.match = False
            self.ui.put(("disconnected", name, ev[1]))
        elif kind == "write_timeout":
            self.ui.put(("warn", "Ghi UART quá hạn: CTS bị giữ (IP chưa đọc byte?)"))

    # ---------- lệnh tới STM32 ----------
    def call(self, typ, payload=b"", timeout=1.0) -> bytes:
        with self._lock:
            seq, self._seq = self._seq, (self._seq + 1) & 0xFF
            w = [threading.Event(), None]
            self._wait[(typ | 0x80, seq)] = w
        frame = link.encode(typ, seq, payload)
        if self.show_usb:
            self.ui.put(("usb", "③", frame, time.monotonic()))
        self.stm.send(frame)
        if not w[0].wait(timeout):
            with self._lock:
                self._wait.pop((typ | 0x80, seq), None)
            raise TimeoutError(f"STM32 không trả lời lệnh 0x{typ:02X}")
        return w[1]

    def xfer(self, mosi, name=None, internal=False, log=True):
        """SPI_XFER: lệnh duy nhất đọc/ghi thanh ghi. Trả (result, miso)."""
        mosi = bytes(mosi)
        if log:
            self.ui.put(("log", 3, name or regs.describe(mosi, None), mosi, time.time()))
        r = self.call(link.SPI_XFER, mosi)
        result, miso = r[0], r[8:15]
        if log:
            text = "TỪ CHỐI: firmware đang tự đọc RX / phát TX" if result else regs.describe(mosi, miso)
            self.ui.put(("log", 4, text, miso, time.time()))
        # Ghi CFG / BAUD / soft_rst lẻ (không qua apply_config): IP có thể khác PC.
        idx, wr = mosi[0] & 0x0F, mosi[0] & 0x80
        v = int.from_bytes(mosi[2:6], "big")
        if (not internal and not result and not miso[6] and wr
                and (idx in (regs.CFG, regs.BAUD_REG) or (idx == regs.CTRL and v & 0x100))):
            self.match = False
        return result, miso

    def read_reg(self, idx, internal=True, log=True):
        result, miso = self.xfer(regs.read(idx), internal=internal, log=log)
        if result or miso[6]:
            return None
        return int.from_bytes(miso[2:6], "big")

    def tx_data(self, data: bytes):
        r = self.call(link.TX_DATA, data)
        return r[0], struct.unpack_from("<H", r, 1)[0]

    def tx_flush(self):
        self.call(link.TX_FLUSH)

    def stats_reset(self):
        self.call(link.STATS_RESET)
        self.stats = {}                 # bỏ STATS cũ còn trên đường

    def set_mode(self, auto_rx=True, pc_rts=False) -> int:
        return self.call(link.MODE, bytes([auto_rx | pc_rts << 1]))[0]

    def hello(self):
        r = self.call(link.HELLO)
        return {"ver": r[0], "sclk_khz": struct.unpack_from("<H", r, 1)[0], "txq_size": struct.unpack_from("<H", r, 3)[0]}

    def badge(self) -> str:
        return "PC = IP" if self.match else "PC ≠ IP"

    def verify(self) -> bool:
        """Đọc lại CFG, BAUD (mỗi 2 s khi không đo) để phát hiện KEY0 / soft reset."""
        if self.conf is None:
            return False
        c = self.read_reg(regs.CFG, log=False)
        b = self.read_reg(regs.BAUD_REG, log=False)
        self.match = self.match and c == self.conf.cfg() and b == regs.BAUD[self.conf.baud]
        return self.match


# =====================================================================
def apply_config(hub: Hub, conf: Conf, tx_timeout=1.0):
    """Trình tự "Áp dụng cho PC + IP" (mục 4.3). Trả (ok, thông báo)."""
    try:
        hub.match = False
        hub.uart.cancel()                                   # 1. ngừng gửi cả hai phía
        hub.tx_flush()
        end = time.monotonic() + tx_timeout
        while True:
            st = hub.read_reg(regs.STAT)
            if st is not None and st & 0x01:                # tx_done = 1
                break
            if time.monotonic() > end:
                return False, "IP đang chờ CTS, kiểm tra SW0 (hoặc bấm Soft reset)"
            time.sleep(0.02)
        end = time.monotonic() + 0.5                        # 2. rx_busy = 0 rồi mới ghi
        while st & 0x08:
            if time.monotonic() > end:
                return False, "IP đang nhận (rx_busy = 1): ngừng gửi ở PC rồi thử lại"
            time.sleep(0.01)
            st = hub.read_reg(regs.STAT) or 0
        want = ((regs.CFG, conf.cfg()), (regs.BAUD_REG, regs.BAUD[conf.baud]), (regs.IER, 0x04))
        for idx, val in want:
            result, miso = hub.xfer(regs.write(idx, val), internal=True)
            if result or miso[6]:
                return False, f"Ghi {regs.NAMES[idx]} lỗi: {regs.describe(regs.write(idx, val), miso)}"
        for idx, val in want:                               # 3. đọc lại và so sánh
            got = hub.read_reg(idx)
            if got != val:
                return False, f"Đọc lại {regs.NAMES[idx]} = {got} khác 0x{val:X}"
        hub.uart.configure(conf.baud, conf.nbits, conf.parity, conf.stop, conf.rtscts)   # 4.
        hub.uart.reset_buffers()
        hub.set_mode(auto_rx=True, pc_rts=conf.rtscts)      # 5.
        hub.conf, hub.match = conf, True
        return True, "PC = IP"
    except TimeoutError as e:
        return False, str(e)


# =====================================================================
CSV_COLS = ["thoi_gian", "chieu", "baud", "khung", "rts", "sclk_khz", "thoi_luong_s", "byte_gui", "byte_nhan",
            "throughput_Bps", "hieu_suat", "bits", "bit_err", "ber", "goi_mat", "parity", "frame", "overrun",
            "rx_lat_max_us"]


class Runner:
    """Đo throughput, BER, PER, byte mất cho chiều "A" (PC -> STM32), "B" (STM32 -> PC) hoặc "AB"."""

    SETTLE = 0.5        # chốt byte mất 500 ms sau khi ngừng gửi
    INFLIGHT_S = 0.2    # chiều A giữ tối đa 0,2 s dữ liệu chờ ra dây
    CHIP_BUF = 256      # bộ đệm phát bên trong FT232RL: pyserial không thấy, phải chờ thêm theo baud

    def __init__(self, hub: Hub):
        self.hub = hub
        self.run = 0
        self.history = []               # các dòng kết quả (dict theo CSV_COLS)
        self.error = None
        self._ctl = None
        self._stop = threading.Event()          # dừng lần đo hiện tại
        self._sweep_stop = threading.Event()    # dừng cả lần quét (chỉ người dùng bấm Dừng)
        self._new_counters()

    # ---------- trạng thái ----------
    def _new_counters(self):
        conf = self.hub.conf or Conf()
        self.conf = conf
        self.run = (self.run + 1) & 0xFFFF            # gói lần đo cũ không lẫn vào lần mới
        self.dirs = ""
        self.ck = {d: bert.Checker(self.run, conf.nbits) for d in "AB"}
        self.sent = {"A": 0, "B": 0}
        self.span = {"A": [None, None], "B": [None, None]}      # thời điểm PC nhận byte đầu, cuối
        self.recent = {"A": deque(), "B": deque()}               # (t, n) để tính throughput tức thời
        self.t_start = self.t_end = None
        self.running = self.finished = False

    def reset(self):
        """Reset số đo: bộ đếm app, STATS_RESET, bộ đệm cổng COM, tăng run."""
        self._stop.set()                        # không gọi stop(): start() gọi reset(), không được huỷ lần quét
        self.wait()
        self._new_counters()
        try:
            self.hub.stats_reset()
            self.hub.uart.reset_buffers()
        except Exception:
            pass

    # ---------- nhận dữ liệu (gọi trên luồng Hub) ----------
    def _got(self, d, data, t):
        if not self.running and not self.finished:
            return
        self.ck[d].feed(data)
        sp = self.span[d]
        if sp[0] is None:
            sp[0] = t
        sp[1] = t
        q = self.recent[d]
        q.append((t, len(data)))
        while q and q[0][0] < t - 1.0:
            q.popleft()

    def _on_uart(self, data, t):
        self._got("B", data, t)

    def _on_stm(self, data, first, t):
        self._got("A", data, t)

    # ---------- chạy ----------
    def start(self, direction: str, seconds: float, max_bytes: int | None = None):
        assert direction in ("A", "B", "AB")
        self.reset()
        self.dirs, self.error = direction, None
        self.hub.uart_sink, self.hub.stm_sink = self._on_uart, self._on_stm
        self._stop.clear()
        self.running, self.t_start = True, time.monotonic()
        senders = [threading.Thread(target=f, args=(max_bytes,), daemon=True)
                   for d, f in (("A", self._send_a), ("B", self._send_b)) if d in direction]
        for s in senders:
            s.start()
        self._ctl = threading.Thread(target=self._control, args=(seconds, senders), daemon=True)
        self._ctl.start()

    def stop(self):
        self._stop.set()
        self._sweep_stop.set()

    def wait(self, timeout=None):
        if self._ctl is not None:
            self._ctl.join(timeout)

    def _rate(self) -> float:
        """Trần byte/s của khung hiện tại."""
        return self.conf.baud / self.conf.char_bits()

    def _send_a(self, max_bytes):
        """Chiều A: gói biết trước vào rx của IP qua FT232RL.
        Chỉ giữ khoảng 0,2 s dữ liệu chờ (trong app + driver): ở baud thấp, giữ cố định vài KB
        nghĩa là hàng chục giây dữ liệu còn trên đường lúc hết giờ và bị đếm nhầm là mất."""
        uart, seq = self.hub.uart, 0
        cap = max(2 * bert.PKT, int(self._rate() * self.INFLIGHT_S))
        while not self._stop.is_set():
            if max_bytes is not None and self.sent["A"] + bert.PKT > max_bytes:
                break
            if uart.pending() + uart.out_waiting() >= cap:
                time.sleep(0.001)
                continue
            uart.send(bert.make_packet(seq, self.run, self.conf.nbits))
            self.sent["A"] += bert.PKT
            seq += 1

    def _send_b(self, max_bytes):
        """Chiều B: TX_DATA tới STM32, giữ hàng đợi TX của nó gần đầy (luôn trên 512 byte) theo `free`."""
        buf, seq = bytearray(), 0
        try:
            while not self._stop.is_set():
                while len(buf) < link.MAX_LEN:
                    buf += bert.make_packet(seq, self.run, self.conf.nbits)
                    seq += 1
                n = link.MAX_LEN
                if max_bytes is not None:
                    n = min(n, max_bytes - self.sent["B"])
                    if n <= 0:
                        break
                acc, free = self.hub.tx_data(bytes(buf[:n]))
                if acc:
                    del buf[:acc]
                    self.sent["B"] += acc
                if free < link.MAX_LEN:
                    time.sleep(0.002)
        except TimeoutError as e:
            self.error = str(e)
            self._stop.set()

    def _control(self, seconds, senders):
        end = None if seconds is None else self.t_start + seconds
        while not self._stop.is_set() and (end is None or time.monotonic() < end):
            if not any(s.is_alive() for s in senders):
                break                                   # đã gửi đủ max_bytes
            time.sleep(0.01)
        self._stop.set()
        for s in senders:
            s.join(timeout=2)
        self.t_end = time.monotonic()
        # chờ phần đã giao cho cổng / hàng đợi STM32 đi hết rồi mới chốt
        limit = time.monotonic() + 5
        while time.monotonic() < limit:
            st = self.hub.stats
            busy_a = "A" in self.dirs and (self.hub.uart.pending() > 0 or self.hub.uart.out_waiting() > 0)
            busy_b = "B" in self.dirs and st.get("tx_free", 1024) < 1024
            if not busy_a and not busy_b:
                break
            time.sleep(0.02)
        time.sleep(self.SETTLE + self.CHIP_BUF / self._rate())   # 2400 baud: thêm ~1,1 s
        for d in self.dirs:
            self.ck[d].feed(b"", end=True)
        self.running, self.finished = False, True
        self.history += self.rows()

    # ---------- kết quả ----------
    def result(self) -> dict:
        st, conf = self.hub.stats, self.conf
        out = {}
        for d in self.dirs or "AB":
            ck = self.ck[d]
            if d == "A" and st.get("rx_bytes", 0) > 1:          # thời gian của STM32
                n, us = st["rx_bytes"], (st["rx_last_us"] - st["rx_first_us"]) & 0xFFFFFFFF
                thr = (n - 1) / (us / 1e6) if us else 0.0
            else:                                               # thời gian PC
                a, b = self.span[d]
                thr = (ck.rx_bytes - 1) / (b - a) if a is not None and b > a else 0.0
            ceiling = conf.baud / conf.char_bits()
            pkts = self.sent[d] // bert.PKT
            r = {
                "sent": self.sent[d], "received": ck.rx_bytes, "lost_bytes": self.sent[d] - ck.rx_bytes,
                "bits": ck.bits, "bit_err": ck.bit_err,
                # Nhận nhiều mà không khóa được gói nào: mất byte quá nặng, không được hiện như "0 lỗi".
                "ber_text": (NO_LOCK if ck.rx_bytes >= 2 * bert.PKT and ck.bits == 0
                             else ber_text(ck.bit_err, ck.bits)),
                "ok": ck.ok, "bad": ck.bad, "lost_packets": ck.lost, "packets_sent": pkts,
                "per": (ck.bad + ck.lost) / pkts if pkts else 0.0,
                "throughput": thr, "instant": sum(n for _, n in self.recent[d]),
                "ceiling": ceiling, "efficiency": thr / ceiling if ceiling else 0.0,
                "parity": st.get("parity_cnt", 0), "frame_err": st.get("frame_cnt", 0),
                "overrun": st.get("overrun_cnt", 0), "rx_lat_max_us": st.get("rx_lat_max_us", 0),
                "rx_drop": st.get("rx_drop", 0), "spi_err": st.get("spi_err", 0),
            }
            if d == "A":        # chỉ ra byte mất ở đâu (mục 4.4)
                r["lost_uart_ip"] = self.sent["A"] - st.get("rx_bytes", 0)
                r["lost_usb"] = st.get("rx_bytes", 0) - ck.rx_bytes
            out[d] = r
        return out

    def rows(self) -> list:
        res, c = self.result(), self.conf
        dur = (self.t_end or time.monotonic()) - (self.t_start or time.monotonic())
        now = time.strftime("%Y-%m-%d %H:%M:%S")
        return [dict(zip(CSV_COLS, [now, d, c.baud, c.name(), int(c.rtscts), SCLK_KHZ, round(dur, 2),
                                    r["sent"], r["received"], round(r["throughput"]), round(r["efficiency"], 3),
                                    r["bits"], r["bit_err"], r["ber_text"], r["lost_packets"], r["parity"],
                                    r["frame_err"], r["overrun"], r["rx_lat_max_us"]]))
                for d, r in res.items()]

    def sweep(self, items, seconds):
        """Quét tự động: items = [(Conf, chiều), ...]. Mỗi cấu hình yield các dòng kết quả."""
        self._sweep_stop.clear()
        for conf, direction in items:
            if self._sweep_stop.is_set():
                return
            ok, msg = apply_config(self.hub, conf)
            if not ok:
                yield [{"thoi_gian": time.strftime("%H:%M:%S"), "chieu": direction, "baud": conf.baud,
                        "khung": conf.name(), "ber": "LỖI: " + msg}]
                continue
            self.start(direction, seconds)
            self.wait()
            yield self.rows()

    # ---------- trễ một byte ----------
    def latency(self, direction: str, count=50, timeout=1.0) -> dict:
        """Gửi từng byte, đo thời gian tới khi đầu kia nhận (gồm cả USB, phần lớn là USB)."""
        got = queue.Queue()
        sink = lambda *a: got.put(time.monotonic())             # noqa: E731
        self.hub.uart_sink, self.hub.stm_sink = (sink, None) if direction == "B" else (None, sink)
        times = []
        try:
            for _ in range(count):
                while not got.empty():
                    got.get_nowait()
                t0 = time.monotonic()
                if direction == "A":
                    self.hub.uart.send(b"\x55")
                else:
                    self.hub.tx_data(b"\x55")
                try:
                    times.append((got.get(timeout=timeout) - t0) * 1000)
                except queue.Empty:
                    pass
                time.sleep(0.005)
        finally:
            self.hub.uart_sink = self.hub.stm_sink = None
        if not times:
            return {"n": 0}
        times.sort()
        return {"n": len(times), "min_ms": times[0], "avg_ms": statistics.mean(times),
                "p95_ms": times[max(0, int(len(times) * 0.95) - 1)]}


def save_csv(path, rows):
    with open(path, "w", newline="", encoding="utf-8-sig") as f:      # utf-8-sig: Excel đọc đúng tiếng Việt
        w = csv.DictWriter(f, CSV_COLS, extrasaction="ignore")
        w.writeheader()
        w.writerows(rows)


# =====================================================================
# Cố ý gây lỗi (mục 4.5): chứng minh số 0 lỗi là đo thật.
def fault_parity(hub: Hub, conf: Conf, n=64) -> str:
    """PC gửi với parity ngược IP (vd IP 8E1, PC 8O1). Mỗi byte phải thành một parity_cnt."""
    if conf.parity == "N":
        return "Chọn khung có parity (E hoặc O) và áp dụng trước"
    wrong = "O" if conf.parity == "E" else "E"
    hub.uart.configure(conf.baud, conf.nbits, wrong, conf.stop, conf.rtscts)
    try:
        hub.uart.send(b"U" * n)
        end = time.monotonic() + 3
        while hub.uart.pending() and time.monotonic() < end:
            time.sleep(0.01)
        time.sleep(0.05)
    finally:
        hub.uart.configure(conf.baud, conf.nbits, conf.parity, conf.stop, conf.rtscts)
    return f"Đã gửi {n} byte với parity {wrong}: parity_cnt phải tăng {n}"


def fault_break(hub: Hub) -> str:
    hub.uart.send_break(0.01)
    return "Đã gửi BREAK 10 ms: phải có đúng 1 byte 0x00, frame_cnt tăng 1"


def fault_hold(hub: Hub, conf: Conf) -> str:
    """HOLD RX không RTS: tắt auto_rx, PC gửi 10 byte liền -> overrun (task S4: STAT = 0x83, RXDATA = 0x30)."""
    hub.uart.configure(conf.baud, conf.nbits, conf.parity, conf.stop, False)
    hub.set_mode(auto_rx=False, pc_rts=False)
    try:
        hub.uart.send(b"0123456789")
        time.sleep(0.05 + 12 * conf.char_bits() / conf.baud)
        hub.read_reg(regs.STAT, internal=True)
        hub.read_reg(regs.RXDATA, internal=True)
    finally:
        hub.uart.configure(conf.baud, conf.nbits, conf.parity, conf.stop, conf.rtscts)
        hub.set_mode(auto_rx=True, pc_rts=conf.rtscts)
    return "HOLD RX: STAT phải có overrun, RXDATA = 0x30 (byte đầu), 9 byte bị bỏ"
