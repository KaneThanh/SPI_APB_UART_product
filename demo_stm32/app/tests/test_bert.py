# Task A1: bert.py theo bảng ở task A1 (run = 7, nạp theo mẩu 37 byte, cuối cùng feed(b"", end=True)).
import random
from bert import Checker, make_packet, PKT


def stream(n, nbits, run=7, start=0):
    return bytearray(b"".join(make_packet(start + i, run, nbits) for i in range(n)))


def check(data, nbits, run=7, start=0):
    c = Checker(run, nbits)
    c.next = start
    for i in range(0, len(data), 37):
        c.feed(bytes(data[i:i + 37]))
    c.feed(b"", end=True)
    return c


def test_clean_all_widths():
    for n in (5, 6, 7, 8):
        c = check(stream(200, n), n)
        assert (c.ok, c.bit_err, c.bits) == (200, 0, 200 * 64 * n)


def test_two_bit_flips():
    d = stream(100, 8)
    d[10 * PKT + 20] ^= 0x04
    d[20 * PKT + 50] ^= 0x01
    c = check(d, 8)
    assert (c.ok, c.bad, c.bit_err, c.lost) == (98, 2, 2, 0)


def test_one_byte_deleted():
    d = stream(100, 8)
    del d[10 * PKT + 30]
    c = check(d, 8)
    assert (c.ok, c.lost, c.bit_err, c.slips) == (99, 1, 0, 1)


def test_fifty_random_deletions():
    d = stream(1000, 8)
    rng = random.Random(1)
    pos = sorted(rng.sample(range(len(d)), 50), reverse=True)
    hit = {p // PKT for p in pos}
    for p in pos:
        del d[p]
    c = check(d, 8)
    assert c.bit_err == 0
    assert c.lost == len(hit)


def test_seq_wraps():
    c = check(stream(15, 8, start=65530), 8, start=65530)
    assert (c.ok, c.lost) == (15, 0)


def test_other_run_ignored():
    c = check(stream(50, 8, run=6), 8, run=7)
    assert (c.ok, c.bits) == (0, 0)
