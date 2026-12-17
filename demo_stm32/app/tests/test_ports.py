# Task A3: ports.py và bản giả lập.
import time
import pytest
import link
import regs
import ports
from runner import Hub, Runner, Conf, apply_config


@pytest.fixture
def sim():
    """Phần cứng giả + hai cổng giả + Hub, đã áp dụng 115200 8N1."""
    made = []

    def make(**kw):
        hw = ports.SimHw(**kw)
        uart, stm = ports.SimUart(hw), ports.SimStm(hw)
        uart.open("SIM")
        stm.open("SIM")
        hub = Hub(uart, stm)
        hub.start()
        ok, msg = apply_config(hub, Conf(115200, 8, "N", 1, False))
        assert ok, msg
        made.append((hw, hub))
        return hw, hub
    yield make
    for hw, hub in made:
        hub.close()
        hw.close()


def run_ab(hub, seconds):
    r = Runner(hub)
    r.start("AB", seconds)
    r.wait()
    return r.result()


def test_clean_both_directions(sim):
    hw, hub = sim(speed=20)
    res = run_ab(hub, 1.0)
    for d in "AB":
        assert res[d]["received"] > 10000
        assert res[d]["bit_err"] == 0 and res[d]["lost_bytes"] == 0


def test_flip_counted_exactly(sim):
    hw, hub = sim(speed=20, flip=1e-3, seed=3)
    res = run_ab(hub, 1.0)
    assert hw.flipped["A"] > 0 and hw.flipped["B"] > 0
    assert res["A"]["bit_err"] == hw.flipped["A"]
    assert res["B"]["bit_err"] == hw.flipped["B"]


def test_cfg_write_while_transmitting_is_e4(sim):
    hw, hub = sim()
    hw.sw0 = True                                   # IP chờ CTS: tx_done kẹt 0 sau start_tx
    hub.tx_data(b"x")
    time.sleep(0.1)
    result, miso = hub.xfer(regs.write(2, 0x03))
    assert result == 0 and miso[6] == 1


class BrokenSerial:
    """Cổng giả: đọc là ném SerialException (giống rút cáp USB)."""
    is_open = True
    in_waiting = 0
    cts = False

    def read(self, n=1):
        raise ports.SerialException("device removed")

    def write(self, data):
        return len(data)

    def close(self):
        self.is_open = False


def test_disconnect_event_and_reopen():
    p = ports.UartPort(factory=lambda **kw: BrokenSerial())
    p.open("COMX")
    t0 = time.monotonic()
    ev = p.events.get(timeout=1.0)
    assert ev[0] == "disconnected"
    p.join(timeout=1.0)
    assert not p.alive() and time.monotonic() - t0 < 1.0
    p.open("COMX")                                  # mở lại được
    assert p.events.get(timeout=1.0)[0] == "disconnected"
    p.close()
