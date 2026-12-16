# Task A2: regs.py theo mục 2.3 và 4.2; hàm kiểm dữ liệu nhập (task A4).
import pytest
import regs


def test_frames():
    assert regs.write(5, 0xD006) == bytes.fromhex("85000000D00600")
    assert regs.read(4) == bytes.fromhex("04000000000000")
    assert regs.write(3, 0x100) == bytes.fromhex("83000000010000")   # soft_rst


def test_cfg():
    assert regs.cfg(8, "E", 1) == 0x1B
    assert regs.cfg(7, "O", 2) == 0x0E
    assert regs.cfg(8, "N", 1) == 0x03
    assert regs.cfg(8, "N", 1, tx_dis=True) == 0x23


def test_baud_table():
    assert regs.BAUD[230400] == 0xD006 and regs.BAUD[115200] == 0x900D and regs.BAUD[2400] == 0x128B
    assert len(regs.BAUD) == 10


def test_describe():
    stat = regs.describe(regs.read(4), bytes.fromhex("00000000008300"))
    assert "tx_done" in stat and "rx_done" in stat and "overrun" in stat
    err = regs.describe(regs.write(2, 0x03), bytes.fromhex("00000000000001"))
    assert "pslverr" in err
    assert "cmd_err" in regs.describe(bytes.fromhex("10000000000000"), bytes.fromhex("00000000000002"))
    assert "230400" in regs.describe(regs.write(5, 0xD006), None)


def test_parse_input():
    assert regs.parse_input("Hello", hex_mode=False, nbits=8) == b"Hello"
    assert regs.parse_input("41 42 0a", hex_mode=True, nbits=8) == b"AB\n"
    with pytest.raises(ValueError):
        regs.parse_input("4G", hex_mode=True, nbits=8)
    with pytest.raises(ValueError):
        regs.parse_input("41 4", hex_mode=True, nbits=8)
    with pytest.raises(ValueError):                       # khung 7 bit: không tự cắt bit
        regs.parse_input("80", hex_mode=True, nbits=7)
    with pytest.raises(ValueError):
        regs.parse_input("é", hex_mode=False, nbits=7)


def test_parse_input_utf8():
    # Chế độ ASCII mã hoá UTF-8: chữ Việt có dấu thành 2-3 byte, ASCII giữ nguyên 1 byte.
    assert regs.parse_input("Xin chào", hex_mode=False, nbits=8) == "Xin chào".encode("utf-8")
    assert regs.parse_input("đ", hex_mode=False, nbits=8) == b"\xc4\x91"
    assert regs.parse_input("ệ", hex_mode=False, nbits=8) == b"\xe1\xbb\x87"
    with pytest.raises(ValueError):                       # khung 7 bit: byte UTF-8 > 0x7F bị chặn
        regs.parse_input("đ", hex_mode=False, nbits=7)


def test_show_text():
    assert regs.show_text("Xin chào đây".encode("utf-8")) == "Xin chào đây"
    # Ký tự điều khiển và byte không phải UTF-8 hiện dạng \x.., không làm vỡ dòng log
    assert regs.show_text(b"A\n\xff") == "A\\x0A\\xff"


def test_text_view_split_char():
    # Một chữ có dấu bị cắt ngang giữa hai lần nhận vẫn hiện đúng
    v = regs.TextView()
    assert v.feed(b"ch\xc3") == "ch"
    assert v.feed(b"\xa0o") == "ào"
    v.feed(b"\xc4")
    v.reset()                                             # nút Xóa: bỏ nửa ký tự còn dở
    assert v.feed(b"A") == "A"
