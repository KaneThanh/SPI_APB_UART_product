# Báo cáo tổng hợp kiểm chứng: RTL và GLS nhánh `ppa/baud-b`

Nhánh RTL `ppa/baud-b`, commit `3429ce2`. Layout `apb_uart` v2.0 của nhóm (LibreLane, sky130A). Simulator: Questa Altera Starter FPGA Edition 2025.2, tuỳ chọn `-nocvg`.

## 1. Tóm tắt

| Hạng mục | Kết quả |
|---|---|
| RTL: test công khai (20) | **20/20 PASS** ở seed 1 và seed 7 |
| RTL: test ẩn (108) | **108/108 PASS** ở seed 1 |
| RTL: testbench của nhóm (87 ca) | **81/87 PASS** ở seed 1. 6 ca lỗi do testbench (mục 5.2) |
| RTL: độ phủ code | **100 % statement, 100 % branch** ở mọi module |
| **GLS: test công khai (20), tt / ss / ff** | **20/20 PASS ở cả 3 corner**, 0 vi phạm timing (đạt G8) |
| **GLS: test ẩn (108), corner ss** | **107/108 PASS**, 0 vi phạm timing. FAIL: **H4.31** (mục 4) |
| GLS: test ẩn, corner tt / ff | Chưa chạy cả bộ. Chỉ chạy riêng H4.31 ở tt (FAIL giống ss) |

## 2. Mô phỏng RTL

| Bộ | Seed | PASS | File kết quả |
|---|---|---|---|
| Công khai | 1 | 20/20 | `pub_hid_tb/reports/2026-12-04_public_seed1_q25_summary.csv` |
| Công khai | 7 | 20/20 | `pub_hid_tb/reports/2026-12-05_public_seed7_q25_summary.csv` |
| Ẩn | 1 | 108/108 | `pub_hid_tb/reports/2026-12-04_hidden_seed1_q25_summary.csv` |
| Testbench nhóm | 1 | 81/87 | `tb/reports/2026-12-04_tb87_seed1_q25_run.log` |

Độ phủ code RTL (testbench nhóm, 81 ca), theo statement / branch:

| Module | `uart_regs` | `uart_tx` | `uart_rx` | `spi2apb` | `baud_gen` | `sync_2ff` |
|---|---|---|---|---|---|---|
| Statement / branch | 77/77, 34/34 | 35/35, 36/36 | 41/41, 34/34 | 38/38, 25/25 | 9/9, 5/5 | 5/5, 2/2 |

Chi tiết: `docs/reports/2026-12-04_bao_cao_tong_ppa-baud-b.md`.

## 3. GLS (netlist sau layout, có trễ SDF)

**Cách chạy:**
- Netlist `apb_uart.nl.v` (≈ 4 000 instance) cùng mô hình cell sky130 (open_pdks `8afc8346…`, giữ khối `specify`).
- SDF `nom_<corner>` gắn vào `/tb_top/dut`.
- Testbench của giảng viên, không sửa; seed 1.
- Tắt timing check ở 2 flip-flop đồng bộ tầng 1 (`_1235_`, `_1237_`, chân Q nối `u_sync_cts.meta_q` và `u_sync_rx.meta_q`), vì chúng cố ý nhận tín hiệu không đồng bộ.
- SDF gắn thành công ở mọi lần chạy (`SDF Backannotation Successfully Completed`). Không có lỗi `Failed to find INSTANCE`.

### 3.1 Test công khai, 3 corner

| Corner | PASS | Vi phạm timing | Tổng `checks` |
|---|---|---|---|
| tt (25 °C, 1,80 V) | 20/20 | 0 | 563 273 |
| ss (100 °C, 1,60 V) | 20/20 | 0 | 563 273 |
| ff (−40 °C, 1,95 V) | 20/20 | 0 | 563 273 |

File: `pub_hid_tb/reports/2026-12-05_gls_public_seed1_q25_summary.csv` (cột `corner`). Báo cáo riêng: `docs/reports/2026-12-05_bao_cao_gls_ppa-baud-b.md`.

### 3.2 Test ẩn, corner ss

| Nhóm | Nội dung | PASS |
|---|---|---|
| H1 | Reset, đọc/ghi thanh ghi | 12/12 |
| H2 | `pslverr` E1–E5 | 10/10 |
| H3 | TX: 24 dạng khung × tốc độ, `cts_n`, `tx_dis` | 30/30 |
| H4 | RX: khung × tốc độ × lệch ±2 %, nhiễu, cờ lỗi, `rx_dis` | **35/36** |
| H5 | Overrun, `rts_n` | 8/8 |
| H6 | `irq`, IER, soft reset | 8/8 |
| H7 | Song công 1 000 ký tự | 4/4 |
| **Tổng** | | **107/108** |

