# Báo cáo tổng: nhánh `ppa/baud-b`

Nhánh `ppa/baud-b`, commit `3429ce2`. Dự án: APB-UART có cầu SPI trên Tiny Tapeout (sky130A, tile 1×1), top `tt_um_hust_apb_uart`.

## 1. Tóm tắt

| Hạng mục | Kết quả |
|---|---|
| Test công khai của giảng viên (20 test P) | **20/20 PASS** |
| Test ẩn của giảng viên (108 test H) | **108/108 PASS** |
| Testbench của nhóm (87 ca) | **81/87 PASS**. 6 ca không chạy được do lỗi testbench, không phải lỗi RTL (mục 5.1) |
| Độ phủ code RTL (statement / branch) | **100 % / 100 %** ở mọi module |
| Diện tích sau tổng hợp (Yosys, corner tt) | 10 244,8 µm² |
| Lint (Verilator `-Wall`) | PASS, 0 warning |
| LEC RTL ↔ netlist Yosys (eqy) | PASS, 70 partition |
| STA trước layout, setup WS corner ss | 23,130 ns (đường xấu nhất là đường I/O) |
| Layout, STA sau layout, GLS | **Chưa chạy trên nhánh này** |

Kết quả lint, LEC, STA trước layout và diện tích lấy từ `PPA_BRANCH.md` của nhánh. Kết quả mô phỏng ở mục 3 và 4 là lần chạy ngày 2026-12-04.

## 2. Nội dung nhánh

Nhánh chỉ thay đổi một dòng RTL trong `src/baud_gen.v`:

```verilog
assign tick = en & ({1'b0, cnt_q} >= target);
```

`baud_gen` phát xung `tick` khi bộ đếm `cnt_q` **đạt hoặc vượt** ngưỡng `target`.
- **Khi BAUD không đổi:** `cnt_q` không bao giờ vượt `target`, nên `tick` ra đúng nhịp chia baud phân số theo đặc tả.
- **Khi ghi BAUD lúc bộ thu đang kiểm start bit:** việc ghi này hợp lệ, vì lúc đó `rx_busy = 0` nên lỗi E4 không áp dụng. Nếu `target` mới nhỏ hơn giá trị bộ đếm đang có, `tick` phát ngay ở chu kỳ sau, không phải chờ bộ đếm quay vòng. Cách xử lý này **cần chốt trong đặc tả** (theo `PPA_BRANCH.md`).

Các file khác của nhánh: `PPA_BRANCH.md` (mô tả nhánh và kết quả kiểm tra).

## 3. Mô phỏng với bộ test của giảng viên

**Môi trường:**
- Questa Altera Starter FPGA Edition 2025.2, seed 1, tuỳ chọn `-nocvg`.
- Chạy bằng `pub_hid_tb/regress_win.sh`.
- Bộ ẩn dùng gói test mã hoá `hidden-enc/tests_pkg.svp`.

| Nhóm | Nội dung | Số test | PASS |
|---|---|---|---|
| P1–P7 | Bộ công khai | 20 | 20 |
| H1 | Reset, đọc/ghi thanh ghi, bit rfu, `pstrb` | 12 | 12 |
| H2 | `pslverr` E1–E5, thanh ghi không đổi khi lỗi | 10 | 10 |
| H3 | TX: 24 dạng khung × các tốc độ, `cts_n`, `tx_dis` | 30 | 30 |
| H4 | RX: dạng khung × tốc độ × lệch ±2 %, nhiễu, cờ lỗi, `rx_dis` | 36 | 36 |
| H5 | Overrun, `rts_n` | 8 | 8 |
| H6 | `irq`, IER, soft reset giữa khung | 8 | 8 |
| H7 | Song công 1 000 ký tự | 4 | 4 |
| **Tổng** | | **128** | **128** |

