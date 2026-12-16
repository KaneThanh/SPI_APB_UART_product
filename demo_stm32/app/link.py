"""Khung bản tin USB giữa app và STM32 (kế hoạch mục 2.1, 2.2).

A5 | TYPE | SEQ | LEN (<= 200) | PAYLOAD | CRC16 (byte thấp trước)
"""
import struct

SOF, MAX_LEN = 0xA5, 200

# Mã bản tin (mục 2.2). Trả lời = lệnh | 0x80.
HELLO, MODE, SPI_XFER, TX_DATA, TX_FLUSH, STATS_RESET = 0x01, 0x02, 0x03, 0x04, 0x05, 0x06
RX_DATA, RX_ERROR, STATS = 0x90, 0x91, 0x92

STATS_FIELDS = ("now_us rx_bytes tx_bytes parity_cnt frame_cnt overrun_cnt spi_frames spi_err "
                "rx_drop irq_edges rx_first_us rx_last_us tx_first_us tx_last_us "
                "rx_lat_max_us tx_free pins flags").split()
_STATS = struct.Struct("<14IHHBB")          # 62 byte, mục 2.4


def crc16(data: bytes) -> int:
    """CRC-16/CCITT-FALSE: poly 0x1021, khởi tạo 0xFFFF."""
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def encode(typ: int, seq: int, payload: bytes = b"") -> bytes:
    body = bytes([typ, seq & 0xFF, len(payload)]) + bytes(payload)
    return bytes([SOF]) + body + struct.pack("<H", crc16(body))


def parse_stats(pl: bytes) -> dict:
    return dict(zip(STATS_FIELDS, _STATS.unpack(pl)))


class Decoder:
    """Giải mã luồng byte; feed trả về các bản tin (typ, seq, payload) đúng CRC."""

    def __init__(self):
        self.buf = bytearray()

    def feed(self, data: bytes) -> list:
        self.buf += data
        out, buf = [], self.buf
        while True:
            i = buf.find(SOF)                       # bỏ rác trước A5
            if i < 0:
                buf.clear()
                break
            del buf[:i]
            if len(buf) < 4:
                break
            n = buf[3]
            if n > MAX_LEN:                         # LEN hỏng: bỏ A5 này, tìm A5 kế
                del buf[0]
                continue
            if len(buf) < n + 6:
                break                               # chờ thêm byte
            if crc16(buf[1:4 + n]) != buf[4 + n] | buf[5 + n] << 8:
                del buf[0]                          # CRC sai: bỏ A5 này, tìm A5 kế
                continue
            out.append((buf[1], buf[2], bytes(buf[4:4 + n])))
            del buf[:n + 6]
        return out
