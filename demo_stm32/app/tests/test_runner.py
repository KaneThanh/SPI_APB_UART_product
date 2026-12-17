# Task A5, A6: trình tự áp dụng cấu hình và đo hiệu năng, kiểm bằng giả lập.
import time
import pytest
import regs
import ports
from runner import Hub, Runner, Conf, apply_config, rts_required, ber_text


def make(**kw):
    hw = ports.SimHw(**kw)
    uart, stm = ports.SimUart(hw), ports.SimStm(hw)
    uart.open("SIM")
    stm.open("SIM")
    hub = Hub(uart, stm)
    hub.start()
    return hw, hub


@pytest.fixture
def env():
    made = []

    def f(**kw):
        hw, hub = make(**kw)
        made.append((hw, hub))
        return hw, hub
    yield f
    for hw, hub in made:
        hub.close()
        hw.close()


def test_apply_ok(env):
    hw, hub = env()
    ok, msg = apply_config(hub, Conf(230400, 8, "E", 1, False))
    assert ok, msg
    assert hub.badge() == "PC = IP"
    assert hw.ip_cfg == 0x1B and hw.ip_baud == 0xD006 and hw.ip_ier == 0x04
    assert hw.uart.baudrate == 230400 and hw.uart.parity == "E"


def test_apply_sw0_stuck(env):
    hw, hub = env()
    assert apply_config(hub, Conf(115200, 8, "N", 1, False))[0]
    hw.sw0 = True
    hub.tx_data(b"x")
    time.sleep(0.1)
    t0 = time.monotonic()
    ok, msg = apply_config(hub, Conf(230400, 8, "N", 1, False))
    assert not ok and "SW0" in msg
    assert 0.9 < time.monotonic() - t0 < 2.5


def test_soft_reset_badge(env):
    hw, hub = env()
    assert apply_config(hub, Conf(115200, 8, "N", 1, False))[0]
    hub.xfer(regs.write(3, 0x100))
    assert hub.badge() == "PC ≠ IP"


def test_lost_bytes_not_ber(env):
    hw, hub = env(speed=50)
    assert apply_config(hub, Conf(115200, 8, "N", 1, False))[0]
    hw.drop_at["A"] = set(range(5000, 100000, 9500))      # đúng 10 byte
    assert len(hw.drop_at["A"]) == 10
    r = Runner(hub)
    r.start("A", 30.0, max_bytes=100_032)
    r.wait()
    a = r.result()["A"]
    assert a["sent"] == 100_032
    assert a["lost_bytes"] == 10
    assert a["bit_err"] == 0
    assert a["ber_text"].startswith("<")


def test_reset_zeroes(env):
    hw, hub = env(speed=20)
    assert apply_config(hub, Conf(115200, 8, "N", 1, False))[0]
    r = Runner(hub)
    r.start("AB", 0.5)
    r.wait()
    assert r.result()["A"]["received"] > 0
    r.reset()
    res = r.result()
    for d in res.values():
        assert d["sent"] == 0 and d["received"] == 0 and d["bits"] == 0 and d["bit_err"] == 0


def test_rts_rule_and_ber_text():
    assert rts_required(460800, 8, "N", 1) and rts_required(921600, 8, "N", 1)
    assert not rts_required(230400, 8, "N", 1)
    assert ber_text(0, 3_000_000).startswith("<")
    assert ber_text(3, 1_000_000) == "3.0e-06"


def test_stop_ends_sweep(env):
    """Bấm Dừng khi đang quét: dừng cả lần quét, không chạy tiếp các cấu hình sau."""
    hw, hub = env(speed=20)
    r = Runner(hub)
    items = [(Conf(115200, 8, "N", 1, False), "A")] * 3
    done = []
    for rows in r.sweep(items, 0.3):
        done.append(rows)
        r.stop()                                    # như bấm Dừng sau cấu hình đầu
    assert len(done) == 1
    # Quét lần sau vẫn chạy được (cờ dừng không kẹt lại).
    assert len(list(r.sweep(items[:2], 0.3))) == 2


def test_low_baud_no_false_loss(env):
    """2400 baud: byte còn nằm trong bộ đệm cổng lúc hết giờ không được tính là mất (mục 4.4: chốt sau khi ngừng gửi)."""
    hw, hub = env()
    assert apply_config(hub, Conf(2400, 8, "N", 1, False))[0]
    r = Runner(hub)
    r.start("A", 2.0)
    r.wait()
    a = r.result()["A"]
    assert a["received"] > 0
    assert a["lost_bytes"] == 0, a


def test_no_lock_is_flagged(env):
    """Mất byte nhiều tới mức không gói nào nguyên vẹn: không được hiện như 0 lỗi."""
    hw, hub = env(speed=20, drop=0.2, seed=5)
    assert apply_config(hub, Conf(115200, 8, "N", 1, False))[0]
    r = Runner(hub)
    r.start("A", 1.0)
    r.wait()
    a = r.result()["A"]
    assert a["received"] > 1000 and a["bits"] == 0
    assert "KHÔNG KHÓA" in a["ber_text"]
    assert "KHÔNG KHÓA" in r.rows()[0]["ber"]
