# Implementation flow: synthesis to sign-off

This folder takes `src/` to a signed-off Tiny Tapeout layout. The flow follows the rules in
[docs/sta/STA_toi_uu_DC_ICC.md](../docs/sta/STA_toi_uu_DC_ICC.md); section 6 lists where each rule is applied.

`synth/synth.tcl`, `sta/sta.tcl` and `constraints/tt_wrapper.sdc` are copies of the student kit
(`apb-uart-sta-layout-sinh-vien_2026-11-20/public-tests/sta/`). Keep them identical to the kit; change the Makefile, not them.

## 1. Setup (once)

You need the LibreLane 3.0.14 nix-shell. It provides `yosys`, `sta` (OpenSTA), `eqy`, `verilator` and `librelane`. You also need the sky130A PDK.

```bash
nix-shell ~/librelane/shell.nix
```

```bash
export PDK_ROOT=$HOME/.ciel
ciel enable --pdk-family sky130 8afc8346a57fe1ab7934ba5a6056ea8b43078e71   # downloads it if missing
```

Use this exact open_pdks version: it is the one LibreLane 3.0.14 pins (`librelane/pdk_hashes.yaml`) and the one the layout was signed off with. The Makefile reads `$PDK_ROOT/ciel/sky130/versions/<PDK_HASH>/sky130A` directly, so a different `ciel enable` (for example by tt_tool) does not change synthesis. Newer versions rename `libs.tech/openlane/` to `libs.tech/librelane/` and use a different dont_use list, so area and timing would not match the reports. Override with `PDK_HASH=...` or `SKY130A=...` only on purpose.

`SKY130A` must contain `libs.ref/sky130_fd_sc_hd/lib/*.lib` and `libs.tech/openlane/sky130_fd_sc_hd/{no_synth,drc_exclude}.cells`. If your PDK has another layout (for example OpenROAD-flow-scripts), give the files directly:

```bash
make synth LIB_tt=<dir>/sky130_fd_sc_hd__tt_025C_1v80.lib DU_FILES="<dir>/no_synth.cells <dir>/drc_exclude.cells"
```

`LIB_ss` and `LIB_ff` work the same way for `make sta`. To find the files:

```bash
find / -name 'sky130_fd_sc_hd__tt_025C_1v80.lib' -o -name 'drc_exclude.cells' 2>/dev/null
```

The repository root is the Tiny Tapeout project (layout of `ttsky-verilog-template`: `info.yaml`, `src/`, `test/`, `docs/info.md`, `.github/workflows/`). A local harden also needs tt-support-tools in `tt/` (ignored by git):

```bash
git clone https://github.com/TinyTapeout/tt-support-tools ../tt   # branch main, as the gds action uses
```

`tt_tool.py` runs `python -m librelane`, so its Python packages must sit next to the LibreLane of the nix-shell. Create `.venv-tt/` (ignored by git) once, inside the nix-shell, from the repository root:

```bash
python -m venv --system-site-packages .venv-tt     # keeps librelane, klayout, numpy of the nix-shell
. .venv-tt/bin/activate
pip install gitpython chevron python-frontmatter mistune gdstk cairosvg matplotlib configupdater yowasp-yosys
```

Do not install all of `tt/requirements.txt`: it pins `numpy` and `klayout` over the nix-shell versions. `cairosvg` needs a `libcairo.so.2` built against the glibc of the nix-shell (2.40). The system library and the one from the current `nixpkgs` (glibc 2.43 and later) fail to load. Find a matching build and add it to the venv:

```bash
for d in /nix/store/*-cairo-*/lib; do [ -e $d/libcairo.so.2 ] && echo "$d $(strings $d/libcairo.so.2 | grep -o 'glibc-[0-9.-]*' | head -1)"; done
echo 'export LD_LIBRARY_PATH=<dir with glibc-2.40>:$LD_LIBRARY_PATH' >> .venv-tt/bin/activate
```

`make harden` activates `.venv-tt` itself (`TT_VENV` overrides the path).

The [PPA and layout handoff](../docs/layout/BAN_GIAO_PPA_LAYOUT.md) records the current run, configuration, and sign-off status. Local `make harden` and `make harden_apb` split the clock root after CTS and selectively upsize six drivers across the two designs after post-GRT timing repair. Use `SELECTIVE_UPSIZING=0` to omit the netlist-specific upsizing step or `CLOCK_ROOT_SPLIT=0` to disable both custom steps.

