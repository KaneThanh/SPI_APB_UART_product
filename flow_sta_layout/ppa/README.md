# APB UART PPA experiments

**Start with the SPI split for power. Try all three patches for area.** The split alone removed 16 mapped flip-flops and reduced estimated wrapper power by 8.6%. All three together saved 991 µm² of mapped cell area (9.3%) and 8.3% of estimated power while preserving wrapper setup slack. The 1×1 tile footprint stays fixed.

The working RTL includes all three changes. The script extracts the v1.0 baseline from Git commit `fc44791` (same RTL as `30bc7f2`). For shallow clones, fetch the baseline first with `git fetch origin v1.0`. With no arguments it compares the working RTL to that baseline. With module names it applies just those patches to a scratch copy of v1.0. The power step runs a functional gate-level simulation.

## Measurements

Both tops use Sky130 HD, the repository synthesis script and SDC, Yosys 0.62 (`7326bb7`), OpenSTA 2.7.0, and the [pinned PDK](../README.md). The clock period is 40 ns. Cell area and power use TT 25 °C 1.80 V. Setup slack uses SS 100 °C 1.60 V. All results are **pre-layout**, with an ideal clock and no wire RC.

| Patches | tt_um_hust_apb_uart area (µm²) | Wrapper power (µW) | apb_uart area (µm²) | APB setup slack (ns) |
|---|---:|---:|---:|---:|
| Baseline | 10,687.75 | 191.21 | 8,755.90 | +16.5485 |
| spi2apb | 10,054.64 | 174.74 | 8,755.90 | +16.5485 |
| uart_regs | 10,458.78 | 191.51 | 8,454.36 | +19.0042 |
| baud_gen | 10,740.30 | 192.29 | 8,426.83 | +19.0847 |
| spi2apb + uart_regs | 10,077.16 | 175.85 | 8,454.36 | +19.0042 |
| spi2apb + baud_gen | 9,889.48 | 175.13 | 8,426.83 | +19.0847 |
| uart_regs + baud_gen | 10,630.20 | 192.06 | 8,421.83 | +18.7315 |
| All three | 9,696.80 | 175.34 | 8,421.83 | +18.7315 |

The wrapper's worst setup path runs from CS to MISO and stays at +23.1299 ns throughout. On the direct top the baseline and combined worst paths both end at `pslverr`. Mapping is sensitive to logic changes across the flattened design. The baud change alone increased wrapper area, even though it saved area in the combined design. Recheck the ranking after LibreLane synthesis.

[The workload](workload.sv) drives SPI at 2.5 MHz, checks abort and error handling, then loops TX into RX for four 8N1 characters at reset BAUD. Icarus simulates each mapped netlist with functional Sky130 models. OpenSTA reads the resulting 855.2 µs VCD. The baseline and combined runs annotated 3,446 and 3,098 pins respectively. Sequential cell power fell from 184.73 to 169.03 µW. Clock tree, routed capacitance and SDF glitch effects remain unmeasured.

## How the changes preserve the [specification](../../docs/specs/APB_UART_Specification.md)

1. **[SPI shift register](spi2apb.patch)** — Share the low 16 bits and separate the upper read and write halves. The standalone bridge still captures and transfers all 32 bits. In this wrapper the UART ignores writes to bits 31–16 and returns zeros there. Flattening removes both upper halves, reducing the total from 181 to 165 flops. Reads send the high half on falling edges 16–31 and the low half on 32–47. Command checks, read at bit 8, write at bit 48, CS gating and synchronizers stay intact (REQ-SPI-01 through 11). A peripheral with wider registers could lose this benefit.
2. **[BAUD write and E5](uart_regs.patch)** — Select each lane's zero flag after reducing the old and incoming integer bits separately. Test bits 7–0 and 11–8 only. Keep the fractional nibble in the high-byte write. Separate byte enables preserve unwritten lanes, busy rejection and zero-strobe behavior (REQ-APB-06/07, E4/E5).
3. **[Tick comparison](baud_gen.patch)** — Compare the counter with the divisor and its predecessor in parallel, then select with the fractional carry. The zero guard preserves the original 13-bit underflow case. Keep separate TX and RX phases, clear priority, 16 ticks per bit and the full divisor range (REQ-BAUD-01 through 06). A threshold comparison using `>=` could change behavior when a smaller divisor is written during RX start qualification before `rx_busy` rises. This experiment preserves the original equality check, including that corner case.

## Reproduce

In the [flow environment](../README.md), run from the repository root with Icarus and GNU patch available. Each run prints the location of its temporary source trees, logs, netlists and VCDs.

```bash
bash flow_sta_layout/ppa/run.sh
bash flow_sta_layout/ppa/run.sh spi2apb
bash flow_sta_layout/ppa/run.sh spi2apb baud_gen
```

The script checks direct APB RTL equivalence, compares the SPI bridges, runs lint and three-corner STA on both tops, and measures wrapper power. [The APB proof](core.ys) proved all 217 comparison points for the combined change. [The SPI proof](spi_compare.v) covers one 585-cycle window from reset at the maximum specified SCLK rate, with arbitrary MOSI, 32-bit APB responses, error input and optional early CS release. It checks MISO, APB controls and valid write data with `pready=1`. It does not cover every sequence of consecutive frames.

Additional checks run separately on the combined candidate passed. Both tops passed RTL-to-synthesized-netlist EQY. The baseline and candidate each passed 20/20 direct APB cocotb tests and 1/1 wrapper smoke test at seed 1 with OSS CAD Suite Icarus and cocotb 2.1.0.dev0. To repeat, copy the repository's `test/` into each scratch tree and follow the normal test commands there. Run `make -C flow_sta_layout lec_syn TOP=...` in that tree for each top with `PDK_ROOT/sky130A` pointing to the pinned PDK.

## Remaining checks

Both tops still have −0.0207 ns worst hold slack at FF −40 °C 1.95 V before CTS. One such path connects the CTS input synchronizer flops. Keep the two stages and check hold repair after routing. On the wrapper, SS slew/capacitance/fanout violation counts changed from 173/1/25 to 108/1/18. Check these again after buffering, CTS and extraction with the original constraints.

Before adoption, compare routed builds on the same workload and corners, run post-route LEC and SDF simulation, and check all Priority 1 cases, zero SVA failures and at least 90% statement and branch coverage. These experiments do not establish physical or verification sign-off.