- 0 vi phạm timing. Tổng `checks` là 12 527 216.
- Thời gian chạy khoảng 19,7 giờ. Test lâu nhất là H7.03 (khoảng 3,6 giờ).
- File: `pub_hid_tb/reports/2026-12-06_gls_hidden_ss_seed1_q25_summary.csv`.

## 4. H4.31: FAIL ở GLS (chưa xác định nguyên nhân cuối cùng)

**H4.31 kiểm tra gì:** bit `CFG.rx_dis` (tắt bộ thu) và `rts_n`, ở cấu hình 8N1, 9 600 baud, gồm 7 khung, 3 vòng:
1. Khung đến khi `rx_dis = 0` được nhận bình thường.
2. Ghi `rx_dis = 1`: khung bị bỏ qua và `rts_n = 1` (REQ-FC-03).
3. Xoá `rx_dis` về 0: `rts_n` phải về 0 (REQ-FC-01).

**Lỗi:** phép kiểm ở bước 3 không đạt ở cả 3 vòng:
```
2396941.0 ns ERR  lần 0: rts_n = 0 sau khi xoá rx_dis
4793581.0 ns ERR  lần 1: rts_n = 0 sau khi xoá rx_dis
7190221.0 ns ERR  lần 2: rts_n = 0 sau khi xoá rx_dis
FAIL H4.31 checks=134 errors=3
```
Chuỗi sau `ERR` là tên phép kiểm, tức điều test chờ đợi. Ở đây test chờ `rts_n = 0`, nhưng lúc đọc thì `rts_n` vẫn bằng 1.

| Môi trường | Kết quả H4.31 |
|---|---|
| RTL, seed 1 | PASS (134 checks, 0 lỗi) |
| GLS corner ss | FAIL, 3 lỗi |
| GLS corner tt | **FAIL, 3 lỗi, cùng các mốc thời gian** |
| GLS corner ff | đang chạy |

**Nhận định:**
- FAIL giống hệt nhau ở tt và ss, nên lỗi **không phụ thuộc vào độ lớn trễ của corner**. Giả thuyết ban đầu "trễ ở corner chậm" vì vậy không đủ để giải thích.
- Có 0 vi phạm timing, và LEC (RTL ≡ netlist sau layout) của nhóm đã PASS. Còn 2 khả năng:
  1. **Testbench đọc `rts_n` cùng thời điểm với sườn clock.** Ở RTL, `rts_n_q` đổi ngay tại sườn (trễ 0) nên test thấy giá trị mới. Ở netlist, mọi corner đều có trễ clock→Q > 0 nên test thấy giá trị cũ. Điều này khớp với việc lỗi giống nhau ở mọi corner. Logic chip vẫn đúng.
  2. **Netlist hành xử khác RTL** ở đường `rts_n` / `rx_dis` khi có trễ, ví dụ thứ tự cập nhật trong `uart_regs.v` khi ghi CFG.
- **Việc cần làm:** ghi dạng sóng H4.31 quanh mốc 2 396 941 ns (các tín hiệu `pclk`, `psel`/`penable`/`pwrite`, `cfg_q[6]`, `rts_n`), đo `rts_n` đổi trễ bao nhiêu sau sườn clock của lệnh ghi CFG, và so với RTL. Kết quả quyết định đây là giới hạn của testbench hay lỗi thiết kế.

## 5. Vấn đề còn mở

1. **H4.31 ở GLS** (mục 4): chưa xác nhận nguyên nhân.
2. **6 ca testbench nhóm không nạp được:** `tb/unit/baud_env.sv` nối cổng `presetn` mà `baud_gen` không có (`vopt-2912`). Các ca: H-03, H-04, T-2.8.1.1, T-2.8.2.1, T-2.8.2.2, C-02. Đề xuất bỏ `.presetn` và dùng xung `clr`.
3. **Chưa chạy:**
   - GLS test ẩn đủ ở tt và ff (mỗi corner ước tính 20 giờ trở lên);
   - RTL ở các seed khác (hidden seed 7, seed 2026, 134636190, 639149430);
   - SDF min/max.
4. **Giới hạn license:** Questa Starter không có `svverification`, nên không có functional coverage. License chỉ cho 1 phiên chạy cùng lúc.
