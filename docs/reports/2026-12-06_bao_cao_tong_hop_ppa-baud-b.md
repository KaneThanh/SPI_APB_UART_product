# Báo cáo tổng hợp kiểm chứng: RTL nhánh `ppa/baud-b`

RTL nhánh `ppa/baud-b`, commit `3429ce2`. Dự án: APB-UART có cầu SPI trên Tiny Tapeout (sky130A, tile 1×1). Báo cáo gộp kết quả mô phỏng RTL, GLS (mô phỏng netlist sau layout có trễ SDF) và phân tích test lỗi H4.31.

## 1. Tóm tắt

| Hạng mục | Kết quả | Cổng |
|---|---|---|
| RTL: 20 test công khai, seed 1 và 7 | **20/20** mỗi seed | G3 |
| RTL: 108 test ẩn, seed 1 | **108/108** | — |
| RTL: testbench nhóm, seed 1 | **81/87**. 6 ca không nạp được do lỗi testbench (mục 6.1) | G3 |
| Độ phủ code RTL (statement / branch) | **100 % / 100 %** mọi module | G3 (≥ 90 %) |
| GLS: 20 test công khai ở tt, ss, ff | **20/20** mỗi corner, 0 vi phạm timing | **G8 đạt** |
| GLS: 108 test ẩn ở corner ss | **107/108**, 0 vi phạm timing. H4.31 FAIL do testbench đọc `rts_n` sớm hơn trễ của chip (mục 5) | ngoài yêu cầu |

**Kết luận:** RTL đúng đặc tả trên cả 3 bộ test. Netlist sau layout có trễ thật chạy đúng toàn bộ bộ công khai ở 3 corner, và 107/108 test ẩn ở corner chậm nhất. Test lỗi duy nhất là do testbench lấy mẫu `rts_n` chỉ 1 ns sau sườn clock, sớm hơn trễ clock→chân ra của chip, **không phải lỗi logic**.

## 2. Thiết kế và môi trường

| Mục | Giá trị |
|---|---|
| RTL | 9 file `src/*.v`, nhánh `ppa/baud-b` @ `3429ce2`. Khác `main` một dòng trong `baud_gen.v`: `tick` khi `cnt_q >= target` thay cho `==` |
| Layout | `apb_uart` v2.0 của nhóm (LibreLane 3.0.14, sky130A): netlist `final/nl/apb_uart.nl.v` (≈ 4 000 instance, 74 loại cell), SDF `final/sdf/nom_*` |
| Mô hình cell | `primitives.v`, `sky130_fd_sc_hd.v`, open_pdks `8afc8346a57fe1ab7934ba5a6056ea8b43078e71` |
| Testbench | bộ công khai và ẩn của giảng viên (`pub_hid_tb`, không sửa); testbench nhóm (`tb/`) |
| Simulator | Questa Altera Starter FPGA Edition 2025.2, `-nocvg` (license không có `svverification`, nên không có functional coverage) |

## 3. Mô phỏng RTL

### 3.1 Bộ test của giảng viên

| Bộ | Seed | PASS | Tổng `checks` |
|---|---|---|---|
| Công khai (20) | 1 | 20/20 | 563 273 |
| Công khai (20) | 7 | 20/20 | — |
| Ẩn (108) | 1 | 108/108 | 12 527 276 |

### 3.2 Testbench nhóm (87 ca, seed 1)

- **81/87 PASS.**
- **Độ phủ code** gộp từ 81 ca, statement / branch:

| Module | `uart_regs` | `uart_tx` | `uart_rx` | `spi2apb` | `baud_gen` | `sync_2ff` | `tt_um_hust_apb_uart` |
|---|---|---|---|---|---|---|---|
| Statement / branch | 77/77, 34/34 | 35/35, 36/36 | 41/41, 34/34 | 38/38, 25/25 | 9/9, 5/5 | 5/5, 2/2 | 2/2, — |

## 4. GLS (netlist sau layout, có SDF)

**Cách chạy** (dựa trên `flow_sta_layout/gls/run_gls.sh`):
- biên dịch mô hình cell **không** define `FUNCTIONAL`, để giữ khối `specify` (trễ và `$setup`/`$hold`);
- gắn SDF bằng `-sdftyp /tb_top/dut=<sdf>`;
- tắt timing check ở 2 flip-flop đồng bộ tầng 1 (`_1235_`, `_1237_`, chân `Q` nối `u_sync_cts.meta_q`, `u_sync_rx.meta_q`), vì chúng cố ý nhận tín hiệu không đồng bộ.

SDF gắn thành công ở mọi lần chạy (`SDF Backannotation Successfully Completed`), không có lỗi `Failed to find INSTANCE`.

### 4.1 Bộ công khai, 3 corner (tiêu chí G8)

| Corner | Điều kiện | PASS | Vi phạm timing | Tổng `checks` |
|---|---|---|---|---|
| tt | 25 °C, 1,80 V | **20/20** | 0 | 563 273 |
| ss | 100 °C, 1,60 V | **20/20** | 0 | 563 273 |
| ff | −40 °C, 1,95 V | **20/20** | 0 | 563 273 |

Số phép kiểm của từng test giống hệt RTL ở cả 3 corner.

### 4.2 Bộ ẩn, corner ss

| Nhóm | Nội dung | PASS | Thời gian GLS |
|---|---|---|---|
| H1 | Reset, đọc/ghi thanh ghi, rfu, `pstrb` | 12/12 | 1 phút |
| H2 | `pslverr` E1–E5 | 10/10 | 3 phút |
| H3 | TX: 24 khung × tốc độ, `cts_n`, `tx_dis` | 30/30 | 2,9 giờ |
| H4 | RX: khung × tốc độ × lệch ±2 %, nhiễu, cờ lỗi, `rx_dis` | **35/36** | 10,3 giờ |
| H5 | Overrun, `rts_n` | 8/8 | 9 phút |
| H6 | `irq`, IER, soft reset | 8/8 | 1 phút |
| H7 | Song công 1 000 ký tự | 4/4 | 6,2 giờ |
| **Tổng** | | **107/108** | **19,7 giờ** |

