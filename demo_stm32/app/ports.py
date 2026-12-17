"""Cổng COM: mỗi cổng có luồng đọc và luồng ghi riêng, đẩy sự kiện qua queue.Queue (kế hoạch mục 4.6).

Sự kiện trong `events`:
    ("rx", data, t)                   UartPort: byte nhận từ tx của IP
    ("msg", typ, seq, payload, t)     StmPort: một bản tin USB đúng CRC
    ("disconnected", lý_do)           cổng lỗi (rút cáp): luồng tự kết thúc, gọi open() lại được

SimHw là phần cứng giả (IP + firmware STM32) để viết và demo app khi chưa có board (`--sim`).
"""
import queue
import random
import threading
import time

import link
import regs

try:
    import serial
    from serial import SerialException, SerialTimeoutException
except ImportError:                    # chạy test/giả lập khi máy chưa cài pyserial
    serial = None

    class SerialException(IOError):
        pass

    class SerialTimeoutException(SerialException):
        pass

READ_TIMEOUT = 0.05     # luồng đọc kiểm cờ dừng mỗi 50 ms
WRITE_TIMEOUT = 1.0     # CTS bị giữ lâu: lệnh ghi trả về thay vì treo mãi (task A3)
CHUNK = 64              # ghi từng mẩu nhỏ: nút Dừng có hiệu lực sau tối đa một mẩu


class _Port:
    """Phần chung: mở/đóng, luồng đọc, luồng ghi, đếm byte chờ ghi."""

    def __init__(self, factory=None):
        self.factory = factory or self._real_serial
        self.events = queue.Queue()
        self.ser = None
        self._wq = queue.Queue()
        self._pending = 0
        self._plock = threading.Lock()
        self._stop = threading.Event()
        self._threads = []

    @staticmethod
    def _real_serial(**kw):
        if serial is None:
            raise SerialException("chưa cài pyserial (pip install pyserial)")
        return serial.Serial(**kw)

    def _open(self, port, **kw):
        self.close()
        self._stop.clear()
        self.ser = self.factory(port=port, timeout=READ_TIMEOUT, write_timeout=WRITE_TIMEOUT, **kw)
        self._threads = [threading.Thread(target=f, daemon=True) for f in (self._reader, self._writer)]
        for t in self._threads:
            t.start()

    def close(self):
        self._stop.set()
        for t in self._threads:
            if t is not threading.current_thread():
                t.join(timeout=1.5)
        self._threads = []
        if self.ser is not None:
            try:
                self.ser.close()
            except Exception:
                pass
        self.ser = None
        self.cancel()

    def alive(self) -> bool:
        return any(t.is_alive() for t in self._threads)

    def join(self, timeout=None):
        for t in self._threads:
            t.join(timeout)

    @property
    def is_open(self) -> bool:
        return self.ser is not None and self.alive()

    def send(self, data: bytes):
        with self._plock:
            self._pending += len(data)
        self._wq.put(bytes(data))

    def pending(self) -> int:
        """Số byte đã giao cho luồng ghi mà chưa ghi xong."""
        return self._pending

    def cancel(self):
        """Bỏ mọi byte chưa ghi."""
        while True:
            try:
                data = self._wq.get_nowait()
            except queue.Empty:
                break
            with self._plock:
                self._pending -= len(data)

    def _lost(self, err):
        """Cổng hỏng: báo một lần rồi để các luồng tự thoát; không đóng ở đây để tránh tự join."""
        if not self._stop.is_set():
            self._stop.set()
            self.events.put(("disconnected", str(err)))

    def _reader(self):
        try:
            while not self._stop.is_set():
                data = self.ser.read(max(1, self.ser.in_waiting))
                if data:
                    self._on_data(data, time.monotonic())
        except Exception as e:          # SerialException, OSError khi rút cáp
            self._lost(e)

    def _writer(self):
        while not self._stop.is_set():
            try:
                data = self._wq.get(timeout=READ_TIMEOUT)
            except queue.Empty:
                continue
            for i in range(0, len(data), CHUNK):
                part = data[i:i + CHUNK]
                try:
                    if not self._stop.is_set():
                        self.ser.write(part)
                except SerialTimeoutException:
                    # shortcut: CTS giữ quá WRITE_TIMEOUT thì không biết đã ghi bao nhiêu byte của mẩu;
                    # coi như đã gửi (hiện ra ở "byte mất"). Báo để giao diện hiện cảnh báo.
                    self.events.put(("write_timeout",))
                except Exception as e:
                    self._lost(e)
                with self._plock:
                    self._pending -= len(part)

    def _on_data(self, data, t):
        raise NotImplementedError


