# Task A1: link.py theo mục 2.1 và 5 bản tin mẫu ở mục 2.3.
from link import crc16, encode, Decoder

SAMPLES = [
    (0x01, 0, b"", "A5 01 00 00 AC FB"),
    (0x02, 1, bytes([0x03]), "A5 02 01 01 03 CA 5D"),
    (0x03, 2, bytes.fromhex("85000000D00600"), "A5 03 02 07 85 00 00 00 D0 06 00 E5 4C"),
    (0x03, 2, bytes.fromhex("04000000000000"), "A5 03 02 07 04 00 00 00 00 00 00 4F 90"),
    (0x04, 3, b"Hi", "A5 04 03 02 48 69 5C 14"),
]


def test_crc():
    assert crc16(b"123456789") == 0x29B1


def test_encode_samples():
    for typ, seq, pl, wire in SAMPLES:
        assert encode(typ, seq, pl) == bytes.fromhex(wire)


def test_decode_byte_by_byte():
    d = Decoder()
    got = []
    for _, _, _, wire in SAMPLES:
        for b in bytes.fromhex(wire):
            got += d.feed(bytes([b]))
    assert got == [(t, s, p) for t, s, p, _ in SAMPLES]


def test_bad_crc_does_not_lose_following():
    bad = bytearray(bytes.fromhex(SAMPLES[4][3]))
    bad[6] ^= 0xFF
    stream = bytes(bad) + b"".join(bytes.fromhex(w) for _, _, _, w in SAMPLES[1:4])
    assert [m[0] for m in Decoder().feed(stream)] == [0x02, 0x03, 0x03]


def test_len_over_200_dropped():
    stream = bytes([0xA5, 0x04, 0x00, 201]) + bytes.fromhex(SAMPLES[0][3])
    assert Decoder().feed(stream) == [(0x01, 0, b"")]
