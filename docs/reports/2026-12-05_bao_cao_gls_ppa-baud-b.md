# Báo cáo GLS: `apb_uart` sau layout, RTL nhánh `ppa/baud-b`

GLS (gate-level simulation) chạy 20 test công khai của giảng viên trên **netlist sau layout** của `apb_uart`, có **trễ thật từ SDF**, ở 3 corner tt, ss, ff. Đây là tiêu chí cổng G8: *"GLS có SDF ở tt, ss, ff đạt 20 test công khai"*.

## 1. Kết quả

| Corner | SDF | PASS | FAIL | Vi phạm timing | Tổng `checks` | Lỗi |
|---|---|---|---|---|---|---|
| **tt** | `nom_tt_025C_1v80` (25 °C, 1,80 V) | **20/20** | 0 | **0** | 563 273 | 0 |
| **ss** | `nom_ss_100C_1v60` (100 °C, 1,60 V) | **20/20** | 0 | **0** | 563 273 | 0 |
| **ff** | `nom_ff_n40C_1v95` (−40 °C, 1,95 V) | **20/20** | 0 | **0** | 563 273 | 0 |

**Đạt G8.** SDF gắn thành công ở cả 60 lần chạy (Questa báo `SDF Backannotation Successfully Completed`). Không có lỗi `Failed to find INSTANCE`.

### Chi tiết từng test

| Test | Số phép kiểm | tt | ss | ff |
|---|---|---|---|---|
| P1.1 | 49 | PASS | PASS | PASS |
| P1.2 | 28 | PASS | PASS | PASS |
| P1.3 | 164 | PASS | PASS | PASS |
| P2.1 | 66 | PASS | PASS | PASS |
| P2.2 | 156 276 | PASS | PASS | PASS |
| P2.3 | 56 | PASS | PASS | PASS |
| P3.1 | 20 598 | PASS | PASS | PASS |
| P3.2 | 6 875 | PASS | PASS | PASS |
| P3.3 | 5 410 | PASS | PASS | PASS |
| P3.4 | 3 295 | PASS | PASS | PASS |
| P4.1 | 160 | PASS | PASS | PASS |
| P4.2 | 36 | PASS | PASS | PASS |
| P4.3 | 72 | PASS | PASS | PASS |
| P4.4 | 104 | PASS | PASS | PASS |
| P4.5 | 46 | PASS | PASS | PASS |
| P5.1 | 34 | PASS | PASS | PASS |
| P5.2 | 15 | PASS | PASS | PASS |
| P6.1 | 39 082 | PASS | PASS | PASS |
| P6.2 | 3 312 | PASS | PASS | PASS |
| P7.1 | 327 595 | PASS | PASS | PASS |

Số phép kiểm của từng test giống nhau ở cả 3 corner. Số này cũng bằng đúng số phép kiểm khi mô phỏng RTL với seed 1, tức netlist sau layout có trễ thật hành xử giống RTL trên toàn bộ bộ test công khai.

## 2. Thiết kế và môi trường

| Mục | Giá trị |
|---|---|
| RTL | nhánh `ppa/baud-b`, commit `3429ce2` |
| Layout | `apb_uart` v2.0 của nhóm (LibreLane, sky130A): `final/nl/apb_uart.nl.v` (≈ 4 000 instance, 74 loại cell), `final/sdf/nom_*` |
| Mô hình cell | `primitives.v`, `sky130_fd_sc_hd.v` của PDK sky130A, open_pdks `8afc8346a57fe1ab7934ba5a6056ea8b43078e71` (bản LibreLane 3.0.14 khoá) |
| Testbench | bộ công khai của giảng viên (`pub_hid_tb`, `files.f`, 20 test P), không sửa |
| Simulator | Questa Altera Starter FPGA Edition 2025.2, seed 1, `-nocvg` |

## 3. Cách chạy

Dựa trên `flow_sta_layout/gls/run_gls.sh`, chạy trên Windows:

1. **Biên dịch** vào một thư viện:
   - mô hình cell **không** define `FUNCTIONAL`, để giữ khối `specify` (trễ và `$setup`/`$hold`), thêm `-suppress 2892,13522` cho các cảnh báo của file mô hình;
   - netlist (`-timescale 1ns/1ps`);
   - testbench theo `files.f`.
2. **Tắt timing check ở 2 flip-flop đồng bộ tầng 1** (`_1235_`, `_1237_`, chân `Q` nối `u_sync_cts.meta_q` và `u_sync_rx.meta_q`). Hai FF này cố ý nhận `cts_n` và `rx` không đồng bộ, nên vi phạm setup/hold ở đó là bản chất của bộ đồng bộ. Mọi FF khác vẫn được kiểm.
3. **Chạy** từng test, gắn SDF vào DUT:
   ```
   vsim -c -nocvg -voptargs=+acc -sdftyp /tb_top/dut=<file .sdf> tb_top +TEST=<mã> +SEED=1 \
        -do "tcheck_set {/tb_top/dut/_1235_} ALL OFF; tcheck_set {/tb_top/dut/_1237_} ALL OFF; run -all"
   ```

## 4. Cảnh báo SDF (không ảnh hưởng kết quả)

| Mã | Số lần | Ý nghĩa |
|---|---|---|
| `vsim-SDF-16107` | 17 mỗi lần chạy | Các bit `prdata` luôn bằng 0 được nối tới cell tạo hằng (tie cell, chân `LO`). SDF có mục interconnect cho các bit này, nhưng trong netlist chúng được gán trực tiếp nên không có dây để gắn trễ. Bit hằng nên không có trễ cần mô phỏng. |
| `vsim-SDF-3438` | 20 mỗi lần chạy | Interconnect bắt nguồn từ cổng vào của DUT (`pclk`, `presetn`, …). Questa gắn trễ vào phía cell nhận thay cho nguồn là cổng. Trễ vẫn được tính. |

## 5. Giới hạn

- Chỉ chạy **seed 1** và chỉ **20 test công khai**, đúng yêu cầu G8. Chưa chạy GLS với 108 test ẩn.
- Dùng SDF **nom** của mỗi corner. LibreLane còn xuất SDF **min/max** (theo RC của dây), chưa chạy.
- Không có functional coverage (`-nocvg`), vì license Questa Starter không có `svverification`.
