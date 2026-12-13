# GLS cho `apb_uart` sau layout (Questa)

Top `apb_uart` không được tape-out; netlist này chạy được testbench `pub_hid_tb/` (20 public, 108 hidden).
Bản tape-out `tt_um_hust_apb_uart` kiểm bằng `test/` (cocotb, `GATES=yes`).

## Tệp

| Tệp | Việc làm |
|---|---|
| `run_gls.sh` | Một test, một corner (server lab) |
| `run_q25.sh` | Một suite ở một corner, Questa FSE 25.1 trên Windows (Git Bash) |
| `run_all_q25.sh` | 3 corner × (public + hidden), tuần tự, public trước |
| `reports/` | Kết quả đã chạy |

## Chạy

Gói netlist gồm `apb_uart.nl.v`, `sdf/nom_{tt,ss,ff}_*/` và `pdk/`. Đặt ở `./pkg` hoặc truyền `PKG=`. Không commit gói này.

```bash
PKG=<thư mục gói> bash run_q25.sh tt public 1        # một suite
PKG=<thư mục gói> bash run_all_q25.sh                # tất cả
```

Chạy lại cùng lệnh sẽ bỏ qua test đã PASS; `FRESH=1` để làm lại từ đầu. License Questa Starter chỉ cho một `vsim` một lúc.

## Netlist Yosys (G4), ngày 2026-12-13

20/20 test public PASS, seed 1, không SDF (`bash run_q25.sh none public 1`).
Netlist do `make synth TOP=apb_uart` sinh trên server (Yosys 0.62), không commit.
Kết quả: `reports/2026-12-13_netlist_yosys_public_seed1_summary.csv`.

## Kết quả ngày 2026-12-04

Netlist và SDF từ `RUN_2026-12-04_10-05-28` (commit `3ac9584`), seed 1.

| Corner | Public | Hidden |
|---|---|---|
| tt | 20/20 PASS | 22/108 PASS, đã dừng (chưa chạy hết) |
| ss | 20/20 PASS | chưa chạy |
| ff | 20/20 PASS | chưa chạy |

- Không lỗi testbench, không thông báo vi phạm timing, không lỗi annotate SDF.
- Tắt kiểm tra timing ở 2 flip-flop đồng bộ tầng 1 (`_1240_`, `_1242_`).
- SDF còn cảnh báo `vsim-SDF-16107` và `vsim-SDF-3438`.
- Chạy với `-nocvg`, không thu functional coverage.
- Layout còn 88 vi phạm max-slew và 1 max-fanout.
- Bộ lọc vi phạm timing chưa được thử bằng một vi phạm cố ý.
- Hidden chạy đủ mất khoảng 21–47 giờ mỗi corner trên máy này (ước tính).
