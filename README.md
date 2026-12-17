![](../../workflows/gds/badge.svg) ![](../../workflows/docs/badge.svg) ![](../../workflows/test/badge.svg) ![](../../workflows/fpga/badge.svg)

# HUST APB UART (Tiny Tapeout)

APB-UART with a `spi2apb` bridge in the Tiny Tapeout wrapper `tt_um_hust_apb_uart`, for the Digital IC Design course.

- Specification: [docs/specs/APB_UART_Specification.md](docs/specs/APB_UART_Specification.md)
- Datasheet text for Tiny Tapeout: [docs/info.md](docs/info.md)
- Implementation flow (lint, synthesis, STA, LEC, harden, GLS, sign-off): [flow_sta_layout/README.md](flow_sta_layout/README.md)
- Final layout report, compared with v1.0 and v2.0: [docs/layout/BAO_CAO_LAYOUT_CUOI_CUNG.md](docs/layout/BAO_CAO_LAYOUT_CUOI_CUNG.md)
- Detailed v4 layout report (wrapper v4.0, `apb_uart` v4.1): [docs/layout/BAO_CAO_LAYOUT_v4.0.md](docs/layout/BAO_CAO_LAYOUT_v4.0.md)
- PPA and layout handoff up to v2.3: [docs/layout/BAN_GIAO_PPA_LAYOUT.md](docs/layout/BAN_GIAO_PPA_LAYOUT.md)

This repository follows the layout of [ttsky-verilog-template](https://github.com/TinyTapeout/ttsky-verilog-template).

| Path | Content |
|---|---|
| `info.yaml` | Tiny Tapeout project: top module, `source_files`, pinout |
| `src/` | Verilog-2001 design and `config.json` (LibreLane) |
| `test/` | cocotb test of the wrapper, used on RTL and on the gate-level netlist |
| `.github/workflows/` | `gds`, `docs`, `test`, `fpga` workflows from the template |
| `tb/` | SystemVerilog testbenches of the team (Questa) |
| `pub_hid_tb/` | Public and hidden test kit from the course (do not edit) |
| `flow_sta_layout/` | Synthesis-to-sign-off flow |

## Clone

`rtl` is a symlink to `src` and holds no copy of the design. Edit the files in `src/`.

- Linux and macOS: `git clone https://github.com/KaneThanh/SPI_APB_UART_product` recreates the symlink.
- Windows: turn on Developer Mode, then clone with `git clone -c core.symlinks=true https://github.com/KaneThanh/SPI_APB_UART_product`. Without these, `rtl` is checked out as a text file that contains `src`.

## GitHub Actions

All workflows run on every push, except `fpga`, which runs only when started by hand.

| Workflow | What it does |
|---|---|
| `gds` | Hardens with LibreLane, runs the TT precheck, runs `test/` on the gate-level netlist (`gl_test`), and publishes the viewer |
| `docs` | Builds the datasheet from `info.yaml` and `docs/info.md` |
| `test` | Runs `test/` on the RTL with Icarus Verilog and cocotb |

Before the first push, open **Settings → Pages** and set **Source** to **GitHub Actions**. Otherwise the `viewer` job fails and `gds` turns red ([FAQ](https://tinytapeout.com/faq/#my-github-action-is-failing-on-the-pages-part)).

When you add or rename a source file, update both `source_files` in `info.yaml` and `PROJECT_SOURCES` in `test/Makefile`.

## Run the cocotb test locally

Use cocotb 2.1.0, the version that CI uses (`test/requirements.txt`):

```bash
pip install -r test/requirements.txt
cd test && make -B
python -m cocotb_tools.check_results results.xml
```

If you use oss-cad-suite, its `vvp` wrapper sets `PYTHONHOME`, and cocotb 2.1.0 from another Python then fails with `Failed to initialize Python`. Use the system `iverilog`/`vvp` instead, or install cocotb into the Python of oss-cad-suite.

Gate-level: after `make harden` in `flow_sta_layout/`, copy the netlist to `test/gate_level_netlist.v` and run `make -B GATES=yes` (see [test/README.md](test/README.md)).

## Run the course test kit

`rtl` is a symlink to `src`, so `pub_hid_tb/` runs unchanged with its default `../rtl/*.v`:

```bash
cd pub_hid_tb
make regress SUITE=hidden FILES_F=files_hidden.f SEEDS="1 7 2026"
```

On Windows, Git checks the symlink out as a small text file unless symlinks are enabled (`git config core.symlinks true` and Developer Mode). In that case pass the files: `bash regress_win.sh hidden 1 run_win ../src/*.v`.

## Local harden

```bash
git clone https://github.com/TinyTapeout/tt-support-tools tt   # branch main, as the gds action uses; tt/ is not committed
cd flow_sta_layout && make harden
```

## Authors

Lương Xuân Thanh, Lương Sơn Tùng, Nguyễn Minh Nhật