All commands below run in `flow_sta_layout/`. `TOP` defaults to `tt_um_hust_apb_uart`. Add `TOP=apb_uart` for the plain APB top: it is checked with STA, LEC and GLS but is not taped out.

## 2. Run order

Run the steps in this order. Each step must be clean before the next (rule: never carry violations forward).

| # | Command | Pass when | Read first |
|---|---|---|---|
| 1 | `make lint` and `bash ../scripts/lint.sh` | `LINT PASS: 0 %Warning`; 0 latches | `out/lint/*.log` |
| 2 | `make synth` | no error | `out/<TOP>/synth/<TOP>.stat.txt` |
| 3 | `make sta_all` | `setup_ws ≥ 0` at ss | `out/<TOP>/sta/pre_ss/summary.txt` |
| 4 | `make lec_syn` | `LEC PASS` | `out/<TOP>/lec/syn/eqy.log` |
| 5 | `make harden` | LibreLane finishes, no timing checker error | `../runs/wokwi/final/metrics.json` |
| 6 | `make sta_post` | setup WS ≥ 0 at ss/max, hold WS ≥ 0 at ff/min, `drv.rpt` empty | `out/<TOP>/sta/post_*/summary.rpt` |
| 7 | `make lec_pnr` | `LEC PASS` | `out/<TOP>/lec/pnr/eqy.log` |
| 8 | `make gls ...` | all tests `PASS`, SDF annotated | `build/gls/<corner>/sim.log` |
| 9 | `make metrics` | `Mọi tiêu chí bắt buộc: PASS` | `out/<TOP>/metrics.md` |

`make all` runs `make lint`, synth, sta_all and lec_syn. `make signoff` runs steps 6, 7 and 9.

### Step notes

- **Step 1.** `scripts/lint.sh` (repository root) also runs the Yosys `proc` latch check (REQ-RTL-03).
- **Step 2.** The netlist is for STA, LEC and early GLS only, because LibreLane synthesises again.
- **Step 3.** Before layout the clock is ideal and wires have no RC. If setup fails here, the RTL or the SDC is wrong: do not go to layout (zero-interconnect sanity check). Design-rule violations in `checks.rpt` are expected here, because reset and clock nets are not buffered yet. The resizer fixes them in layout.
- **Step 5.** `harden` runs `tt_tool.py` in the repository root with `src/config.json` and the `source_files` in `info.yaml`. The GitHub `gds` workflow invokes the Tiny Tapeout action directly. Its artifact reflects that CI flow. Pass its run directory to `make signoff RUN=<directory>` to check it separately.
- **Step 6.** This cross-checks LibreLane's own 9-corner STA, with full path reports. With SPEF, `sta_post.tcl` switches the clock to propagated. Read `recrem.rpt` for the reset and `cs_to_miso.rpt` for the combinational SPI path.
- **Step 8.** The testbench comes from verification:

```bash
make gls GLS_CORNER=ss TB_TOP=tb_top TB_DUT=/tb_top/dut TB_FILES="..."
```

- **apb_uart layout** (for GLS only): run `make harden_apb`, then add `TOP=apb_uart` to steps 6–9. `RUN` defaults to the newest `librelane_apb_uart/runs/*`.

## 3. Reading the STA summary

Before layout, `summary.txt` holds one line per corner:

```
CORNER=ss setup_ws=21.8400 setup_tns=0.0000 hold_ws=0.1120 hold_tns=0.0000 max_slew=0 max_cap=0 max_fanout=0
```

| Field | Meaning | Must be |
|---|---|---|
| `setup_ws`, `hold_ws` | worst slack (ns) | ≥ 0 (hold: after layout) |
| `*_tns` | total negative slack | 0 |
| `max_slew/cap/fanout` | design-rule violators | 0 after layout |

Then open `check_setup.rpt` (it must list no unconstrained endpoint), then `setup.rpt` / `hold.rpt` for the worst paths.

After layout, `summary.rpt` gives worst slack and TNS for setup and hold. `drv.rpt` and `recrem.rpt` list the violators.