- Tổng số phép kiểm: 563 273 (công khai) và 12 527 276 (ẩn), **0 lỗi**.
- Thời gian chạy: khoảng 40 s (công khai) và khoảng 16 phút (ẩn).
- Kết quả từng test: `pub_hid_tb/reports/2026-12-04_public_seed1_q25_summary.csv` và `pub_hid_tb/reports/2026-12-04_hidden_seed1_q25_summary.csv`. Mỗi file có các cột `test, seed, checks, errors, result, seconds`.

## 4. Mô phỏng với testbench của nhóm

**Môi trường:**
- Chạy `tb/run.py` trên Questa như mục 3, seed 1.
- Thêm `-nocvg`: license Starter không có tính năng `svverification`, nên không nạp được `covergroup`. Code coverage vẫn đo được, nhưng **không có functional coverage**.

**Kết quả:** 81/87 PASS. Danh sách từng ca ở `tb/reports/2026-12-04_tb87_seed1_q25_run.log`.

**Độ phủ code RTL** (gộp từ 81 ca):

| Module | Statement | Branch |
|---|---|---|
| `uart_regs` | 77/77 (100 %) | 34/34 (100 %) |
| `uart_tx` | 35/35 (100 %) | 36/36 (100 %) |
| `uart_rx` | 41/41 (100 %) | 34/34 (100 %) |
| `spi2apb` | 38/38 (100 %) | 25/25 (100 %) |
| `baud_gen` | 9/9 (100 %) | 5/5 (100 %) |
| `sync_2ff` | 5/5 (100 %) | 2/2 (100 %) |
| `tt_um_hust_apb_uart` | 2/2 (100 %) | — |

Đạt ngưỡng cổng G3: statement và branch ≥ 90 %.

## 5. Vấn đề còn mở

### 5.1 6 ca testbench không chạy được: `tb/unit/baud_env.sv` không khớp cổng `baud_gen`

- **Các ca:** `H-03`, `H-04`, `T-2.8.1.1`, `T-2.8.2.1`, `T-2.8.2.2`, `C-02`.
- **Lỗi:**
  ```
  ** Error (suppressible): tb/unit/baud_env.sv(8): (vopt-2912) Port 'presetn' not found in module 'baud_gen'
  ```
- **Nguyên nhân:** fixture `baud_env` nối cổng `presetn` vào `baud_gen`, nhưng `src/baud_gen.v` không có cổng này. Thiết kế không reset `baud_gen`, mà nạp lại bộ đếm bằng `clr` trước khi bật `en`.
- **Ảnh hưởng:** đây đúng là 6 ca kiểm trực tiếp `baud_gen`, module mà nhánh này sửa. Hiện phép so `>=` chỉ được kiểm gián tiếp qua các test hệ thống (mục 3), và qua độ phủ 100 % của `baud_gen`.
- **Đề xuất:** sửa `baud_env.sv`: bỏ `.presetn(presetn)`, thay bước reset bằng một xung `clr`. Sau đó chạy lại 6 ca. Nên thêm một ca ghi BAUD khi bộ thu đang ở trạng thái kiểm start bit, để kiểm hành vi mới ở mục 2.

### 5.2 Chưa làm trên nhánh này

- Harden (LibreLane), STA sau layout ở 9 corner, DRC/LVS/antenna.
- GLS có SDF ở các corner tt, ss, ff.
- Chạy test ẩn với các seed khác ngoài seed 1.
- Chốt trong đặc tả cách xử lý khi ghi BAUD lúc đang kiểm start bit.

## 6. Cách chạy lại

```bash
# Test của giảng viên (Git Bash, trong pub_hid_tb/; QUESTA_BIN trỏ tới thư mục win64 của Questa)
bash regress_win.sh public 1 <thư_mục_kết_quả>
bash regress_win.sh hidden 1 <thư_mục_kết_quả>

# Testbench của nhóm (cần thêm -nocvg cho vsim nếu dùng license Questa Starter)
python -I -X utf8 tb/run.py --questa-bin <thư_mục_win64> --seed 1 --rtl src/*.v
```