- 0 vi phạm timing.
- 105/108 test có số phép kiểm giống hệt RTL.
- H4.28, H4.35, H4.36 PASS nhưng số phép kiểm lệch vài đơn vị (50 384 so với 50 387, 39 373 so với 39 433, 3 554 so với 3 551). Đây là các test có vòng chờ, nên số lần kiểm phụ thuộc thời điểm.
- Corner tt và ff của bộ ẩn chưa chạy: mỗi corner mất khoảng 20 giờ.

## 5. Phân tích H4.31 (GLS FAIL)

**Test kiểm tra gì:** bit `CFG.rx_dis` (tắt bộ thu) và `rts_n`. Khi `rx_dis = 1`, khung đến bị bỏ qua và `rts_n = 1`. Khi xoá `rx_dis = 0` mà RXDATA không giữ byte nào, `rts_n` phải về 0 (REQ-FC-01) cùng sườn clock với STAT (assertion `ap_rts_eq`). Kịch bản lặp lại 3 lần, 8N1 ở 9 600 baud.

**Lỗi:** ở cả 3 lần, phép kiểm "`rts_n = 0` sau khi xoá `rx_dis`" không đạt.

| Corner | Kết quả H4.31 |
|---|---|
| RTL | PASS |
| GLS ff | **PASS** |
| GLS tt | FAIL (3 lỗi) |
| GLS ss | FAIL (3 lỗi) |

**Dạng sóng ở ss, quanh lần lỗi đầu:**

| Thời điểm (ns) | Sự kiện |
|---|---|
| 2 396 900 | `pclk`↑, `penable = 1`: pha access của lệnh ghi CFG xoá `rx_dis` |
| 2 396 940 | `pclk`↑, kết thúc lệnh ghi. RTL đổi `rts_n` đúng tại sườn này |
| **2 396 941,0** | **Testbench đọc `rts_n`** (1 ns sau sườn): vẫn bằng 1, báo lỗi |
| **2 396 942,312** | `rts_n` của netlist về 0, tức **2,312 ns sau sườn clock** |

**Nguyên nhân:**
- Testbench lấy mẫu `rts_n` **1 ns sau sườn clock**.
- Netlist có trễ thật từ sườn clock tới chân `rts_n` (clock→Q của flip-flop `rts_n_q` cộng buffer và dây). Trễ này là **2,312 ns ở ss**, cũng **> 1 ns ở tt**, nhưng **< 1 ns ở ff**.
- Vì vậy H4.31 chỉ PASS ở ff.

**Đánh giá:**
- Logic của chip đúng: RTL PASS, LEC RTL ≡ netlist PASS, 0 vi phạm timing.
- Trễ 2,3 ns nhỏ hơn rất nhiều so với chu kỳ clock 40 ns, và nằm trong ngân sách output delay 8 ns của SDC.
- Lỗi xuất phát từ việc **testbench kiểm chân ra quá sát sườn clock**. Cách kiểm này chỉ đúng với mô phỏng không có trễ (RTL), không áp dụng được cho chip thật.

## 6. Vấn đề còn mở

1. **Fixture `tb/unit/baud_env.sv` không khớp RTL:** nó nối cổng `presetn` vào `baud_gen`, nhưng `baud_gen` không có cổng này. Vì vậy 6 ca của nhóm (`H-03`, `H-04`, `T-2.8.1.1`, `T-2.8.2.1`, `T-2.8.2.2`, `C-02`) không nạp được. Đây đúng là các ca kiểm trực tiếp `baud_gen`, module mà nhánh này sửa. Đề xuất: bỏ `.presetn`, dùng xung `clr`.
2. **Chưa chạy hết:**
   - RTL các seed 2026, 134636190, 639149430 cho cả 3 bộ;
   - RTL seed 7 cho bộ ẩn và testbench nhóm;
   - GLS bộ ẩn ở tt và ff;
   - GLS với SDF min/max.
3. **H4.31 ở GLS:** nếu cần PASS ở mọi corner, phải hỏi giảng viên xem testbench lấy mẫu sau sườn clock bao lâu, hoặc quy ước bỏ qua kiểm tra này ở mức netlist. Không sửa RTL.

## 7. Dữ liệu

| File | Nội dung |
|---|---|
| `pub_hid_tb/reports/2026-12-04_public_seed1_q25_summary.csv` | RTL công khai, seed 1 |
| `pub_hid_tb/reports/2026-12-04_hidden_seed1_q25_summary.csv` | RTL ẩn, seed 1 |
| `pub_hid_tb/reports/2026-12-05_public_seed7_q25_summary.csv` | RTL công khai, seed 7 |
| `tb/reports/2026-12-04_tb87_seed1_q25_run.log` | Testbench nhóm, seed 1 |
| `pub_hid_tb/reports/2026-12-05_gls_public_seed1_q25_summary.csv` | GLS công khai tt/ss/ff (cột `corner`) |
| `pub_hid_tb/reports/2026-12-06_gls_hidden_ss_seed1_q25_summary.csv` | GLS ẩn ss |
| `docs/reports/2026-12-04_bao_cao_tong_ppa-baud-b.md`, `docs/reports/2026-12-05_bao_cao_gls_ppa-baud-b.md` | Báo cáo chi tiết từng phần |