I/O paths use a budget of 8 ns (20 % of the period) on each side. That is an assumption (LibreLane's default), not a measured value. A violation on an I/O path is less urgent than one on a reg→reg path. First check whether the budget is realistic.

## 4. Files

| File | Role |
|---|---|
| `Makefile` | all targets; `make help` |
| `synth/synth.tcl` | Yosys synthesis (student kit copy) |
| `constraints/tt_wrapper.sdc` | SDC for `tt_um_hust_apb_uart` (student kit copy = LibreLane default values) |
| `constraints/apb_uart.sdc` | same values for `apb_uart`, plus a 0.25 ns minimum input delay on the APB pins |
| `sta/sta.tcl` | pre-layout OpenSTA, one corner (student kit copy) |
| `sta/sta_post.tcl` | post-layout OpenSTA with SPEF, propagated clock |
| `librelane_tt/config.json` | Tiny Tapeout `src/config.json` |
| `librelane_apb_uart/config.json` | LibreLane config for `apb_uart` alone |
| `librelane_apb_uart/apb_uart.sdc` | `base.sdc` plus the same minimum input delay, used by `make harden_apb` |
| `lec/run_eqy.sh` | eqy equivalence check |
| `gls/run_gls.sh` | Questa/ModelSim GLS with SDF |
| `signoff/collect_metrics.py` | sign-off table from `metrics.json` |
| `signoff/signoff_checklist.md` | G2–G9 checklist with evidence paths |

Outputs go to `out/<TOP>/` (`make clean` removes `out/`).

## 5. Constraint model

Both SDC files hold LibreLane's default sky130 values. The wrapper config sets no SDC of its own, so the flow uses LibreLane's `base.sdc`. `apb_uart` adds a 0.25 ns minimum input delay on the APB pins, so hold is checked for inputs that change at the `pclk` edge, as in GLS. That file has the same values and switches the clock to propagated after CTS. This is the same setup the committee's common configuration uses.

| Item | Value |
|---|---|
| Clock | 40 ns (25 MHz), transition 0.15 ns, uncertainty 0.25 ns (setup and hold), ideal before layout |
| I/O delay | 8 ns = 20 % of the period, every port except the clock; `apb_uart` APB inputs: 0.25 ns minimum |
| Environment | driver `inv_2`, load 0.0334 pF, derate ±5 % |
| Design rules | max transition 0.75 ns, max cap 0.2 pF, max fanout 10 |
| Exceptions | none |

## 6. Rules from the STA guide and where they are applied

| Rule (guide section) | Applied in |
|---|---|
| Link explicitly; stop on errors (6.1) | `synth.tcl`: `hierarchy -check`, `check -assert` |
| Constraint checks before reading timing (6.1) | `check_setup.rpt` in both STA scripts |
| Zero-interconnect sanity check before layout (6.5) | step 3: pre-layout STA has no wire RC |
| Post-CTS: propagated clock (3.1) | `sta_post.tcl` with SPEF; LibreLane `base.sdc` |
| Library design rules not tightened (7.1) | SDC uses library-level values |
| Timing-driven options only for timing-critical designs (7.4 d) | `SYNTH_STRATEGY "AREA 0"`: setup slack is about 50 % of the period |
| No high-fanout buffering in synthesis; buffer in layout (7.4 i) | Yosys does not buffer; LibreLane resizer does |
| Equivalence check after synthesis and after layout (10) | `lec_syn`, `lec_pnr` |
| Setup at slow corner, hold at fast corner (12.1) | `sta_post`: ss + max RC, ff + min RC |
| Hold fixed after CTS with a margin (10.4) | `PL_RESIZER_HOLD_SLACK_MARGIN`, `GRT_RESIZER_HOLD_SLACK_MARGIN` |
| Each stage clean before the next | `SETUP_VIOLATION_CORNERS`, `HOLD_VIOLATION_CORNERS` = `["*"]`; design-rule violators are required items in `collect_metrics.py` |

## 7. Known risks

- **Not run yet.** The Makefile and configs were changed on 28/11/2026 on a machine without Yosys, OpenSTA or LibreLane. The LibreLane keys `SETUP_VIOLATION_CORNERS` / `HOLD_VIOLATION_CORNERS` and `SYNTH_STRATEGY` are the first to check.
- **Design-rule violations at ss.** The 16/11 layout had 283 max-slew violations at ss. `make metrics` now fails on them. If they remain, look at which nets violate in `drv.rpt` of `sta_post`. Then try a lower `PL_TARGET_DENSITY_PCT`, or a non-zero `DESIGN_REPAIR_MAX_WIRE_LENGTH`.
- **Reset is not synchronised.** `rst_n` goes straight to every flip-flop's asynchronous reset. Recovery and removal are checked only against the assumed 8 ns budget. A real release close to a clock edge is not covered by STA.
