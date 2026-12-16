"""Tạo gói biết trước và đếm lỗi bit / mất gói (phụ lục kế hoạch, chép nguyên)."""
import random

PKT = 64                                        # symbol trong một gói
SYNC = bytes([0x15, 0x0A, 0x1F, 0x00])          # hợp lệ với cả khung 5 bit

def make_packet(seq: int, run: int, nbits: int) -> bytes:
    seq &= 0xFFFF
    head = SYNC + bytes(0x10 | (seq >> s) & 0xF for s in (12, 8, 4, 0))
    mask = (1 << nbits) - 1
    body = random.Random(run << 16 | seq).randbytes(PKT - 8)
    return head + bytes(b & mask for b in body)

def dist(a: bytes, b: bytes) -> int:
    return bin(int.from_bytes(a, "big") ^ int.from_bytes(b, "big")).count("1")

class Checker:
    def __init__(self, run: int, nbits: int):
        self.run, self.nbits = run, nbits
        self.buf, self.next, self.locked = bytearray(), 0, False
        self.rx_bytes = self.ok = self.bad = self.lost = self.slips = self.bits = self.bit_err = 0

    def feed(self, data: bytes, end: bool = False) -> None:      # end=True: hết luồng, xử lý nốt gói cuối
        self.rx_bytes += len(data)
        self.buf += data
        limit = PKT * self.nbits // 10          # sai quá 10% số bit: coi là lệch byte, không phải lỗi bit
        while len(self.buf) >= PKT:
            raw = bytes(self.buf[:PKT])
            if self.locked:
                full = self.next
            elif raw[:4] == SYNC and all(b & 0xF0 == 0x10 for b in raw[4:8]):
                seq = 0
                for b in raw[4:8]:
                    seq = seq << 4 | b & 0xF
                full = self.next + (seq - self.next) % 0x10000
            else:
                del self.buf[0]
                continue
            err = dist(raw, make_packet(full, self.run, self.nbits))
            after = self.buf[PKT:PKT + 4]
            if err and len(after) < 4 and not end:
                return                          # gói có lỗi: chờ đầu gói sau để biết lỗi bit hay mất byte
            if err > limit or (err and len(after) == 4 and dist(after, SYNC) > 4):
                self.slips += self.locked
                self.locked = False
                del self.buf[0]
                continue
            self.lost += full - self.next       # gồm cả gói bị hỏng do mất byte
            self.next, self.locked = full + 1, True
            self.bits += PKT * self.nbits
            self.bit_err += err
            self.ok += err == 0
            self.bad += err > 0
            del self.buf[:PKT]