class UartPort(_Port):
    """Cổng FT232RL nối rx/tx/rts_n của IP."""

    def open(self, port, baud=115200, bytesize=8, parity="N", stopbits=1, rtscts=False):
        self._open(port, baudrate=baud, bytesize=bytesize, parity=parity, stopbits=stopbits, rtscts=rtscts)

    def configure(self, baud, bytesize, parity, stopbits, rtscts):
        s = self.ser
        s.baudrate, s.bytesize, s.parity, s.stopbits, s.rtscts = baud, bytesize, parity, stopbits, rtscts

    def reset_buffers(self):
        self.cancel()
        self.ser.reset_input_buffer()
        self.ser.reset_output_buffer()

    def out_waiting(self) -> int:
        """Byte đã xuống driver/hệ điều hành mà chưa ra dây (pending() không thấy phần này)."""
        try:
            return int(self.ser.out_waiting) if self.ser else 0
        except Exception:
            return 0

    @property
    def cts(self) -> bool:
        """CTS của PC = rts_n của IP đảo (True: IP còn chỗ nhận)."""
        try:
            return bool(self.ser and self.ser.cts)
        except Exception:
            return False

    def send_break(self, duration=0.01):
        self.ser.send_break(duration)

    def _on_data(self, data, t):
        self.events.put(("rx", data, t))


class StmPort(_Port):
    """Cổng USB CDC của STM32: giải mã bản tin ngay trong luồng đọc."""

    def open(self, port):
        self.decoder = link.Decoder()
        self._open(port)

    def _on_data(self, data, t):
        for typ, seq, pl in self.decoder.feed(data):
            self.events.put(("msg", typ, seq, pl, t))


# =====================================================================
# Phần cứng giả lập
# =====================================================================
CAP_A = 37980           # trần chiều A do SPI (bảng 5.2), byte/s
CAP_B = 17000           # trần chiều B: mỗi byte hai khung SPI
TXQ_SIZE = 1024
OS_BUF = 4096           # bộ đệm ghi giả của cổng COM


def char_bits(nbits, parity, stop):
    return 1 + nbits + (parity != "N") + stop


class _SimSerial:
    """Phần chung của cổng giả: bộ đệm nhận, read có timeout."""

    def __init__(self, hw):
        self.hw = hw
        self.inbuf = bytearray()
        self.is_open = False
        self.broken = False
        self.timeout = READ_TIMEOUT
        self.write_timeout = WRITE_TIMEOUT

    def _open(self, **kw):
        for k, v in kw.items():
            if k != "port":
                setattr(self, k, v)
        with self.hw.cond:
            self.inbuf.clear()
        self.is_open, self.broken = True, False
        return self

    def close(self):
        self.is_open = False

    @property
    def in_waiting(self):
        return len(self.inbuf)

    def read(self, n=1):
        with self.hw.cond:
            if self.broken:
                raise SerialException("thiết bị giả bị rút")
            if not self.inbuf:
                self.hw.cond.wait(self.timeout)
            if self.broken:
                raise SerialException("thiết bị giả bị rút")
            data = bytes(self.inbuf[:n])
            del self.inbuf[:n]
            return data

    def reset_input_buffer(self):
        with self.hw.cond:
            self.inbuf.clear()


class _SimUartSerial(_SimSerial):
    def __init__(self, hw):
        super().__init__(hw)
        self.outbuf = bytearray()                   # PC -> rx của IP
        self.baudrate, self.bytesize, self.parity, self.stopbits, self.rtscts = 115200, 8, "N", 1, False

    def write(self, data):
        deadline = time.monotonic() + self.write_timeout
        with self.hw.cond:
            while len(self.outbuf) > OS_BUF:        # giống bộ đệm hệ điều hành: đầy thì chờ
                left = deadline - time.monotonic()
                if left <= 0:
                    raise SerialTimeoutException("Write timeout")
                self.hw.cond.wait(left)
            self.outbuf += data
        return len(data)

    def reset_output_buffer(self):
        with self.hw.cond:
            self.outbuf.clear()

    @property
    def out_waiting(self):
        return len(self.outbuf)

    @property
    def cts(self):
        return not self.hw.rts_n()

    def send_break(self, duration=0.01):
        with self.hw.cond:
            self.hw.ip_receive(0x00, perr=False, ferr=True)    # BREAK = một byte 0x00 lỗi khung


