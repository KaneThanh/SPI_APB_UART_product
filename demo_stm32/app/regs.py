"""Dựng và diễn giải khung SPI 56 bit của IP (spec mục 4, 13; kế hoạch mục 2.3, 4.2)."""

import codecs

NAMES = ["TXDATA", "RXDATA", "CFG", "CTRL", "STAT", "BAUD", "IER"]
TXDATA, RXDATA, CFG, CTRL, STAT, BAUD_REG, IER = range(7)

# Baud -> giá trị thanh ghi BAUD ở pclk 25 MHz (mục 4.2).
BAUD = {2400: 0x128B, 4800: 0x8145, 9600: 0xC0A2, 19200: 0x6051, 38400: 0xB028,
        57600: 0x201B, 115200: 0x900D, 230400: 0xD006, 460800: 0x6003, 921600: 0xB001}
BAUD_OF = {v: k for k, v in BAUD.items()}

STAT_BITS = ["tx_done", "rx_done", "parity_err", "rx_busy", "tx_dis", "rx_dis", "frame_err", "overrun"]
IER_BITS = ["tx_ie", "rx_ie", "err_ie"]


def write(idx: int, value: int) -> bytes:
    """Khung ghi: cmd = 0x80 | idx, byte 2..5 = data[31:0] (byte cao trước)."""
    return bytes([0x80 | idx, 0]) + (value & 0xFFFFFFFF).to_bytes(4, "big") + b"\x00"


def read(idx: int) -> bytes:
    return bytes([idx, 0, 0, 0, 0, 0, 0])


def cfg(data: int, parity: str, stop: int, tx_dis=False, rx_dis=False) -> int:
    """CFG = (N - 5) | stop2 << 2 | parity_en << 3 | even << 4 | tx_dis << 5 | rx_dis << 6."""
    return ((data - 5) | (stop == 2) << 2 | (parity != "N") << 3 | (parity == "E") << 4
            | bool(tx_dis) << 5 | bool(rx_dis) << 6)


def frame_name(c: int) -> str:
    """0x1B -> '8E1'."""
    par = "N" if not c & 0x08 else ("E" if c & 0x10 else "O")
    return f"{(c & 3) + 5}{par}{2 if c & 4 else 1}"


def bits_text(v: int, names) -> str:
    on = [n for i, n in enumerate(names) if v >> i & 1]
    return ", ".join(on) if on else "-"


def value_text(idx: int, v: int) -> str:
    """Giá trị thanh ghi kèm ý nghĩa, dùng cho cả dòng ghi và dòng đọc."""
    if idx == STAT:
        return f"STAT = 0x{v:02X}: {bits_text(v, STAT_BITS)}"
    if idx == CFG:
        extra = "".join([", tx_dis" if v & 0x20 else "", ", rx_dis" if v & 0x40 else ""])
        return f"CFG = 0x{v:02X} ({frame_name(v)}{extra})"
    if idx == BAUD_REG:
        b = BAUD_OF.get(v & 0xFFFF)
        return f"BAUD = 0x{v:04X}" + (f" ({b})" if b else "")
    if idx == IER:
        return f"IER = 0x{v:X}: {bits_text(v, IER_BITS)}"
    if idx == CTRL:
        return "CTRL." + ("soft_rst" if v & 0x100 else "start_tx" if v & 1 else f"0x{v:X}")
    name = NAMES[idx] if idx < 7 else f"REG{idx}"
    return f"{name} = 0x{v:02X}" + (f" '{chr(v)}'" if 32 <= v < 127 else "")


def _pslverr_reason(mosi: bytes) -> str:
    """Đoán lỗi E1..E5 từ khung gửi (spec mục 4)."""
    idx, wr, v = mosi[0] & 0x0F, mosi[0] & 0x80, int.from_bytes(mosi[2:6], "big")
    if idx >= 7:
        return "địa chỉ sai (E1)"
    if wr and idx in (RXDATA, STAT):
        return "ghi thanh ghi chỉ đọc (E2)"
    if wr and idx == BAUD_REG and v & 0xFFF == 0:
        return "BAUD = 0 (E5)"
    if wr and idx in (CFG, BAUD_REG):
        return "IP đang bận (E4)"
    if wr and idx in (TXDATA, CTRL):
        return "IP đang phát, tx_done = 0 (E3)"
    return "?"


def describe(mosi: bytes, miso: bytes | None) -> str:
    """miso None: mô tả thao tác. Có miso: mô tả kết quả."""
    cmd = mosi[0]
    idx, wr = cmd & 0x0F, bool(cmd & 0x80)
    if miso is None:
        if cmd & 0x70:
            return f"KHUNG LẠ cmd = 0x{cmd:02X}"
        if wr:
            return "GHI " + value_text(idx, int.from_bytes(mosi[2:6], "big"))
        return "ĐỌC " + (NAMES[idx] if idx < 7 else f"REG{idx}")
    if miso[6] & 2:
        return "LỖI cmd_err: cmd[6:4] ≠ 0"
    if miso[6] & 1:
        return "LỖI pslverr: " + _pslverr_reason(mosi)
    if wr or cmd & 0x70:
        return "OK"
    return value_text(idx, int.from_bytes(miso[2:6], "big"))


def parse_input(text: str, hex_mode: bool, nbits: int) -> bytes:
    """Chuỗi người dùng nhập -> byte để gửi. ValueError khi sai, kể cả byte vượt khung nbits:
    báo lỗi trước khi gửi, không tự cắt bit (kế hoạch Phần "Các trường hợp dễ gây lỗi")."""
    if hex_mode:
        digits = "".join(text.split())
        if len(digits) % 2 or any(c not in "0123456789abcdefABCDEF" for c in digits):
            raise ValueError("HEX sai: cần các cặp chữ số 0-9, A-F")
        data = bytes.fromhex(digits)
    else:
        # UTF-8: gõ được tiếng Việt có dấu (2-3 byte mỗi chữ); ký tự ASCII vẫn đúng 1 byte.
        try:
            data = text.encode("utf-8")
        except UnicodeEncodeError:                        # chỉ xảy ra với ký tự hỏng (surrogate lẻ)
            raise ValueError("Có ký tự không mã hoá được") from None
    bad = [b for b in data if b >> nbits]
    if bad:
        raise ValueError(f"Khung {nbits} bit không gửi được byte 0x{bad[0]:02X} (> 0x{(1 << nbits) - 1:02X})")
    return data


# ---------- Hiển thị byte nhận được dạng chữ ----------
def _printable(text: str) -> str:
    """Ký tự điều khiển (xuống dòng, tab...) hiện \\xNN để một khối dữ liệu luôn nằm trên một dòng log."""
    return "".join(c if c.isprintable() else f"\\x{ord(c):02X}" for c in text)


def show_text(data: bytes) -> str:
    """Giải mã UTF-8 một lần (dữ liệu gửi đi, dòng rút gọn khi đo). Byte không hợp lệ hiện \\xNN."""
    return _printable(data.decode("utf-8", "backslashreplace"))


class TextView:
    """Giải mã UTF-8 theo dòng chảy cho màn hình nhận: chữ có dấu bị cắt giữa hai lần nhận
    (USB, UART trả về từng mẩu) được giữ lại nửa đầu, ghép với mẩu sau rồi mới hiện."""

    def __init__(self):
        self.reset()

    def reset(self):
        self._dec = codecs.getincrementaldecoder("utf-8")("backslashreplace")

    def feed(self, data: bytes) -> str:
        return _printable(self._dec.decode(data))