class _SimStmSerial(_SimSerial):
    def __init__(self, hw):
        super().__init__(hw)
        self.dec = link.Decoder()

    def write(self, data):
        with self.hw.cond:
            for typ, seq, pl in self.dec.feed(data):
                self.hw.stm_command(typ, seq, pl)
        return len(data)


class SimHw:
    """IP tt_um_hust_apb_uart + firmware STM32 mô phỏng ở mức byte, một luồng nhịp 2 ms.

    drop, flip: xác suất mất byte và lật 1 bit trên mỗi byte truyền qua UART.
    drop_at["A"/"B"]: tập chỉ số byte bị bỏ (cho test tất định). flipped: số bit đã lật mỗi chiều.
    speed: nhân tốc độ (test chạy nhanh). sw0: công tắc chặn phát.
    """

    def __init__(self, drop=0.0, flip=0.0, speed=1.0, seed=1):
        self.drop, self.flip, self.speed = drop, flip, speed
        self.rng = random.Random(seed)
        self.cond = threading.Condition(threading.RLock())
        self.flipped = {"A": 0, "B": 0}
        self.drop_at = {"A": set(), "B": set()}
        self._count = {"A": 0, "B": 0}
        self._credit = {"A": 0.0, "B": 0.0}
        self.sw0 = False
        self.mode = 0x01                            # auto_rx = 1, pc_rts = 0
        self.txq = bytearray()
        self.t0 = time.monotonic()
        self._ip_reset()
        self._stats_reset()
        self.uart = _SimUartSerial(self)
        self.stm = _SimStmSerial(self)
        self._seq = 0
        self._next_stats = 0.0
        self._run = True
        self._thread = threading.Thread(target=self._loop, daemon=True)
        self._thread.start()

    # ---------- trạng thái ----------
    def _ip_reset(self):
        self.ip_cfg, self.ip_baud, self.ip_ier, self.ip_txdata = 0, 0x900D, 0, 0
        self.rx_hold = None                         # byte trong RXDATA (rx_done = 1)
        self.perr = self.ferr = self.ovr = False
        self.tx_busy = False                        # tx_done = not tx_busy
        self._irq_prev = False

    def _stats_reset(self):
        self.st = dict.fromkeys(link.STATS_FIELDS[:15], 0)
        self.rx_batch = bytearray()
        self.rx_read_idx = 0

    def close(self):
        self._run = False
        self._thread.join(timeout=1)

    def unplug(self, which):
        """Giả lập rút cáp: lần đọc kế của cổng đó ném SerialException."""
        with self.cond:
            getattr(self, which).broken = True
            self.cond.notify_all()

    def now_us(self):
        return int((time.monotonic() - self.t0) * 1e6) & 0xFFFFFFFF

    def ip_frame(self):
        c = self.ip_cfg
        return (c & 3) + 5, regs.frame_name(c)[1], 2 if c & 4 else 1

    def irq(self):
        err = self.perr or self.ferr or self.ovr
        return bool((self.ip_ier & 1 and not self.tx_busy) or (self.ip_ier & 2 and self.rx_hold is not None)
                    or (self.ip_ier & 4 and err))

    def _irq_update(self):
        level = self.irq()
        if level and not self._irq_prev:
            self.st["irq_edges"] += 1
        self._irq_prev = level

    def rts_n(self):
        return self.rx_hold is not None or bool(self.ip_cfg & 0x40)

    def pins(self):
        return ((self.rx_hold is not None) | (not self.tx_busy) << 1 | self.irq() << 2 | self.perr << 3)

    def stat(self):
        return (int(not self.tx_busy) | (self.rx_hold is not None) << 1 | self.perr << 2
                | (self.ip_cfg & 0x20) >> 1 | (self.ip_cfg & 0x40) >> 1 | self.ferr << 6 | self.ovr << 7)

    # ---------- đường truyền ----------
    def _garble(self, b, src, dst):
        """Byte gửi theo khung src nhận theo khung dst -> (byte, perr, ferr). Mô hình gần đúng."""
        (sb, sp, ss, sbaud), (db, dp, ds, dbaud) = src, dst
        if sbaud != dbaud:
            return self.rng.randrange(1 << db), self.rng.random() < 0.5, True
        if sb < db:
            b |= ((1 << db) - 1) ^ ((1 << sb) - 1)  # bit dư lấy từ parity/stop = 1
        b &= (1 << db) - 1
        return b, dp != "N" and dp != sp, False

    def _pc_frame(self):
        u = self.uart
        return u.bytesize, u.parity, u.stopbits, u.baudrate

    def _ip_frame_full(self):
        n, p, s = self.ip_frame()
        return n, p, s, regs.BAUD_OF.get(self.ip_baud, -1)

    def _line(self, d, b, nbits):
        """Mất byte hoặc lật bit trên dây. Trả None nếu mất."""
        i = self._count[d]
        self._count[d] += 1
        if i in self.drop_at[d] or (self.drop and self.rng.random() < self.drop):
            return None
        if self.flip and self.rng.random() < self.flip:
            b ^= 1 << self.rng.randrange(nbits)
            self.flipped[d] += 1
        return b

    def ip_receive(self, b, perr, ferr):
        """Một khung đến rx của IP, rồi firmware đọc ngay nếu auto_rx (giống engine.c)."""
        if self.ip_cfg & 0x40:                      # rx_dis
            return
        if self.rx_hold is not None:
            self.ovr = True                         # giữ byte cũ, bỏ byte mới
        else:
            self.rx_hold, self.perr, self.ferr, self.ovr = b, perr, ferr, False
        self._irq_update()
        if self.mode & 1:
            self._fw_read()

    def _fw_read(self):
        if self.ip_ier == 4 and (self.perr or self.ferr or self.ovr):
            st = self.st
            st["parity_cnt"] += self.perr
            st["frame_cnt"] += self.ferr
            st["overrun_cnt"] += self.ovr
            self._send(link.RX_ERROR, None, st["rx_bytes"].to_bytes(4, "little") + bytes([self.stat()]))
        b = self.rx_hold
        self.rx_hold, self.perr, self.ferr, self.ovr = None, False, False, False
        self._irq_update()
        now = self.now_us()
        if self.st["rx_bytes"] == 0:
            self.st["rx_first_us"] = now
        self.st["rx_last_us"] = now
        self.st["rx_bytes"] += 1
        self.rx_batch.append(b)

    def _tick(self, dt):
        u = self.uart
        pc, ip = self._pc_frame(), self._ip_frame_full()
        # Chiều A: PC -> rx của IP. Có RTS/CTS thì PC dừng khi rts_n = 1.
        rate = min(u.baudrate / char_bits(u.bytesize, u.parity, u.stopbits), CAP_A) * self.speed
        self._credit["A"] = min(self._credit["A"] + rate * dt, 4096)
        done = 0
        while self._credit["A"] >= 1 and done < len(u.outbuf):
            if u.rtscts and self.rts_n():
                break
            self._credit["A"] -= 1
            b = self._line("A", u.outbuf[done], u.bytesize)
            done += 1
            if b is not None:
                self.ip_receive(*self._garble(b, pc, ip))
        del u.outbuf[:done]
        # Chiều B: firmware ghi TXDATA + CTRL khi IP rảnh; IP phát khi SW0 = 0.
        n, p, s, baud = ip
        rate = min((baud if baud > 0 else 115200) / char_bits(n, p, s), CAP_B) * self.speed
        self._credit["B"] = min(self._credit["B"] + rate * dt, 4096)
        while True:
            if not self.tx_busy and self.txq and not self.ip_cfg & 0x20:
                self.ip_txdata = self.txq.pop(0)
                self.tx_busy = True
                now = self.now_us()
                if self.st["tx_bytes"] == 0:
                    self.st["tx_first_us"] = now
                self.st["tx_last_us"] = now
                self.st["tx_bytes"] += 1
                self._irq_update()
            if not self.tx_busy or self.sw0 or self._credit["B"] < 1:
                break
            self._credit["B"] -= 1
            self.tx_busy = False
            self._irq_update()
            b = self._line("B", self.ip_txdata, n)
            if b is not None and u.is_open:
                u.inbuf.append(self._garble(b, ip, pc)[0])

    def _loop(self):
        last = time.monotonic()
        while self._run:
            time.sleep(0.002)
            now = time.monotonic()
            with self.cond:
                self._tick(now - last)
                while self.rx_batch:                # RX_DATA (firmware gom theo 1 ms)
                    chunk = bytes(self.rx_batch[:196])
                    del self.rx_batch[:196]
                    self._send(link.RX_DATA, None, self.rx_read_idx.to_bytes(4, "little") + chunk)
                    self.rx_read_idx += len(chunk)
                if now >= self._next_stats:
                    self._next_stats = now + 0.1
                    self._send_stats()
                self.cond.notify_all()
            last = now

    # ---------- phía USB của firmware ----------
    def _send(self, typ, seq, pl=b""):
        if seq is None:
            seq, self._seq = self._seq, (self._seq + 1) & 0xFF
        if self.stm.is_open:
            self.stm.inbuf += link.encode(typ, seq, pl)
            self.cond.notify_all()                  # luồng đọc cổng giả thức dậy ngay

    def _send_stats(self):
        st = dict(self.st, now_us=self.now_us(), tx_free=TXQ_SIZE - len(self.txq),
                  pins=self.pins(), flags=self.mode)
        self._send(link.STATS, None, link._STATS.pack(*(st[k] & 0xFFFFFFFF for k in link.STATS_FIELDS)))

    def _fw_rejects(self, m):
        """Giống app.c: từ chối đọc RXDATA lúc auto_rx, ghi TXDATA/start_tx lúc hàng đợi TX chưa rỗng."""
        cmd = m[0]
        if cmd & 0x70:
            return False
        idx, wr = cmd & 0x0F, cmd & 0x80
        if not wr and idx == 1:
            return bool(self.mode & 1)
        start = m[5] & 1 and not m[4] & 1
        return bool(wr and (idx == 0 or (idx == 3 and start)) and self.txq)

    def stm_command(self, typ, seq, pl):
        R = 0x80
        if typ == link.HELLO:
            self._send(typ | R, seq, bytes([1]) + (2250).to_bytes(2, "little") + TXQ_SIZE.to_bytes(2, "little"))
        elif typ == link.MODE:
            if pl:
                self.mode = pl[0] & 3
                if self.mode & 1 and self.rx_hold is not None:
                    self._fw_read()
            self._send(typ | R, seq, bytes([self.mode]))
        elif typ == link.SPI_XFER and len(pl) == 7:
            if self._fw_rejects(pl):
                self._send(typ | R, seq, bytes([1]) + pl + bytes(7))
            else:
                self._send(typ | R, seq, bytes([0]) + pl + self.spi_frame(pl))
        elif typ == link.TX_DATA:
            ok = 0 < len(pl) <= TXQ_SIZE - len(self.txq)
            if ok:
                self.txq += pl
            self._send(typ | R, seq, bytes([len(pl) if ok else 0]) + (TXQ_SIZE - len(self.txq)).to_bytes(2, "little"))
        elif typ == link.TX_FLUSH:
            self.txq.clear()
            self._send(typ | R, seq)
        elif typ == link.STATS_RESET:
            self._stats_reset()
            self._send(typ | R, seq)

    def spi_frame(self, mosi):
        """Một khung SPI vào uart_regs: trả 7 byte MISO (spec mục 4, lỗi E1..E5)."""
        cmd = mosi[0]
        if cmd & 0x70:
            return bytes(6) + b"\x02"               # cmd_err
        idx, wr = cmd & 0x0F, bool(cmd & 0x80)
        v = int.from_bytes(mosi[2:6], "big")
        tx_done = not self.tx_busy
        busy = self.tx_busy or False                # rx_busy luôn 0 ở mức byte
        soft = idx == regs.CTRL and v & 0x100
        start = idx == regs.CTRL and v & 1 and not soft
        err = (idx >= 7
               or (wr and idx in (regs.RXDATA, regs.STAT))
               or (wr and not tx_done and (idx == regs.TXDATA or start))
               or (wr and busy and idx in (regs.CFG, regs.BAUD_REG))
               or (wr and idx == regs.BAUD_REG and v & 0xFFF == 0))
        if err:
            return bytes(6) + b"\x01"
        out = 0
        if wr:
            if idx == regs.TXDATA:
                self.ip_txdata = v & 0xFF
            elif idx == regs.CFG:
                self.ip_cfg = v & 0x7F
            elif idx == regs.BAUD_REG:
                self.ip_baud = v & 0xFFFF
            elif idx == regs.IER:
                self.ip_ier = v & 7
            elif soft:
                self._ip_reset()
                self.txq.clear()
            elif start and not self.ip_cfg & 0x20:
                self.tx_busy = True
        else:
            out = {regs.TXDATA: self.ip_txdata, regs.RXDATA: self.rx_hold or 0, regs.CFG: self.ip_cfg,
                   regs.STAT: self.stat(), regs.BAUD_REG: self.ip_baud, regs.IER: self.ip_ier}.get(idx, 0)
            if idx == regs.RXDATA:
                self.rx_hold, self.perr, self.ferr, self.ovr = None, False, False, False
        self._irq_update()
        return bytes(2) + out.to_bytes(4, "big") + b"\x00"


class SimUart(UartPort):
    def __init__(self, hw: SimHw):
        super().__init__(factory=hw.uart._open)


class SimStm(StmPort):
    def __init__(self, hw: SimHw):
        super().__init__(factory=hw.stm._open)
