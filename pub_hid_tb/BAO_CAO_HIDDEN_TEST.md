# Báo cáo bộ test ẩn H (108 test)

## 1. Môi trường

| Mục | Giá trị |
|---|---|
| Ngày chạy | 2026-11-29 (mục 2–5, seed 1); 2026-11-30 (mục 6, 5 seed) |
| Simulator | Questa Altera Starter FPGA Edition 2025.2 (25.1std), license `SW-QUESTA` |
| Tuỳ chọn | `-nocvg` (không có functional coverage), seed 1 ở mục 2–5 |
| RTL | 9 tệp `.v` trong `src/`, commit `af339b0`; nội dung trùng `rtl/` của commit `2fb7215` (nơi chạy mục 2–5) |
| Bộ test | `pub_hid_tb/` (copy `public-tests/` của thầy, bản 2026-11-20), `files_hidden.f` |
| CSV kết quả | `pub_hid_tb/reports/2026-11-29_hidden_seed1_q25_summary.csv` |

Thầy xác nhận gói test trên Siemens Questa Sim-64 2025.1_2; bản Altera 2025.2 không nằm trong phạm vi thầy đã kiểm. Cách chạy lại: `pub_hid_tb/CHAY_WINDOWS.md`.

## 2. Tổng hợp

| Nhóm | Nội dung | Mục spec | Trọng số phần A | PASS | FAIL |
|---|---|---|---|---|---|
| G1 | reset, đọc ghi thanh ghi, bit rfu, pstrb | 4, 5.1 | 6 | 12/12 | 0 |
| G2 | pslverr E1–E5, thanh ghi không đổi khi lỗi | 5.2 | 5 | 10/10 | 0 |
| G3 | TX: 24 khung × 7 tốc độ, ±1,0 %, cts_n, tx_dis | 4.3, 6.1, 6.3 | 9 | 30/30 | 0 |
| G4 | RX: 24 khung × 7 tốc độ × δ ±2,0 %, nhiễu, cờ lỗi, rx_dis | 6.2 | 10 | 36/36 | 0 |
| G5 | overrun, rts_n | 6.2, 6.4 | 4 | 8/8 | 0 |
| G6 | irq, IER, soft_rst giữa khung | 6.5, 7 | 3 | 8/8 | 0 |
| G7 | song công 1 000 ký tự | 1, 6 | 3 | 4/4 | 0 |
| **Tổng** | | | | **108/108** | **0** |

Bộ public (20 test P) cùng môi trường: 20/20 PASS.

## 3. Test FAIL

Không có test FAIL.

Lần chạy 2026-11-28 trên RTL commit `4281820` đạt 97/108. Ba lỗi RTL của lần đó đã sửa trong commit `8605bff`, `2fb7215`:

| Lỗi | Test FAIL trước đó | Cách RTL hiện tại xử lý |
|---|---|---|
| `rts_n` trễ 1 chu kỳ so với `rx_done`, `CFG.rx_dis` (spec 6.4, `ap_rts_eq`) | H4.19, H4.28, H4.29, H4.31, H4.35, H5.07, H7.01–H7.04 | `uart_regs.v:110`: `rts_n_q` tính từ giá trị kế tiếp của `rx_dis` và `rx_done` |
| 1 chu kỳ `rx_busy = 0` và `rx_done = 0` cuối khung nhận (SI-08) | H4.28 | `uart_rx.v:39`: `rx_valid` phát ngay ở mẫu stop bit cuối, `rx_done` lên cùng sườn `rx_busy` xuống |
| E3 khi ghi TXDATA với `pstrb[0] = 0` (spec 5.2, SI-04) | H2.03 | `uart_regs.v:47`: E3 chỉ khi `pstrb[0] = 1` |

## 4. Nội dung từng test

Mã nguồn test H bị mã hoá IEEE 1735, không đọc được. Cột "Nội dung kiểm" là các dòng `ERR` mà test in ra khi chạy trên module rỗng `tb/stub/apb_uart.v` (chạy 2026-11-28; module rỗng không đổi theo RTL). Vì vậy:

- Đây là **mẫu** phép kiểm, không phải toàn bộ test: mỗi dạng thông báo lấy một dòng, tối đa 6 dòng.
- G1 và H2.01–H2.10 chạy hết test trên module rỗng. G3–G7 bị giới hạn 30 ms mô phỏng hoặc 60 s thực, nên chỉ thấy phần đầu của test.
- Giá trị "đọc" trong các dòng lấy từ module rỗng nên bằng 0; giá trị "kỳ vọng" là của test.
- Bỏ các dòng chung cho mọi test (`pready = 0`, assertion của khung).
- Một số chữ có dấu bị simulator làm hỏng byte, đã khôi phục theo ngữ cảnh.
- "checks", "errors", "Mô phỏng (ms)" lấy từ lần chạy trên RTL nhóm.

Hàm dùng chung của thầy cho test H nằm ở `tb/tests/h_lib.sv` (không mã hoá): `tx_sweep` (24 dạng khung, mẫu đầu `0x55`), `rx_sweep`/`rx_burst` (khung liền nhau, bên phát lệch δ), `tx_done_timing` (cửa sổ `[t_end − 2T, t_end + 6T]`), `rx_done_timing` (cửa sổ `[t_fall + (N − 9/16)·b + T, t_fall + (N − 1/2)·b + 8T]`), `duplex_batch` (song công, `cts_n` ngẫu nhiên, tiêm lỗi RX). Không biết chắc test nào gọi hàm nào.

### G1: reset, đọc ghi thanh ghi, bit rfu, pstrb (spec 4, 5.1)

| Test | Kết quả | checks | errors | Mô phỏng (ms) | Nội dung kiểm |
|---|---|---|---|---|---|
| H1.01 | PASS | 3330 | 0 | 2.27 | tx = 0 trong chu kỳ có reset<br>rts_n = 0 trong chu kỳ có reset<br>STAT sau reset: đọc 0x00000000, kỳ vọng 0x00000001<br>BAUD sau reset: đọc 0x00000000, kỳ vọng 0x0000900d<br>H1.01 TX sau reset: tx_done không lên 1 trong thời hạn<br>H1.01 TX sau reset: không thu được khung trên tx trong thời hạn |
| H1.02 | PASS | 144 | 0 | 0.01 | lần 0: STAT: đọc 0x00000000, kỳ vọng 0x00000001<br>lần 0: BAUD: đọc 0x00000000, kỳ vọng 0x0000900d |
| H1.03 | PASS | 768 | 0 | 0.02 | walk-1 0x000 bit 0: đọc 0x00000000, kỳ vọng 0x00000001<br>walk-1 BAUD bit 0: đọc 0x00000000, kỳ vọng 0x00000001 |
| H1.04 | PASS | 1200 | 0 | 0.03 | lượt 0: 0x000 strb=1011 data=0x4702d764: đọc 0x00000000, kỳ vọng 0x00000064 |
| H1.05 | PASS | 126 | 0 | 0.00 | div_frac = 0: đọc 0x00000000, kỳ vọng 0x0000000d<br>div_int = 0x001: đọc 0x00000000, kỳ vọng 0x00004001<br>rfu [31:16] đọc 0 (0xFFFF_900D): đọc 0x00000000, kỳ vọng 0x0000900d<br>rfu [31:16] đọc 0 (0x1234_C0A2): đọc 0x00000000, kỳ vọng 0x0000c0a2 |
| H1.06 | PASS | 3286 | 0 | 0.09 | H1.06: tx_done không lên 1 trong thời hạn |
| H1.07 | PASS | 302 | 0 | 0.01 | 0x000 lane 0 mẫu 0: đọc 0x00000000, kỳ vọng 0x00000014<br>BAUD lane 1 riêng: đọc 0x00000000, kỳ vọng 0x0000a50d |
| H1.08 | PASS | 600 | 0 | 0.02 | lượt 2: 0x014 strb=1001: đọc 0x00000000, kỳ vọng 0x000090b3 |
| H1.09 | PASS | 361 | 0 | 0.01 | lượt 0: đọc 0x000 ngay sau ghi: đọc 0x00000000, kỳ vọng 0x00000064<br>lượt 0: đọc B: đọc 0x00000000, kỳ vọng 0x00000038<br>lượt 0: đọc A: đọc 0x00000000, kỳ vọng 0x00000071 |
| H1.10 | PASS | 121 | 0 | 0.00 | đọc TXDATA với setup 1 chu kỳ: đọc 0x00000000, kỳ vọng 0x0000005a<br>đọc CFG với setup 1 chu kỳ: đọc 0x00000000, kỳ vọng 0x00000033<br>đọc STAT với setup 1 chu kỳ: đọc 0x00000000, kỳ vọng 0x00000011<br>đọc BAUD với setup 1 chu kỳ: đọc 0x00000000, kỳ vọng 0x00008145<br>đọc IER với setup 1 chu kỳ: đọc 0x00000000, kỳ vọng 0x00000006 |
| H1.11 | PASS | 75 | 0 | 0.28 | H1.11 (1): rx_done không lên 1 trong thời hạn<br>(1) đọc STAT lần 0: STAT=0x00 giữ cờ<br>(2) đọc STAT lần 0: STAT=0x00 giữ overrun<br>(2) RXDATA khung đầu: đọc 0x00000000, kỳ vọng 0x00000011<br>(3) STAT=0x00 sau ghi CFG = 0x60 (back-to-back) |
| H1.12 | PASS | 160 | 0 | 0.70 | H1.12 5N1 0xFF: rx_done không lên 1 trong thời hạn<br>H1.12 5N1 0xFF: rx_done = 0 khi đọc khung<br>H1.12 5N1 0xFF: RXDATA: đọc 0x00000000, kỳ vọng 0x0000001f |

### G2: pslverr E1–E5, thanh ghi không đổi khi lỗi (spec 5.2)

| Test | Kết quả | checks | errors | Mô phỏng (ms) | Nội dung kiểm |
|---|---|---|---|---|---|
| H2.01 | PASS | 348 | 0 | 0.01 | pslverr = 0, kỳ vọng 1 (đọc 0x414 strb=0000 data=0x00000000)<br>pslverr = 0, kỳ vọng 1 (ghi 0x414 strb=1011 data=0x4702d764)<br>sau 64 địa chỉ sai: TXDATA: đọc 0x00000000, kỳ vọng 0x000000a5<br>sau 64 địa chỉ sai: CFG: đọc 0x00000000, kỳ vọng 0x0000004b<br>sau 64 địa chỉ sai: BAUD: đọc 0x00000000, kỳ vọng 0x0000b028<br>sau 64 địa chỉ sai: IER: đọc 0x00000000, kỳ vọng 0x00000003 |
| H2.02 | PASS | 60 | 0 | 0.10 | pslverr = 0, kỳ vọng 1 (ghi 0x004 strb=0100 data=0xadd70414)<br>H2.02: rx_done không lên 1 trong thời hạn<br>STAT=0x00 giữ cờ sau ghi lỗi E2<br>RXDATA giữ nguyên sau ghi lỗi E2: đọc 0x00000000, kỳ vọng 0x00000096 |
| H2.03 | PASS | 39086 | 0 | 2.08 | pslverr = 0, kỳ vọng 1 (ghi 0x000 strb=0001 data=0xffffff11)<br>TXDATA giữ sau E3 lane 0: đọc 0x00000000, kỳ vọng 0x0000003c<br>TXDATA giữ sau ghi lane 3:1 khi bận: đọc 0x00000000, kỳ vọng 0x0000003c<br>TXDATA giữ sau ghi pstrb = 0000 khi bận: đọc 0x00000000, kỳ vọng 0x0000003c<br>TXDATA giữ sau ghi lane 1 khi bận: đọc 0x00000000, kỳ vọng 0x0000003c<br>TXDATA giữ sau E3 đủ lane: đọc 0x00000000, kỳ vọng 0x0000003c |
| H2.04 | PASS | 78146 | 0 | 3.13 | pslverr = 0, kỳ vọng 1 (ghi 0x00c strb=1111 data=0x00000001)<br>H2.04 (1): tx_done không lên 1 trong thời hạn<br>H2.04 (1): không thu được khung trên tx trong thời hạn<br>H2.04 khung 2: tx_done không lên 1 trong thời hạn<br>H2.04 khung 2: không thu được khung trên tx trong thời hạn |
| H2.05 | PASS | 39083 | 0 | 1.04 | pslverr = 0, kỳ vọng 1 (ghi 0x008 strb=0001 data=0x0000007f)<br>CFG giữ sau E4: đọc 0x00000000, kỳ vọng 0x00000003<br>CFG giữ sau ghi lane 3:1 khi bận: đọc 0x00000000, kỳ vọng 0x00000003<br>H2.05: tx_done không lên 1 trong thời hạn<br>H2.05: không thu được khung trên tx trong thời hạn<br>CFG ghi được khi tx_done = 1: đọc 0x00000000, kỳ vọng 0x0000001f |
| H2.06 | PASS | 34 | 0 | 1.15 | rx_busy = 1 giữa khung<br>pslverr = 0, kỳ vọng 1 (ghi 0x008 strb=0001 data=0x0000007f)<br>CFG giữ sau E4 (rx_busy): đọc 0x00000000, kỳ vọng 0x00000003<br>H2.06: rx_done không lên 1 trong thời hạn<br>H2.06 khung: rx_done = 0 khi đọc khung<br>H2.06 khung: RXDATA: đọc 0x00000000, kỳ vọng 0x00000096 |
| H2.07 | PASS | 39099 | 0 | 2.19 | pslverr = 0, kỳ vọng 1 (ghi 0x014 strb=0001 data=0x00008145)<br>(a) BAUD giữ khi đang phát: đọc 0x00000000, kỳ vọng 0x0000c0a2<br>(a) CFG giữ khi đang phát: đọc 0x00000000, kỳ vọng 0x00000003<br>H2.07 (a): tx_done không lên 1 trong thời hạn<br>H2.07 (a): không thu được khung trên tx trong thời hạn<br>(b) rx_busy = 1 giữa khung |
| H2.08 | PASS | 32 | 0 | 0.00 | pslverr = 0, kỳ vọng 1 (ghi 0x014 strb=0001 data=0x00000000)<br>BAUD giữ 0x0001 sau E5 lane 0: đọc 0x00000000, kỳ vọng 0x00000001<br>BAUD lane 1 = 0 với [7:0] = 0x0D không lỗi: đọc 0x00000000, kỳ vọng 0x0000000d<br>BAUD lane 1 = 0x50 không lỗi: đọc 0x00000000, kỳ vọng 0x0000500d |
| H2.09 | PASS | 39158 | 0 | 2.09 | pslverr = 0, kỳ vọng 1 (ghi 0x01c strb=1111 data=0xffffffff)<br>sau E1: TXDATA: đọc 0x00000000, kỳ vọng 0x00000077<br>sau E1: CFG: đọc 0x00000000, kỳ vọng 0x00000003<br>sau E1: BAUD: đọc 0x00000000, kỳ vọng 0x0000c0a2<br>sau E1: IER: đọc 0x00000000, kỳ vọng 0x00000005<br>sau E3 TXDATA: TXDATA: đọc 0x00000000, kỳ vọng 0x00000077 |
| H2.10 | PASS | 56 | 0 | 2.40 | (a) STAT sau soft_rst: đọc 0x00000000, kỳ vọng 0x00000001<br>(b) STAT sau soft_rst khi đang phát: đọc 0x00000000, kỳ vọng 0x00000001<br>(b) BAUD sau soft_rst: đọc 0x00000000, kỳ vọng 0x0000900d<br>(c) STAT sau soft_rst khi đang nhận: đọc 0x00000000, kỳ vọng 0x00000001<br>(d) BAUD sau soft_rst pstrb = 0010: đọc 0x00000000, kỳ vọng 0x0000900d<br>(e) STAT sau soft_rst 0xFFFF_FFFF: đọc 0x00000000, kỳ vọng 0x00000001 |

### G3: TX: 24 khung × 7 tốc độ, ±1,0 %, cts_n, tx_dis (spec 4.3, 6.1, 6.3)

| Test | Kết quả | checks | errors | Mô phỏng (ms) | Nội dung kiểm |
|---|---|---|---|---|---|
| H3.01 | PASS | 17737 | 0 | 295.67 | H3.01 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.01 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.02 | PASS | 17737 | 0 | 148.18 | H3.02 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.02 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.03 | PASS | 17737 | 0 | 74.32 | H3.03 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.03 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.04 | PASS | 17620 | 0 | 37.14 | H3.04 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.04 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.05 | PASS | 17296 | 0 | 18.55 | H3.05 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.05 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.06 | PASS | 17035 | 0 | 12.39 | H3.06 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.06 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.07 | PASS | 16252 | 0 | 6.21 | H3.07 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.07 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.08 | PASS | 50073 | 0 | 1.33 | H3.08 5N1 0x5f: tx_done không lên 1 trong thời hạn<br>H3.08 5N1 0x5f: không thu được khung trên tx trong thời hạn |
| H3.09 | PASS | 74576 | 0 | 1.99 | H3.09 5O1 0x14: tx_done không lên 1 trong thời hạn<br>H3.09 5O1 0x14: không thu được khung trên tx trong thời hạn<br>watchdog: test không kết thúc sau 10000000 ns |
| H3.10 | PASS | 18958 | 0 | 0.51 | H3.10 8N1 115200: tx_done không lên 1 trong thời hạn<br>H3.10 8N1 115200: không thu được khung trên tx trong thời hạn |
| H3.11 | PASS | 20911 | 0 | 0.56 | H3.11 8N2 115200: tx_done không lên 1 trong thời hạn<br>H3.11 8N2 115200: không thu được khung trên tx trong thời hạn |
| H3.12 | PASS | 9818 | 0 | 0.30 | H3.12 trễ 0: tx_done không lên 1 trong thời hạn<br>H3.12 trễ 0: không thu được khung trên tx trong thời hạn<br>tx = 1, không khung khi chờ cts_n |
| H3.13 | PASS | 3332 | 0 | 0.13 | tx = 1 khi chờ cts_n<br>pslverr = 0, kỳ vọng 1 (ghi 0x000 strb=0001 data=0x00000011)<br>khi chờ cts_n: TXDATA: đọc 0x00000000, kỳ vọng 0x0000003c<br>khi chờ cts_n: CFG: đọc 0x00000000, kỳ vọng 0x00000003<br>khi chờ cts_n: BAUD: đọc 0x00000000, kỳ vọng 0x0000900d<br>H3.13: tx_done không lên 1 trong thời hạn |
| H3.14 | PASS | 5737 | 0 | 0.29 | watchdog: test không kết thúc sau 10000000 ns |
| H3.15 | PASS | 3307 | 0 | 0.26 | irq = 1 trước start_tx<br>lần 0: tx_done = 1 sau start_tx khi tx_dis = 1<br>lần 0: irq giữ 1<br>không khung khi tx_dis = 1<br>H3.15 khung sau khi tx_dis = 0: tx_done không lên 1 trong thời hạn<br>H3.15 khung sau khi tx_dis = 0: không thu được khung trên tx trong thời hạn |
| H3.16 | PASS | 60570 | 0 | 2.08 | watchdog: test không kết thúc sau 30000000 ns |
| H3.17 | PASS | 65383 | 0 | 1.74 | H3.17 khung 0: tx_done không lên 1 trong thời hạn |
| H3.18 | PASS | 1974 | 0 | 9.92 | H3.18 115200 baud khung 0: tx_done không lên 1 trong thời hạn<br>H3.18 115200 baud khung 0: không thu được khung trên tx trong thời hạn |
| H3.19 | PASS | 19747 | 0 | 3.02 | Không thấy thông báo riêng trong phần đã chạy |
| H3.20 | PASS | 15370 | 0 | 3.13 | H3.20 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.20 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.21 | PASS | 13561 | 0 | 1.55 | H3.21 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.21 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.22 | PASS | 10483 | 0 | 0.79 | H3.22 5N1 #0 0x55: tx_done không lên 1 trong thời hạn<br>H3.22 5N1 #0 0x55: không thu được khung trên tx trong thời hạn |
| H3.23 | PASS | 3182731 | 0 | 84.85 | H3.23 khung 0 7O2 38400 baud 0x85: tx_done không lên 1 trong thời hạn<br>H3.23 khung 0 7O2 38400 baud 0x85: không thu được khung trên tx trong thời hạn |
| H3.24 | PASS | 3207433 | 0 | 85.51 | H3.24 khung 0 5N2 38400 baud 0x05: tx_done không lên 1 trong thời hạn<br>H3.24 khung 0 5N2 38400 baud 0x05: không thu được khung trên tx trong thời hạn |
| H3.25 | PASS | 3122461 | 0 | 83.24 | H3.25 khung 0 8E2 115200 baud 0x47: tx_done không lên 1 trong thời hạn<br>H3.25 khung 0 8E2 115200 baud 0x47: không thu được khung trên tx trong thời hạn |
| H3.26 | PASS | 3274 | 0 | 0.89 | tx ≠ 1 ở 10000 chu kỳ sau reset<br>H3.26 khung: tx_done không lên 1 trong thời hạn<br>H3.26 khung: không thu được khung trên tx trong thời hạn<br>tx ≠ 1 ở 10000 chu kỳ sau khung |
| H3.27 | PASS | 33 | 0 | 2.80 | (a) không khung khi start_tx cùng lệnh soft_rst<br>(a) STAT: đọc 0x00000000, kỳ vọng 0x00000001<br>(a) BAUD: đọc 0x00000000, kỳ vọng 0x0000900d<br>watchdog: test không kết thúc sau 30000000 ns |
| H3.28 | PASS | 3293 | 0 | 0.26 | lệnh 0: tx_done = 1<br>không khung sau các lệnh start_tx = 0<br>H3.28 khung: tx_done không lên 1 trong thời hạn<br>H3.28 khung: không thu được khung trên tx trong thời hạn |
| H3.29 | PASS | 32684 | 0 | 0.87 | H3.29 khung 0: tx_done không lên 1 trong thời hạn<br>H3.29 khung 0: không thu được khung trên tx trong thời hạn |
| H3.30 | PASS | 6541 | 0 | 0.35 | H3.30 khung d1: tx_done không lên 1 trong thời hạn<br>H3.30 khung d1: không thu được khung trên tx trong thời hạn<br>H3.30 d2: tx_done không lên 1 trong thời hạn<br>H3.30 d2: không thu được khung trên tx trong thời hạn |

### G4: RX: 24 khung × 7 tốc độ × δ ±2,0 %, nhiễu, cờ lỗi, rx_dis (spec 6.2)

| Test | Kết quả | checks | errors | Mô phỏng (ms) | Nội dung kiểm |
|---|---|---|---|---|---|
| H4.01 | PASS | 22111 | 0 | 217.69 | H4.01 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.01 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.01 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.02 | PASS | 22300 | 0 | 213.34 | H4.02 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.02 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.02 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.03 | PASS | 22519 | 0 | 209.15 | H4.03 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.03 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.03 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.04 | PASS | 22006 | 0 | 108.85 | H4.04 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.04 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.04 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.05 | PASS | 22240 | 0 | 106.67 | H4.05 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.05 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.05 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.06 | PASS | 22441 | 0 | 104.58 | H4.06 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.06 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.06 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.07 | PASS | 21817 | 0 | 54.43 | H4.07 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.07 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.07 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.08 | PASS | 22111 | 0 | 53.34 | H4.08 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.08 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.08 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.09 | PASS | 22291 | 0 | 52.29 | H4.09 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.09 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.09 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.10 | PASS | 21451 | 0 | 27.22 | H4.10 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.10 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.10 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.11 | PASS | 21745 | 0 | 26.67 | H4.11 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.11 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.11 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.12 | PASS | 22024 | 0 | 26.15 | H4.12 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.12 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.12 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.13 | PASS | 20977 | 0 | 13.61 | H4.13 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.13 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.13 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.14 | PASS | 21232 | 0 | 13.34 | H4.14 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.14 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.14 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.15 | PASS | 21511 | 0 | 13.08 | H4.15 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.15 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.15 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.16 | PASS | 20518 | 0 | 9.07 | H4.16 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.16 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.16 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.17 | PASS | 20332 | 0 | 8.89 | H4.17 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.17 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.17 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.18 | PASS | 20794 | 0 | 8.72 | H4.18 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.18 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.18 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.19 | PASS | 19285 | 0 | 4.54 | H4.19 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.19 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.19 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.20 | PASS | 19102 | 0 | 4.45 | H4.20 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.20 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.20 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.21 | PASS | 18892 | 0 | 4.36 | H4.21 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.21 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.21 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.22 | PASS | 252 | 0 | 29.75 | 2400 baud: STAT 2 bit sau xung 0.30 bit: đọc 0x00000000, kỳ vọng 0x00000001<br>H4.22 2400 baud khung sau xung: rx_done không lên 1 trong thời hạn<br>H4.22 2400 baud khung sau xung: rx_done = 0 khi đọc khung<br>H4.22 2400 baud khung sau xung: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.23 | PASS | 180 | 0 | 18.72 | 115200 baud 8N1: STAT sau start bit giả: đọc 0x00000000, kỳ vọng 0x00000001<br>H4.23: rx_done không lên 1 trong thời hạn<br>H4.23 115200 baud 8N1: rx_done = 0 khi đọc khung<br>H4.23 115200 baud 8N1: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.24 | PASS | 360 | 0 | 2.72 | H4.24 5O1 sai parity: rx_done không lên 1 trong thời hạn<br>H4.24 5O1 sai parity: rx_done = 0 khi đọc khung<br>H4.24 5O1 sai parity: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014<br>H4.24 5O1 sai parity: parity_err = 0, kỳ vọng 1<br>H4.24 5O1 đúng parity: rx_done không lên 1 trong thời hạn<br>H4.24 5O1 đúng parity: rx_done = 0 khi đọc khung |
| H4.25 | PASS | 216 | 0 | 10.44 | H4.25 5N1 stop = 0: rx_done không lên 1 trong thời hạn<br>H4.25 5N1 stop = 0: rx_done = 0 khi đọc khung<br>H4.25 5N1 stop = 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014<br>H4.25 5N1 stop = 0: frame_err = 0, kỳ vọng 1<br>H4.25 5N1 khung đúng: rx_done không lên 1 trong thời hạn<br>H4.25 5N1 khung đúng: rx_done = 0 khi đọc khung |
| H4.26 | PASS | 272 | 0 | 1.60 | H4.26 5N2 stop 2 = 0: rx_done không lên 1 trong thời hạn<br>H4.26 5N2 stop 2 = 0: rx_done = 0 khi đọc khung<br>H4.26 5N2 stop 2 = 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014<br>H4.26 5N2 stop 2 = 0: frame_err = 0, kỳ vọng 1<br>H4.26 5N2 cả hai stop = 0: rx_done không lên 1 trong thời hạn<br>H4.26 5N2 cả hai stop = 0: rx_done = 0 khi đọc khung |
| H4.27 | PASS | 108 | 0 | 0.59 | H4.27 8E1 parity + frame: rx_done không lên 1 trong thời hạn<br>H4.27 8E1 parity + frame: rx_done = 0 khi đọc khung<br>H4.27 8E1 parity + frame: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014<br>H4.27 8E1 parity + frame: parity_err = 0, kỳ vọng 1<br>H4.27 8E1 parity + frame: frame_err = 0, kỳ vọng 1<br>H4.27 8E1 khung đúng: rx_done không lên 1 trong thời hạn |
| H4.28 | PASS | 50387 | 0 | 1.81 | H4.28 8N1 115200: rx_done không lên 1<br>H4.28 8N1 115200: RXDATA: đọc 0x00000000, kỳ vọng 0x0000005a<br>rx_busy = 0 tại 0,75 bit sau sườn xuống start bit<br>H4.28 khung cuối: rx_done không lên 1 trong thời hạn<br>H4.28 RXDATA khung cuối: đọc 0x00000000, kỳ vọng 0x000000c3 |
| H4.29 | PASS | 180135 | 0 | 54.47 | H4.29 115200 +4 % khung 0: rx_done không lên 1 trong thời hạn<br>H4.29 115200 +4 % khung 0: rx_done = 0 khi đọc khung<br>H4.29 115200 +4 % khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.30 | PASS | 87 | 0 | 0.48 | tình huống 0: rx_done = 1 trước khi đọc<br>tình huống 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014<br>tình huống 0: STAT = 0x00 ở lệnh đọc liền sau RXDATA<br>tình huống 0: STAT = 0x00 sau 1 idle<br>tình huống 1: parity_err = 1 trước khi đọc<br>tình huống 2: frame_err = 1 trước khi đọc |
| H4.31 | PASS | 134 | 0 | 8.34 | H4.31 khung trước khi rx_dis = 1: rx_done không lên 1 trong thời hạn<br>H4.31 khung trước khi rx_dis = 1: rx_done = 0 khi đọc khung<br>H4.31 khung trước khi rx_dis = 1: RXDATA: đọc 0x00000000, kỳ vọng 0x000000a5<br>lần 0: STAT trước khung khi rx_dis = 1: đọc 0x00000000, kỳ vọng 0x00000021<br>lần 0: rts_n = 1 giữa khung khi rx_dis = 1<br>lần 0: STAT sau khung bỏ bỏ qua: đọc 0x00000000, kỳ vọng 0x00000021 |
| H4.32 | PASS | 57 | 0 | 0.50 | STAT sau 2 khung khi rx_dis = 1: đọc 0x00000000, kỳ vọng 0x00000021<br>rts_n = 1 khi rx_dis = 1<br>H4.32 khung sau khi rx_dis = 0: rx_done không lên 1 trong thời hạn<br>H4.32 khung sau khi rx_dis = 0: rx_done = 0 khi đọc khung<br>H4.32 khung sau khi rx_dis = 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000033<br>STAT sau khung khi rx_dis = 1 lần 2: đọc 0x00000000, kỳ vọng 0x00000021 |
| H4.33 | PASS | 312 | 0 | 1.49 | H4.33 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.33 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.33 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H4.34 | PASS | 68 | 0 | 2.60 | 9600 baud: STAT ngay sau soft_rst giữa khung: đọc 0x00000000, kỳ vọng 0x00000001<br>9600 baud: STAT sau khi rx nghỉ: đọc 0x00000000, kỳ vọng 0x00000001<br>H4.34 9600 baud khung sau soft_rst: rx_done không lên 1 trong thời hạn<br>H4.34 9600 baud khung sau soft_rst: rx_done = 0 khi đọc khung<br>H4.34 9600 baud khung sau soft_rst: RXDATA: đọc 0x00000000, kỳ vọng 0x00000064 |
| H4.35 | PASS | 39433 | 0 | 4.28 | H4.35 230400 −2 % 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.35 230400 −2 % 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.35 230400 −2 % 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014<br>H4.35 230400 +2 % 5N1 khung 0: rx_done không lên 1 trong thời hạn<br>H4.35 230400 +2 % 5N1 khung 0: rx_done = 0 khi đọc khung<br>H4.35 230400 +2 % 5N1 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000016 |
| H4.36 | PASS | 3551 | 0 | 897.44 | Không thấy thông báo riêng trong phần đã chạy |

### G5: overrun, rts_n (spec 6.2, 6.4)

| Test | Kết quả | checks | errors | Mô phỏng (ms) | Nội dung kiểm |
|---|---|---|---|---|---|
| H5.01 | PASS | 99 | 0 | 2.86 | 8N1: STAT=0x00 có rx_done, overrun<br>8N1: RXDATA giữ khung đầu: đọc 0x00000000, kỳ vọng 0x00000014<br>8N1: STAT=0x00 sau đọc RXDATA<br>H5.01 8N1 khung thứ ba: rx_done không lên 1 trong thời hạn<br>H5.01 8N1 khung thứ ba: rx_done = 0 khi đọc khung<br>H5.01 8N1 khung thứ ba: RXDATA: đọc 0x00000000, kỳ vọng 0x0000001b |
| H5.02 | PASS | 44 | 0 | 0.63 | lần 0: STAT=0x00 có rx_done, overrun<br>lần 0: RXDATA giữ khung đầu: đọc 0x00000000, kỳ vọng 0x00000014<br>lần 0: STAT=0x00 sau đọc<br>H5.02 khung sau: rx_done không lên 1 trong thời hạn<br>H5.02 khung sau: rx_done = 0 khi đọc khung<br>H5.02 khung sau: RXDATA: đọc 0x00000000, kỳ vọng 0x00000018 |
| H5.03 | PASS | 85 | 0 | 0.91 | lượt 0: overrun = 1<br>H5.03 lượt 0 khung thứ ba: rx_done không lên 1 trong thời hạn<br>H5.03 lượt 0 khung thứ ba: rx_done = 0 khi đọc khung<br>H5.03 lượt 0 khung thứ ba: RXDATA: đọc 0x00000000, kỳ vọng 0x0000001b |
| H5.04 | PASS | 105 | 0 | 0.87 | H5.04 khung 0: rx_done không lên 1 trong thời hạn<br>khung 0: rts_n = 1 khi rx_done = 1<br>rts_n có 0 sườn lên, kỳ vọng 10 |
| H5.05 | PASS | 26 | 0 | 0.09 | (a) rts_n = 1 khi rx_dis = 1<br>H5.05: rx_done không lên 1 trong thời hạn<br>(b) rts_n = 1 khi rx_done = 1<br>(b) rts_n = 1 khi rx_dis = 1 và rx_done = 1<br>(b) RXDATA: đọc 0x00000000, kỳ vọng 0x0000005a |
| H5.06 | PASS | 30 | 0 | 0.00 | trong reset chu kỳ 0: rts_n = 0<br>lần 0: rts_n = 1 trong reset mềm (mẫu 0, 0)<br>lần 0: STAT sau reset mềm: đọc 0x00000000, kỳ vọng 0x00000001 |
| H5.07 | PASS | 622540 | 0 | 33.69 | H5.07 khung 0: rx_done không lên 1 trong thời hạn<br>H5.07 khung 0: rx_done = 0 khi đọc khung<br>H5.07 khung 0: RXDATA: đọc 0x00000000, kỳ vọng 0x00000014 |
| H5.08 | PASS | 46 | 0 | 0.60 | trường hợp 0: STAT=0x00 có rx_done, overrun<br>trường hợp 0: RXDATA giữ khung đầu: đọc 0x00000000, kỳ vọng 0x00000014<br>trường hợp 0: STAT=0x00 sau đọc<br>trường hợp 1: parity_err = 0 |

### G6: irq, IER, soft_rst giữa khung (spec 6.5, 7)

| Test | Kết quả | checks | errors | Mô phỏng (ms) | Nội dung kiểm |
|---|---|---|---|---|---|
| H6.01 | PASS | 42355 | 0 | 2.26 | irq = 1 khi rảnh<br>H6.01: tx_done không lên 1 trong thời hạn<br>115200 baud khung 0: irq = 1 sau tx_done<br>H6.01: không thu được khung trên tx trong thời hạn |
| H6.02 | PASS | 34 | 0 | 0.26 | H6.02: rx_done không lên 1 trong thời hạn<br>khung 0: irq = 1 khi rx_done = 1 |
| H6.03 | PASS | 42 | 0 | 0.40 | H6.03: rx_done không lên 1 trong thời hạn<br>lần 0: cờ parity_err = 1<br>lần 0: irq = 1 do parity_err<br>H6.03 khung đúng: rx_done không lên 1 trong thời hạn |
| H6.04 | PASS | 42 | 0 | 0.37 | H6.04: rx_done không lên 1 trong thời hạn<br>lần 0: cờ frame_err = 1<br>lần 0: irq = 1 do frame_err<br>H6.04 khung đúng: rx_done không lên 1 trong thời hạn |
| H6.05 | PASS | 42 | 0 | 0.54 | H6.05: rx_done không lên 1 trong thời hạn<br>lần 0: cờ overrun = 1<br>lần 0: irq = 1 do overrun<br>H6.05 khung đúng: rx_done không lên 1 trong thời hạn |
| H6.06 | PASS | 42 | 0 | 0.10 | H6.06: rx_done không lên 1 trong thời hạn<br>cờ rx_done, parity_err, tx_done đều 1<br>IER = 0x2: irq = 0<br>IER = 0x1 (tx_done = 1): irq = 1 |
| H6.07 | PASS | 3330 | 0 | 0.18 | irq = 1 trước soft_rst<br>STAT sau soft_rst: đọc 0x00000000, kỳ vọng 0x00000001<br>BAUD sau soft_rst: đọc 0x00000000, kỳ vọng 0x0000900d<br>tx = 1 sau soft_rst<br>H6.07 TX sau soft_rst: tx_done không lên 1 trong thời hạn<br>H6.07 TX sau soft_rst: không thu được khung trên tx trong thời hạn |
| H6.08 | PASS | 3308 | 0 | 2.48 | tx = 1 trong 2 chu kỳ sau soft_rst<br>STAT ngay sau soft_rst khi TX, RX bận: đọc 0x00000000, kỳ vọng 0x00000001<br>STAT sau khi hai đường nghỉ: đọc 0x00000000, kỳ vọng 0x00000001<br>H6.08 TX sau soft_rst: tx_done không lên 1 trong thời hạn<br>H6.08 TX sau soft_rst: không thu được khung trên tx trong thời hạn<br>H6.08 RX sau soft_rst: rx_done không lên 1 trong thời hạn |

### G7: song công 1 000 ký tự (spec 1, 6)

| Test | Kết quả | checks | errors | Mô phỏng (ms) | Nội dung kiểm |
|---|---|---|---|---|---|
| H7.01 | PASS | 201860 | 0 | 142.93 | H7.01 đợt 0 8E1 RX 0: rx_done không lên 1 trong thời hạn<br>H7.01 đợt 0 8E1 RX 0: rx_done = 0 khi đọc khung<br>H7.01 đợt 0 8E1 RX 0: RXDATA: đọc 0x00000000, kỳ vọng 0x000000c8<br>H7.01 đợt 0 8E1 TX 0: tx_done không lên 1 trong thời hạn<br>H7.01 đợt 0 8E1 TX 0: không thu được khung trên tx trong thời hạn |
| H7.02 | PASS | 219275 | 0 | 345.43 | H7.02 57600 đợt 0 7E2 RX 0: rx_done không lên 1 trong thời hạn<br>H7.02 57600 đợt 0 7E2 RX 0: rx_done = 0 khi đọc khung<br>H7.02 57600 đợt 0 7E2 RX 0: RXDATA: đọc 0x00000000, kỳ vọng 0x0000001d<br>H7.02 57600 đợt 0 7E2 TX 0: tx_done không lên 1 trong thời hạn<br>H7.02 57600 đợt 0 7E2 TX 0: không thu được khung trên tx trong thời hạn |
| H7.03 | PASS | 221003 | 0 | 951.03 | H7.03 38400 đợt 0 8N2 RX 0: rx_done không lên 1 trong thời hạn<br>H7.03 38400 đợt 0 8N2 RX 0: rx_done = 0 khi đọc khung<br>H7.03 38400 đợt 0 8N2 RX 0: RXDATA: đọc 0x00000000, kỳ vọng 0x0000006a<br>H7.03 38400 đợt 0 8N2 TX 0: tx_done không lên 1 trong thời hạn<br>H7.03 38400 đợt 0 8N2 TX 0: không thu được khung trên tx trong thời hạn |
| H7.04 | PASS | 190478 | 0 | 134.28 | H7.04 đợt 0 7E2 RX 0: rx_done không lên 1 trong thời hạn<br>H7.04 đợt 0 7E2 RX 0: rx_done = 0 khi đọc khung<br>H7.04 đợt 0 7E2 RX 0: RXDATA: đọc 0x00000000, kỳ vọng 0x0000001d<br>H7.04 đợt 0 7E2 TX 0: tx_done không lên 1 trong thời hạn<br>H7.04 đợt 0 7E2 TX 0: không thu được khung trên tx trong thời hạn<br>H7.04 đợt 0 7E2 RX 32: frame_err = 0, kỳ vọng 1 |

## 5. Input / output quan sát tại cổng DUT

Ghi bằng một module phụ chỉ đọc 16 cổng của DUT trong lúc test chạy (seed 1, RTL commit `2fb7215`). Mã test H không bị giải mã; `checks` và `errors` của lần chạy này trùng CSV ở mục 1.

- **Input:** lệnh APB, `presetn`, khung trên `rx`, `cts_n`. **Output:** `prdata`, `pslverr`, khung trên `tx`, `rts_n`, `irq`.
- **Expected output:** test không in giá trị kỳ vọng khi đạt. Test PASS nghĩa là các phép kiểm của nó chấp nhận output; không biết phép kiểm nào phủ dòng nào. Giá trị kỳ vọng chỉ thấy ở dòng `ERR` (test FAIL, và các mẫu ở mục 4).
- Khung `rx`/`tx` được giải từ dạng sóng theo `CFG`, `BAUD` đang đặt. Khi test đổi cấu hình, reset giữa khung hoặc tiêm nhiễu, kết quả giải có thể không đúng ý test. δ chỉ hiện trong bảng khi |δ| ≥ 0,3 %.
- `×N` là N lệnh liên tiếp giống hệt nhau. Mỗi test chỉ trích 14 dòng đầu cùng khung `rx`, `tx` đầu tiên.
- Thời điểm của lệnh APB là sườn clock lấy mẫu. Dòng `rts_n`/`irq` cùng thời điểm là thay đổi ngay sau sườn đó; tại sườn lấy mẫu tín hiệu còn giá trị cũ.

### Quy tắc output mà khung của thầy kiểm ở mọi test (`tb/checker.sv`, không mã hoá)

| Assertion | Expected |
|---|---|
| `ap_pready_const` | `pready = 1` ở mọi chu kỳ |
| `ap_pslverr_only_access` | `pslverr = 1` chỉ khi `psel & penable` |
| `ap_pslverr_zero_in_reset` | `presetn = 0` thì `pslverr = 0` |
| `ap_prdata_known` | pha truy cập: `prdata` không có X |
| `ap_reset_outputs` | sườn lên `presetn`: `tx = 1`, `rts_n = 1`, `irq = 0` |
| `ap_rts_eq` | khi đọc STAT (trừ 2 chu kỳ sau `soft_rst`): `rts_n = rx_dis \| rx_done` của `prdata` |

### H1.01 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 9 (BAUD 2, CFG 2, TXDATA 2, CTRL 2, IER 1) |
| Input: đọc APB | 1096 (STAT 1089, RXDATA 2, BAUD 1, CFG 1, IER 1, TXDATA 1, CTRL 1) |
| Input: reset | `presetn` xuống thêm 1 lần; `soft_rst` 0 lần |
| Input: `rx` | 2 khung (2 cấu hình: 8N1@9600, 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: ff 5a |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 2 khung (2 cấu hình: 8N1@9600, 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: fc a5 |
| Output: `rts_n`, `irq` | đổi 5, 2 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi IER = 0x00000007, pstrb=1111 | pslverr=0 |
| 380 | rx: khung 8N1@9600 data 0xff |  |
| 420 |  | irq = 1 |
| 460 | ghi TXDATA = 0x0000003c, pstrb=1111 | pslverr=0 |
| 540 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 580 |  | irq = 0 |
| 580 |  | tx: khung 8N1@9600 data 0xfc |
| 469130 | presetn = 0 |  |
| 469130 |  | rts_n = 1 |
| 469280 | presetn = 1 |  |

### H1.02 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 16 (TXDATA 4, CFG 4, BAUD 4, IER 4) |
| Input: đọc APB | 28 (TXDATA 4, RXDATA 4, CFG 4, CTRL 4, STAT 4, BAUD 4, IER 4) |
| Input: reset | `presetn` xuống thêm 4 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 9, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0xadd70414, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x4702d764, pstrb=1111 | pslverr=0 |
| 300 |  | rts_n = 1 |
| 380 | ghi BAUD = 0x6658391b, pstrb=1111 | pslverr=0 |
| 460 | ghi IER = 0xc50d11f8, pstrb=1111 | pslverr=0 |
| 535 | presetn = 0 |  |
| 720 | presetn = 1 |  |
| 740 |  | rts_n = 0 |
| 820 | đọc TXDATA | prdata=0x00000000, pslverr=0 |
| 900 | đọc RXDATA | prdata=0x00000000, pslverr=0 |
| 980 | đọc CFG | prdata=0x00000000, pslverr=0 |
| 1060 | đọc CTRL | prdata=0x00000000, pslverr=0 |

### H1.03 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 128 (TXDATA 32, CFG 32, IER 32, BAUD 32) |
| Input: đọc APB | 128 (TXDATA 32, CFG 32, IER 32, BAUD 32) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 3, 2 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0x00000001, pstrb=1111 | pslverr=0 |
| 300 | đọc TXDATA | prdata=0x00000001, pslverr=0 |
| 380 | ghi TXDATA = 0x00000002, pstrb=1111 | pslverr=0 |
| 460 | đọc TXDATA | prdata=0x00000002, pslverr=0 |
| 540 | ghi TXDATA = 0x00000004, pstrb=1111 | pslverr=0 |
| 620 | đọc TXDATA | prdata=0x00000004, pslverr=0 |
| 700 | ghi TXDATA = 0x00000008, pstrb=1111 | pslverr=0 |
| 780 | đọc TXDATA | prdata=0x00000008, pslverr=0 |
| 860 | ghi TXDATA = 0x00000010, pstrb=1111 | pslverr=0 |
| 940 | đọc TXDATA | prdata=0x00000010, pslverr=0 |
| 1020 | ghi TXDATA = 0x00000020, pstrb=1111 | pslverr=0 |
| 1100 | đọc TXDATA | prdata=0x00000020, pslverr=0 |

### H1.04 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 200 (TXDATA 57, IER 54, BAUD 49, CFG 40) |
| Input: đọc APB | 200 (TXDATA 57, IER 54, BAUD 49, CFG 40) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 12, 14 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0x4702d764, pstrb=1011 | pslverr=0 |
| 300 | đọc TXDATA | prdata=0x00000064, pslverr=0 |
| 380 | ghi TXDATA = 0x687331b3, pstrb=1001 | pslverr=0 |
| 460 | đọc TXDATA | prdata=0x000000b3, pslverr=0 |
| 540 | ghi TXDATA = 0x0564b413, pstrb=0011 | pslverr=0 |
| 620 | đọc TXDATA | prdata=0x00000013, pslverr=0 |
| 700 | ghi BAUD = 0x963ef2de, pstrb=1110 | pslverr=0 |
| 780 | đọc BAUD | prdata=0x0000f20d, pslverr=0 |
| 860 | ghi IER = 0x0cba006f, pstrb=0100 | pslverr=0 |
| 940 | đọc IER | prdata=0x00000000, pslverr=0 |
| 1020 | ghi BAUD = 0x2a7dd19e, pstrb=1100 | pslverr=0 |
| 1100 | đọc BAUD | prdata=0x0000f20d, pslverr=0 |

### H1.05 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 21 (BAUD 21) |
| Input: đọc APB | 21 (BAUD 21) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000000d, pstrb=1111 | pslverr=0 |
| 300 | đọc BAUD | prdata=0x0000000d, pslverr=0 |
| 380 | ghi BAUD = 0x0000100d, pstrb=1111 | pslverr=0 |
| 460 | đọc BAUD | prdata=0x0000100d, pslverr=0 |
| 540 | ghi BAUD = 0x0000200d, pstrb=1111 | pslverr=0 |
| 620 | đọc BAUD | prdata=0x0000200d, pslverr=0 |
| 700 | ghi BAUD = 0x0000300d, pstrb=1111 | pslverr=0 |
| 780 | đọc BAUD | prdata=0x0000300d, pslverr=0 |
| 860 | ghi BAUD = 0x0000400d, pstrb=1111 | pslverr=0 |
| 940 | đọc BAUD | prdata=0x0000400d, pslverr=0 |
| 1020 | ghi BAUD = 0x0000500d, pstrb=1111 | pslverr=0 |
| 1100 | đọc BAUD | prdata=0x0000500d, pslverr=0 |

### H1.06 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 7 (CTRL 4, BAUD 1, CFG 1, TXDATA 1) |
| Input: đọc APB | 1089 (STAT 1085, CTRL 4) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 1 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 5a |
| Output: `rts_n`, `irq` | đổi 3, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi CTRL = 0xfffffefe, pstrb=1111 | pslverr=0 |
| 460 | đọc CTRL | prdata=0x00000000, pslverr=0 |
| 540 | ghi TXDATA = 0x0000005a, pstrb=1111 | pslverr=0 |
| 620 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 660 |  | tx: khung 8N1@115200 data 0x5a |
| 700 | đọc CTRL | prdata=0x00000000, pslverr=0 |
| 780 | đọc STAT ×1084 | prdata=0x00000000, pslverr=0 |
| 87500 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 87580 | ghi CTRL = 0xffffffff, pstrb=0000 | pslverr=0 |
| 87660 | đọc CTRL | prdata=0x00000000, pslverr=0 |

### H1.07 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 51 (BAUD 15, TXDATA 12, CFG 12, IER 12) |
| Input: đọc APB | 50 (BAUD 14, TXDATA 12, CFG 12, IER 12) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 3, 2 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0xadd70414, pstrb=0001 | pslverr=0 |
| 300 | đọc TXDATA | prdata=0x00000014, pslverr=0 |
| 380 | ghi TXDATA = 0x4702d764, pstrb=0001 | pslverr=0 |
| 460 | đọc TXDATA | prdata=0x00000064, pslverr=0 |
| 540 | ghi TXDATA = 0x66583e1b, pstrb=0001 | pslverr=0 |
| 620 | đọc TXDATA | prdata=0x0000001b, pslverr=0 |
| 700 | ghi TXDATA = 0xc50d11f8, pstrb=0010 | pslverr=0 |
| 780 | đọc TXDATA | prdata=0x0000001b, pslverr=0 |
| 860 | ghi TXDATA = 0x687331b3, pstrb=0010 | pslverr=0 |
| 940 | đọc TXDATA | prdata=0x0000001b, pslverr=0 |
| 1020 | ghi TXDATA = 0xe0bae1f9, pstrb=0010 | pslverr=0 |
| 1100 | đọc TXDATA | prdata=0x0000001b, pslverr=0 |

### H1.08 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 100 (TXDATA 25, CFG 25, BAUD 25, IER 25) |
| Input: đọc APB | 100 (TXDATA 25, CFG 25, BAUD 25, IER 25) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 6, 7 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0xadd70414, pstrb=0100 | pslverr=0 |
| 300 | đọc TXDATA | prdata=0x00000000, pslverr=0 |
| 380 | ghi CFG = 0x66583e1b, pstrb=1000 | pslverr=0 |
| 460 | đọc CFG | prdata=0x00000000, pslverr=0 |
| 540 | ghi BAUD = 0x687331b3, pstrb=1001 | pslverr=0 |
| 620 | đọc BAUD | prdata=0x000090b3, pslverr=0 |
| 700 | ghi IER = 0x6f507f18, pstrb=0011 | pslverr=0 |
| 780 | đọc IER | prdata=0x00000000, pslverr=0 |
| 860 | ghi TXDATA = 0x8d4bddb3, pstrb=0110 | pslverr=0 |
| 940 | đọc TXDATA | prdata=0x00000000, pslverr=0 |
| 1020 | ghi CFG = 0x963ef2de, pstrb=1110 | pslverr=0 |
| 1100 | đọc CFG | prdata=0x00000000, pslverr=0 |

### H1.09 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 60 (TXDATA 17, BAUD 17, IER 16, CFG 10) |
| Input: đọc APB | 60 (TXDATA 17, BAUD 17, IER 16, CFG 10) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 6, 11 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0x4702d764, pstrb=1111 | pslverr=0 |
| 300 | đọc TXDATA | prdata=0x00000064, pslverr=0 |
| 380 | ghi IER = 0xc50d11f8, pstrb=1111 | pslverr=0 |
| 460 | đọc IER | prdata=0x00000000, pslverr=0 |
| 540 | ghi IER = 0xe0bae1f9, pstrb=1111 | pslverr=0 |
| 580 |  | irq = 1 |
| 620 | đọc IER | prdata=0x00000001, pslverr=0 |
| 700 | ghi TXDATA = 0x0564b413, pstrb=1111 | pslverr=0 |
| 780 | đọc TXDATA | prdata=0x00000013, pslverr=0 |
| 860 | ghi IER = 0xb398b096, pstrb=1111 | pslverr=0 |
| 900 |  | irq = 0 |
| 940 | đọc IER | prdata=0x00000006, pslverr=0 |

### H1.10 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 4 (TXDATA 1, CFG 1, BAUD 1, IER 1) |
| Input: đọc APB | 28 (TXDATA 4, RXDATA 4, CFG 4, CTRL 4, STAT 4, BAUD 4, IER 4) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0x0000005a, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000033, pstrb=1111 | pslverr=0 |
| 380 | ghi BAUD = 0x00008145, pstrb=1111 | pslverr=0 |
| 460 | ghi IER = 0x00000006, pstrb=1111 | pslverr=0 |
| 540 | đọc TXDATA | prdata=0x0000005a, pslverr=0 |
| 620 | đọc RXDATA | prdata=0x00000000, pslverr=0 |
| 700 | đọc CFG | prdata=0x00000033, pslverr=0 |
| 780 | đọc CTRL | prdata=0x00000000, pslverr=0 |
| 860 | đọc STAT | prdata=0x00000011, pslverr=0 |
| 940 | đọc BAUD | prdata=0x00008145, pslverr=0 |
| 1020 | đọc IER | prdata=0x00000006, pslverr=0 |
| 1140 | đọc TXDATA | prdata=0x0000005a, pslverr=0 |

### H1.11 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 6 (CFG 4, BAUD 2) |
| Input: đọc APB | 16 (STAT 14, RXDATA 2) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 3 khung (2 cấu hình: 8E1@115200, 8N1@115200); δ đo được +0.0 … +0.0 %; parity sai 1, stop bit = 0: 0; data đầu: 5a 11 22 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 7, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8E1@115200 data 0x5a, parity sai |  |
| 91580 |  | rts_n = 1 |
| 95900 | đọc STAT ×6 | prdata=0x00000007, pslverr=0 |
| 96380 | đọc RXDATA | prdata=0x0000005a, pslverr=0 |
| 96380 |  | rts_n = 0 |
| 96460 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 96540 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 96620 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 96620 | rx: khung 8N1@115200 data 0x11 |  |
| 179220 |  | rts_n = 1 |

### H1.12 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 16 (BAUD 8, CFG 8) |
| Input: đọc APB | 24 (STAT 16, RXDATA 8) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 8 khung (8 cấu hình: 5N1@115200, 5E1@115200, 6N1@115200, 6E1@115200, 7N1@115200, 7E1@115200, 8N1@115200, 8E1@115200); δ đo được -0.0 … +0.0 %; data đầu: 1f 1f 3f 3f 7f 7f ff ff |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 17, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000010, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@115200 data 0x1f |  |
| 56860 |  | rts_n = 1 |
| 69860 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 69940 | đọc RXDATA | prdata=0x0000001f, pslverr=0 |
| 69940 |  | rts_n = 0 |
| 70020 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 70100 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 70180 | ghi CFG = 0x00000018, pstrb=1111 | pslverr=0 |
| 70180 | rx: khung 5E1@115200 data 0x1f |  |
| 135420 |  | rts_n = 1 |

### H2.01 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 68 (địa chỉ khác 64, TXDATA 1, CFG 1, BAUD 1, IER 1) |
| Input: đọc APB | 69 (địa chỉ khác 64, TXDATA 1, CFG 1, CTRL 1, BAUD 1, IER 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 128 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 2, 1 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi TXDATA = 0x000000a5, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000004b, pstrb=1111 | pslverr=0 |
| 300 |  | rts_n = 1 |
| 380 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 460 | ghi IER = 0x00000003, pstrb=1111 | pslverr=0 |
| 500 |  | irq = 1 |
| 540 | đọc 0x414 | prdata=0x00000000, pslverr=1 |
| 620 | ghi 0x414 = 0x4702d764, pstrb=1011 | pslverr=1 |
| 700 | đọc 0x1f8 | prdata=0x00000000, pslverr=1 |
| 780 | ghi 0x1f8 = 0x687331b3, pstrb=1001 | pslverr=1 |
| 860 | đọc 0xf18 | prdata=0x00000000, pslverr=1 |
| 940 | ghi 0xf18 = 0x0564b413, pstrb=0011 | pslverr=1 |

### H2.02 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 24 (RXDATA 11, STAT 11, BAUD 1, CFG 1) |
| Input: đọc APB | 3 (STAT 2, RXDATA 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1 khung (1 cấu hình: 8O1@115200); δ đo được +0.0 … +0.0 %; parity sai 1, stop bit = 0: 0; data đầu: 96 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 22 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 3, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi RXDATA = 0xadd70414, pstrb=0100 | pslverr=1 |
| 300 | ghi STAT = 0x66583e1b, pstrb=1000 | pslverr=1 |
| 380 | ghi RXDATA = 0x687331b3, pstrb=1001 | pslverr=1 |
| 460 | ghi STAT = 0x6f507f18, pstrb=0011 | pslverr=1 |
| 540 | ghi RXDATA = 0x8d4bddb3, pstrb=0110 | pslverr=1 |
| 620 | ghi STAT = 0x963ef2de, pstrb=1110 | pslverr=1 |
| 700 | ghi RXDATA = 0xd3540e7f, pstrb=1111 | pslverr=1 |
| 780 | ghi STAT = 0x4bf48704, pstrb=1110 | pslverr=1 |
| 860 | ghi RXDATA = 0x2a7dd19e, pstrb=1100 | pslverr=1 |
| 940 | ghi STAT = 0x7c2137bc, pstrb=1111 | pslverr=1 |
| 1020 | ghi RXDATA = 0x82f8c370, pstrb=0000 | pslverr=1 |
| 1100 | ghi STAT = 0xe1c5b84e, pstrb=1111 | pslverr=1 |
| 1900 | rx: khung 8O1@115200 data 0x96, parity sai |  |

### H2.03 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 10 (TXDATA 7, BAUD 1, CFG 1, CTRL 1) |
| Input: đọc APB | 13017 (STAT 13011, TXDATA 6) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 2 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: 3c |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x0000003c, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@9600 data 0x3c |
| 540 | đọc STAT | prdata=0x00000000, pslverr=0 |
| 620 | ghi TXDATA = 0xffffff11, pstrb=0001 | pslverr=1 |
| 700 | đọc TXDATA | prdata=0x0000003c, pslverr=0 |
| 780 | ghi TXDATA = 0xffffff11, pstrb=1110 | pslverr=0 |
| 860 | đọc TXDATA | prdata=0x0000003c, pslverr=0 |
| 940 | ghi TXDATA = 0xffffff11, pstrb=0000 | pslverr=0 |
| 1020 | đọc TXDATA | prdata=0x0000003c, pslverr=0 |

### H2.04 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 11 (CTRL 7, TXDATA 2, BAUD 1, CFG 1) |
| Input: đọc APB | 26037 (STAT 26037) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 1 lệnh |
| Output: `tx` | 2 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: c3 3c |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x000000c3, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@9600 data 0xc3 |
| 540 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=1 |
| 620 | ghi CTRL = 0x00000001, pstrb=1110 | pslverr=0 |
| 700 | ghi CTRL = 0x00000000, pstrb=1111 | pslverr=0 |
| 780 | ghi CTRL = 0x00000001, pstrb=0000 | pslverr=0 |
| 860 | ghi CTRL = 0x00000002, pstrb=1111 | pslverr=0 |
| 940 | đọc STAT ×13015 | prdata=0x00000000, pslverr=0 |
| 1042140 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H2.05 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 7 (CFG 4, BAUD 1, TXDATA 1, CTRL 1) |
| Input: đọc APB | 13020 (STAT 13017, CFG 3) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 1 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: 69 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000069, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@9600 data 0x69 |
| 540 | ghi CFG = 0x0000007f, pstrb=0001 | pslverr=1 |
| 620 | đọc CFG | prdata=0x00000003, pslverr=0 |
| 700 | ghi CFG = 0xffffff7f, pstrb=1110 | pslverr=0 |
| 780 | đọc CFG | prdata=0x00000003, pslverr=0 |
| 860 | đọc STAT ×13016 | prdata=0x00000000, pslverr=0 |
| 1042140 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 1042220 | ghi CFG = 0x0000001f, pstrb=0001 | pslverr=0 |

### H2.06 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 5 (CFG 4, BAUD 1) |
| Input: đọc APB | 5 (STAT 2, CFG 2, RXDATA 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: 96 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 1 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 3, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@9600 data 0x96 |  |
| 364980 | đọc STAT | prdata=0x00000009, pslverr=0 |
| 365060 | ghi CFG = 0x0000007f, pstrb=0001 | pslverr=1 |
| 365140 | đọc CFG | prdata=0x00000003, pslverr=0 |
| 365220 | ghi CFG = 0xffffff7f, pstrb=1110 | pslverr=0 |
| 989980 |  | rts_n = 1 |
| 1146220 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 1146300 | đọc RXDATA | prdata=0x00000096, pslverr=0 |
| 1146300 |  | rts_n = 0 |
| 1146380 | ghi CFG = 0x0000001f, pstrb=0001 | pslverr=0 |

### H2.07 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 10 (BAUD 6, CFG 2, TXDATA 1, CTRL 1) |
| Input: đọc APB | 13021 (STAT 13017, BAUD 2, CFG 1, RXDATA 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được -0.0 … -0.0 %; data đầu: a5 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 3 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: 5a |
| Output: `rts_n`, `irq` | đổi 3, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x0000005a, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@9600 data 0x5a |
| 540 | ghi BAUD = 0x00008145, pstrb=0001 | pslverr=1 |
| 620 | ghi BAUD = 0x00008145, pstrb=0010 | pslverr=1 |
| 700 | ghi BAUD = 0xffff8145, pstrb=1100 | pslverr=0 |
| 780 | ghi CFG = 0xffffffff, pstrb=1110 | pslverr=0 |
| 860 | đọc BAUD | prdata=0x0000c0a2, pslverr=0 |
| 940 | đọc CFG | prdata=0x00000003, pslverr=0 |
| 1020 | đọc STAT ×13014 | prdata=0x00000000, pslverr=0 |
| 1042140 | rx: khung 8N1@9600 data 0xa5 |  |

### H2.08 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 8 (BAUD 8) |
| Input: đọc APB | 4 (BAUD 4) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 2 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00000001, pstrb=1111 | pslverr=0 |
| 300 | ghi BAUD = 0x00000000, pstrb=0001 | pslverr=1 |
| 380 | đọc BAUD | prdata=0x00000001, pslverr=0 |
| 460 | ghi BAUD = 0x00000f00, pstrb=1111 | pslverr=0 |
| 540 | ghi BAUD = 0x00000000, pstrb=0010 | pslverr=1 |
| 620 | đọc BAUD | prdata=0x00000f00, pslverr=0 |
| 700 | ghi BAUD = 0x00000f0d, pstrb=1111 | pslverr=0 |
| 780 | ghi BAUD = 0x00000000, pstrb=0010 | pslverr=0 |
| 860 | đọc BAUD | prdata=0x0000000d, pslverr=0 |
| 940 | ghi BAUD = 0x00005000, pstrb=0010 | pslverr=0 |
| 1020 | đọc BAUD | prdata=0x0000500d, pslverr=0 |
| 1100 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |

### H2.09 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 12 (BAUD 3, CFG 2, TXDATA 2, CTRL 2, IER 1, địa chỉ khác 1, STAT 1) |
| Input: đọc APB | 13032 (STAT 13002, TXDATA 6, CFG 6, CTRL 6, BAUD 6, IER 6) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 7 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: 77 |
| Output: `rts_n`, `irq` | đổi 1, 3 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000077, pstrb=1111 | pslverr=0 |
| 460 | ghi IER = 0x00000005, pstrb=1111 | pslverr=0 |
| 500 |  | irq = 1 |
| 540 | ghi 0x01c = 0xffffffff, pstrb=1111 | pslverr=1 |
| 620 | đọc TXDATA | prdata=0x00000077, pslverr=0 |
| 700 | đọc CFG | prdata=0x00000003, pslverr=0 |
| 780 | đọc CTRL | prdata=0x00000000, pslverr=0 |
| 860 | đọc BAUD | prdata=0x0000c0a2, pslverr=0 |
| 940 | đọc IER | prdata=0x00000005, pslverr=0 |
| 1020 | ghi STAT = 0xffffffff, pstrb=1111 | pslverr=1 |
| 2020 |  | tx: khung 8N1@9600 data 0x77 |

### H2.10 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 12 (CTRL 6, BAUD 2, CFG 2, TXDATA 1, IER 1) |
| Input: đọc APB | 8 (STAT 4, BAUD 2, RXDATA 1, IER 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 5 lần |
| Input: `rx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được -0.0 … -0.0 %; data đầu: c3 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được -0.1 … -0.1 %; data đầu: fe |
| Output: `rts_n`, `irq` | đổi 11, 2 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 220 |  | rts_n = 1 |
| 300 |  | rts_n = 0 |
| 380 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 460 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 540 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 620 | ghi TXDATA = 0x0000003c, pstrb=1111 | pslverr=0 |
| 700 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 740 |  | tx: khung 8N1@9600 data 0xfe |
| 209140 | ghi CTRL = 0x00000101, pstrb=1111 | pslverr=0 |
| 209140 |  | rts_n = 1 |
| 209220 |  | rts_n = 0 |
| 1251220 | rx: khung 8N1@9600 data 0xc3 |  |

### H3.01 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 5640 (STAT 5640) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@2400, 5N2@2400, 5O1@2400, 5O2@2400, 5E1@2400, 5E2@2400, 6N1@2400, 6N2@2400, …); δ đo được -0.0 … -0.0 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000128b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@2400 data 0x15 |
| 540 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 2923740 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 2923820 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 2923900 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 2923940 |  | tx: khung 5N1@2400 data 0x14 |
| 2923980 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 5847180 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.02 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 5640 (STAT 5640) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@4800, 5N2@4800, 5O1@4800, 5O2@4800, 5E1@4800, 5E2@4800, 6N1@4800, 6N2@4800, …); δ đo được +0.0 … +0.0 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00008145, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@4800 data 0x15 |
| 540 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 1465500 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 1465580 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 1465660 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 1465700 |  | tx: khung 5N1@4800 data 0x14 |
| 1465740 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 2930700 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.03 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 5640 (STAT 5640) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@9600, 5N2@9600, 5O1@9600, 5O2@9600, 5E1@9600, 5E2@9600, 6N1@9600, 6N2@9600, …); δ đo được +0.0 … +0.0 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@9600 data 0x15 |
| 540 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 735260 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 735340 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 735420 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 735460 |  | tx: khung 5N1@9600 data 0x14 |
| 735500 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 1470220 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.04 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 5601 (STAT 5601) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@19200, 5N2@19200, 5O1@19200, 5O2@19200, 5E1@19200, 5E2@19200, 6N1@19200, 6N2@19200, …); δ đo được +0.0 … +0.0 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00006051, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@19200 data 0x15 |
| 540 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 370140 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 370220 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 370300 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 370340 |  | tx: khung 5N1@19200 data 0x14 |
| 370380 | đọc STAT ×56 | prdata=0x00000000, pslverr=0 |
| 739980 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.05 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 5493 (STAT 5493) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@38400, 5N2@38400, 5O1@38400, 5O2@38400, 5E1@38400, 5E2@38400, 6N1@38400, 6N2@38400, …); δ đo được +0.0 … +0.0 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@38400 data 0x15 |
| 540 | đọc STAT ×55 | prdata=0x00000000, pslverr=0 |
| 185340 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 185420 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 185500 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 185540 |  | tx: khung 5N1@38400 data 0x14 |
| 185580 | đọc STAT ×55 | prdata=0x00000000, pslverr=0 |
| 370380 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.06 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 5406 (STAT 5406) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@57600, 5N2@57600, 5O1@57600, 5O2@57600, 5E1@57600, 5E2@57600, 6N1@57600, 6N2@57600, …); δ đo được +0.0 … +0.0 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000201b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@57600 data 0x15 |
| 540 | đọc STAT ×54 | prdata=0x00000000, pslverr=0 |
| 123660 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 123740 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 123820 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 123860 |  | tx: khung 5N1@57600 data 0x14 |
| 123900 | đọc STAT ×54 | prdata=0x00000000, pslverr=0 |
| 247020 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.07 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 5145 (STAT 5145) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@115200, 5N2@115200, 5O1@115200, 5O2@115200, 5E1@115200, 5E2@115200, 6N1@115200, 6N2@115200, …); δ đo được +0.0 … +0.0 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@115200 data 0x15 |
| 540 | đọc STAT ×51 | prdata=0x00000000, pslverr=0 |
| 61740 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 61820 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 61900 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 61940 |  | tx: khung 5N1@115200 data 0x14 |
| 61980 | đọc STAT ×51 | prdata=0x00000000, pslverr=0 |
| 123180 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.08 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (TXDATA 18, CTRL 18, BAUD 6, CFG 6) |
| Input: đọc APB | 16623 (STAT 16623) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 18 khung (6 cấu hình: 5N1@115200, 5N2@115200, 6N1@115200, 6N2@115200, 7N1@115200, 7N2@115200); δ đo được +0.0 … +0.0 %; data đầu: 1f 0a 15 1f 0a 15 3f 15 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x0000005f, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@115200 data 0x1f |
| 540 | đọc STAT ×760 | prdata=0x00000000, pslverr=0 |
| 61340 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 61420 | ghi TXDATA = 0x0000000a, pstrb=1111 | pslverr=0 |
| 61500 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 61540 |  | tx: khung 5N1@115200 data 0x0a |
| 61580 | đọc STAT ×760 | prdata=0x00000000, pslverr=0 |
| 122380 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.09 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 64 (TXDATA 24, CTRL 24, BAUD 8, CFG 8) |
| Input: đọc APB | 24768 (STAT 24768) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 24 khung (8 cấu hình: 5O1@115200, 5E1@115200, 6O1@115200, 6E1@115200, 7O1@115200, 7E1@115200, 8O1@115200, 8E1@115200); δ đo được +0.0 … +0.0 %; data đầu: 14 04 1b 18 13 19 18 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000008, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5O1@115200 data 0x14 |
| 540 | đọc STAT ×868 | prdata=0x00000000, pslverr=0 |
| 69980 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 70060 | ghi TXDATA = 0x00000064, pstrb=1111 | pslverr=0 |
| 70140 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 70180 |  | tx: khung 5O1@115200 data 0x04 |
| 70220 | đọc STAT ×868 | prdata=0x00000000, pslverr=0 |
| 139660 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.10 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 16 (BAUD 4, CFG 4, TXDATA 4, CTRL 4) |
| Input: đọc APB | 6298 (STAT 6298) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 4 khung (4 cấu hình: 8N1@115200, 5N1@115200, 8E1@115200, 8N1@38400); δ đo được +0.0 … +0.0 %; data đầu: 55 15 55 55 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@115200 data 0x55 |
| 540 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 87340 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 87420 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 87500 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 87580 | ghi TXDATA = 0x00000015, pstrb=1111 | pslverr=0 |
| 87660 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 87700 |  | tx: khung 5N1@115200 data 0x15 |

### H3.11 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 16 (BAUD 4, CFG 4, TXDATA 4, CTRL 4) |
| Input: đọc APB | 6949 (STAT 6949) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 4 khung (4 cấu hình: 8N2@115200, 5N2@115200, 8O2@115200, 8N2@38400); δ đo được +0.0 … +0.0 %; data đầu: 55 15 55 55 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000007, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N2@115200 data 0x55 |
| 540 | đọc STAT ×1194 | prdata=0x00000000, pslverr=0 |
| 96060 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 96140 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 96220 | ghi CFG = 0x00000004, pstrb=1111 | pslverr=0 |
| 96300 | ghi TXDATA = 0x00000015, pstrb=1111 | pslverr=0 |
| 96380 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 96420 |  | tx: khung 5N2@115200 data 0x15 |

### H3.12 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 8 (TXDATA 3, CTRL 3, BAUD 1, CFG 1) |
| Input: đọc APB | 3261 (STAT 3261) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 6 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 3 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 14 64 1b |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | cts_n = 1 |  |
| 380 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 460 | cts_n = 0 |  |
| 540 | đọc STAT | prdata=0x00000000, pslverr=0 |
| 580 |  | tx: khung 8N1@115200 data 0x14 |
| 620 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 87420 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 87420 | cts_n = 1 |  |
| 87500 | ghi TXDATA = 0x00000064, pstrb=1111 | pslverr=0 |

### H3.13 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 10 (BAUD 3, CFG 3, TXDATA 3, CTRL 1) |
| Input: đọc APB | 1098 (STAT 1088, TXDATA 2, CFG 2, CTRL 2, BAUD 2, IER 2) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 2 lần |
| Output: `pslverr = 1` | 3 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 3c |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | cts_n = 1 |  |
| 380 | ghi TXDATA = 0x0000003c, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 20540 | đọc STAT | prdata=0x00000000, pslverr=0 |
| 20620 | ghi TXDATA = 0x00000011, pstrb=0001 | pslverr=1 |
| 20700 | ghi CFG = 0x0000007f, pstrb=0001 | pslverr=1 |
| 20780 | ghi BAUD = 0x00008145, pstrb=0001 | pslverr=1 |
| 20860 | đọc TXDATA | prdata=0x0000003c, pslverr=0 |
| 20940 | đọc CFG | prdata=0x00000003, pslverr=0 |
| 21020 | đọc CTRL | prdata=0x00000000, pslverr=0 |
| 41300 |  | tx: khung 8N1@115200 data 0x3c |

### H3.14 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 8 (TXDATA 3, CTRL 3, BAUD 1, CFG 1) |
| Input: đọc APB | 1901 (STAT 1901) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 5 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 3 khung (1 cấu hình: 8N2@115200); δ đo được +0.0 … +0.0 %; data đầu: 14 1b b3 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000007, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N2@115200 data 0x14 |
| 4840 | cts_n = 1 |  |
| 4940 | đọc STAT ×1139 | prdata=0x00000000, pslverr=0 |
| 96060 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 96060 | cts_n = 0 |  |
| 96140 | ghi TXDATA = 0x0000001b, pstrb=1111 | pslverr=0 |
| 96220 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 96260 |  | tx: khung 8N2@115200 data 0x1b |

### H3.15 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 13 (TXDATA 4, CTRL 4, BAUD 2, CFG 2, IER 1) |
| Input: đọc APB | 1089 (STAT 1089) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 5a |
| Output: `rts_n`, `irq` | đổi 1, 3 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000023, pstrb=1111 | pslverr=0 |
| 380 | ghi IER = 0x00000001, pstrb=1111 | pslverr=0 |
| 420 |  | irq = 1 |
| 580 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 660 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 740 | đọc STAT | prdata=0x00000011, pslverr=0 |
| 860 | ghi TXDATA = 0x00000064, pstrb=1111 | pslverr=0 |
| 940 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 1020 | đọc STAT | prdata=0x00000011, pslverr=0 |
| 1140 | ghi TXDATA = 0x0000001b, pstrb=1111 | pslverr=0 |
| 1220 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 175300 |  | tx: khung 8N1@115200 data 0x5a |

### H3.16 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 7 (CFG 2, TXDATA 2, CTRL 2, BAUD 1) |
| Input: đọc APB | 20181 (STAT 20180, CFG 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 1 lệnh |
| Output: `tx` | 2 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: 3c c3 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x0000003c, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@9600 data 0x3c |
| 469340 | ghi CFG = 0x00000020, pstrb=0001 | pslverr=1 |
| 469420 | đọc CFG | prdata=0x00000003, pslverr=0 |
| 469500 | đọc STAT ×7158 | prdata=0x00000000, pslverr=0 |
| 1042140 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 1042220 | ghi TXDATA = 0x000000c3, pstrb=1111 | pslverr=0 |
| 1042300 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 1042340 |  | tx: khung 8N1@9600 data 0xc3 |

### H3.17 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 42 (TXDATA 20, CTRL 20, BAUD 1, CFG 1) |
| Input: đọc APB | 21720 (STAT 21720) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 20 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 18 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@115200 data 0x14 |
| 540 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 87340 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 87420 | ghi TXDATA = 0x00000064, pstrb=1111 | pslverr=0 |
| 87500 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 87540 |  | tx: khung 8N1@115200 data 0x64 |
| 87580 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 174380 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.18 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 24 (TXDATA 8, CTRL 8, BAUD 4, CFG 4) |
| Input: đọc APB | 626 (STAT 626) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 8 khung (4 cấu hình: 8N1@115200, 8N1@19200, 8N1@57600, 8N1@2400); δ đo được -0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 18 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@115200 data 0x14 |
| 540 | đọc STAT ×73 | prdata=0x00000000, pslverr=0 |
| 88140 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 88220 | ghi TXDATA = 0x00000064, pstrb=1111 | pslverr=0 |
| 88300 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 88340 |  | tx: khung 8N1@115200 data 0x64 |
| 88380 | đọc STAT ×73 | prdata=0x00000000, pslverr=0 |
| 175980 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.19 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 54 (CTRL 18, BAUD 12, CFG 12, TXDATA 12) |
| Input: đọc APB | 6528 (STAT 6523, BAUD 5) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 6 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 2 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 10 khung (3 cấu hình: 8N1@115200, 8N1@9600, 8E1@115200); δ đo được +0.0 … +1.6 %; data đầu: a5 f5 a5 55 a5 f5 a5 55; 1 xung ngắn 1880–1880 ns |
| Output: `rts_n`, `irq` | đổi 13, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: xung 0 rộng 1880 ns (giữa start bit đọc 1) |
| 2340 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 2340 |  | rts_n = 1 |
| 2420 |  | rts_n = 0 |
| 2540 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 2620 | đọc BAUD | prdata=0x0000900d, pslverr=0 |
| 89540 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 89620 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |

### H3.20 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 4851 (STAT 4851) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@230400, 5N2@230400, 5O1@230400, 5O2@230400, 5E1@230400, 5E2@230400, 6N1@230400, 6N2@230400, …); δ đo được -0.5 … -0.5 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000d006, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@230400 data 0x15, δ -0.5 % |
| 540 | đọc STAT ×48 | prdata=0x00000000, pslverr=0 |
| 31260 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 31340 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 31420 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 31460 |  | tx: khung 5N1@230400 data 0x14, δ -0.5 % |
| 31500 | đọc STAT ×48 | prdata=0x00000000, pslverr=0 |
| 62220 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.21 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 4248 (STAT 4248) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@460800, 5N2@460800, 5O1@460800, 5O2@460800, 5E1@460800, 5E2@460800, 6N1@460800, 6N2@460800, …); δ đo được +0.5 … +0.5 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00006003, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@460800 data 0x15, δ +0.5 % |
| 540 | đọc STAT ×42 | prdata=0x00000000, pslverr=0 |
| 15660 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 15740 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 15820 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 15860 |  | tx: khung 5N1@460800 data 0x14, δ +0.5 % |
| 15900 | đọc STAT ×42 | prdata=0x00000000, pslverr=0 |
| 31020 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.22 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 192 (TXDATA 72, CTRL 72, BAUD 24, CFG 24) |
| Input: đọc APB | 3222 (STAT 3222) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 72 khung (24 cấu hình: 5N1@921600, 5N2@921600, 5O1@921600, 5O2@921600, 5E1@921600, 5E2@921600, 6N1@921600, 6N2@921600, …); δ đo được +0.5 … +0.5 %; data đầu: 15 14 04 15 1b 18 15 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b001, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000055, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N1@921600 data 0x15, δ +0.5 % |
| 540 | đọc STAT ×32 | prdata=0x00000000, pslverr=0 |
| 8220 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 8300 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 8380 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 8420 |  | tx: khung 5N1@921600 data 0x14, δ +0.5 % |
| 8460 | đọc STAT ×32 | prdata=0x00000000, pslverr=0 |
| 16140 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.23 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2000 (BAUD 500, CFG 500, TXDATA 500, CTRL 500) |
| Input: đọc APB | 1058577 (STAT 1058577) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 500 khung (72 cấu hình: 7O2@38400, 7O2@115200, 5N2@57600, 5E1@115200, 8E2@38400, 8N2@115200, 6E1@38400, 7O1@38400, …); δ đo được +0.0 … +0.0 %; data đầu: 05 27 17 00 cb 05 3e 42 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000000e, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000085, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 7O2@38400 data 0x05 |
| 540 | đọc STAT ×3581 | prdata=0x00000000, pslverr=0 |
| 287020 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 287100 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 287180 | ghi CFG = 0x0000000e, pstrb=1111 | pslverr=0 |
| 287260 | ghi TXDATA = 0x00000027, pstrb=1111 | pslverr=0 |
| 287340 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 287380 |  | tx: khung 7O2@115200 data 0x27 |

### H3.24 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2000 (BAUD 500, CFG 500, TXDATA 500, CTRL 500) |
| Input: đọc APB | 1066811 (STAT 1066811) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 500 khung (72 cấu hình: 5N2@38400, 7O1@57600, 8O2@57600, 6N1@57600, 7N2@57600, 8N1@38400, 7O2@115200, 6N2@57600, …); δ đo được +0.0 … +0.0 %; data đầu: 05 37 ff 17 66 82 33 2e |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000004, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000005, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 5N2@38400 data 0x05 |
| 540 | đọc STAT ×2604 | prdata=0x00000000, pslverr=0 |
| 208860 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 208940 | ghi BAUD = 0x0000201b, pstrb=1111 | pslverr=0 |
| 209020 | ghi CFG = 0x0000000a, pstrb=1111 | pslverr=0 |
| 209100 | ghi TXDATA = 0x00000037, pstrb=1111 | pslverr=0 |
| 209180 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 209220 |  | tx: khung 7O1@57600 data 0x37 |

### H3.25 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2000 (BAUD 500, CFG 500, TXDATA 500, CTRL 500) |
| Input: đọc APB | 1038487 (STAT 1038487) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 500 khung (72 cấu hình: 8E2@115200, 7E2@115200, 8N2@115200, 7N2@38400, 8O1@115200, 7O2@57600, 7E1@115200, 7N1@57600, …); δ đo được +0.0 … +0.0 %; data đầu: 47 48 3f 07 a8 7d 6a 24 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001f, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000047, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8E2@115200 data 0x47 |
| 540 | đọc STAT ×1302 | prdata=0x00000000, pslverr=0 |
| 104700 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 104780 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 104860 | ghi CFG = 0x0000001e, pstrb=1111 | pslverr=0 |
| 104940 | ghi TXDATA = 0x00000048, pstrb=1111 | pslverr=0 |
| 105020 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 105060 |  | tx: khung 7E2@115200 data 0x48 |

### H3.26 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 4 (BAUD 1, CFG 1, TXDATA 1, CTRL 1) |
| Input: đọc APB | 1086 (STAT 1086) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 00 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 400220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 400300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 400380 | ghi TXDATA = 0x00000000, pstrb=1111 | pslverr=0 |
| 400460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 400500 |  | tx: khung 8N1@115200 data 0x00 |
| 400540 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 487340 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.27 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 9 (CTRL 3, BAUD 2, CFG 2, TXDATA 2) |
| Input: đọc APB | 3 (STAT 2, BAUD 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 2 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: fc |
| Output: `rts_n`, `irq` | đổi 5, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x0000005a, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000101, pstrb=1111 | pslverr=0 |
| 460 |  | rts_n = 1 |
| 540 |  | rts_n = 0 |
| 174260 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 174340 | đọc BAUD | prdata=0x0000900d, pslverr=0 |
| 174420 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 174500 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 174580 | ghi TXDATA = 0x0000003c, pstrb=1111 | pslverr=0 |
| 174660 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 174700 |  | tx: khung 8N1@9600 data 0xfc |

### H3.28 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 8 (CTRL 4, TXDATA 2, BAUD 1, CFG 1) |
| Input: đọc APB | 1089 (STAT 1089) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 5a |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x0000005a, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000000, pstrb=1111 | pslverr=0 |
| 540 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 620 | ghi CTRL = 0xfffffefe, pstrb=1111 | pslverr=0 |
| 700 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 780 | ghi CTRL = 0x00000001, pstrb=1110 | pslverr=0 |
| 860 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 174580 | ghi TXDATA = 0x0000005a, pstrb=1111 | pslverr=0 |
| 174660 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 174700 |  | tx: khung 8N1@115200 data 0x5a |

### H3.29 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 22 (TXDATA 10, CTRL 10, BAUD 1, CFG 1) |
| Input: đọc APB | 10860 (STAT 10860) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 10 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 18 13 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@115200 data 0x14 |
| 540 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 87340 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 87420 | ghi TXDATA = 0x00000064, pstrb=1111 | pslverr=0 |
| 87500 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 87540 |  | tx: khung 8N1@115200 data 0x64 |
| 87580 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 174380 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H3.30 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 6 (TXDATA 2, CTRL 2, BAUD 1, CFG 1) |
| Input: đọc APB | 2172 (STAT 2172) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 2 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 5a a5 |
| Output: `rts_n`, `irq` | đổi 1, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi TXDATA = 0x0000005a, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@115200 data 0x5a |
| 540 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 87340 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 87420 | ghi TXDATA = 0x000000a5, pstrb=1111 | pslverr=0 |
| 261140 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 261180 |  | tx: khung 8N1@115200 data 0xa5 |
| 261220 | đọc STAT ×1085 | prdata=0x00000000, pslverr=0 |
| 348020 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H4.01 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7242 (STAT 7194, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@2400, 5N2@2400, 5O1@2400, 5O2@2400, 5E1@2400, 5E2@2400, 6N1@2400, 6N2@2400, …); δ đo được -2.0 … -2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000128b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@2400 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 213820 | đọc STAT ×94 | prdata=0x00000009, pslverr=0 |
| 2708860 |  | rts_n = 1 |
| 2721740 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 2721820 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 2721820 |  | rts_n = 0 |
| 2721900 | đọc STAT ×10 | prdata=0x00000001, pslverr=0 |
| 2976490 | rx: khung 5N1@2400 data 0x04, δ -2.0 % |  |
| 2988700 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.02 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7305 (STAT 7257, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@2400, 5N2@2400, 5O1@2400, 5O2@2400, 5E1@2400, 5E2@2400, 6N1@2400, 6N2@2400, …); δ đo được -0.0 … +0.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000128b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@2400 data 0x14 |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 209660 | đọc STAT ×96 | prdata=0x00000009, pslverr=0 |
| 2708860 |  | rts_n = 1 |
| 2721020 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 2721100 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 2721100 |  | rts_n = 0 |
| 2721180 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 2916967 | rx: khung 5N1@2400 data 0x04 |  |
| 2930460 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.03 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7378 (STAT 7330, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@2400, 5N2@2400, 5O1@2400, 5O2@2400, 5E1@2400, 5E2@2400, 6N1@2400, 6N2@2400, …); δ đo được +2.0 … +2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000128b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@2400 data 0x14, δ +2.0 % |  |
| 380 | đọc STAT ×9 | prdata=0x00000001, pslverr=0 |
| 231140 | đọc STAT ×97 | prdata=0x00000009, pslverr=0 |
| 2708860 |  | rts_n = 1 |
| 2718220 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 2718300 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 2718300 |  | rts_n = 0 |
| 2718380 | đọc STAT ×6 | prdata=0x00000001, pslverr=0 |
| 2859777 | rx: khung 5N1@2400 data 0x04, δ +2.0 % |  |
| 2872220 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.04 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7207 (STAT 7159, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@4800, 5N2@4800, 5O1@4800, 5O2@4800, 5E1@4800, 5E2@4800, 6N1@4800, 6N2@4800, …); δ đo được -2.0 … -2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00008145, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@4800 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 107580 | đọc STAT ×94 | prdata=0x00000009, pslverr=0 |
| 1354540 |  | rts_n = 1 |
| 1367180 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 1367260 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 1367260 |  | rts_n = 0 |
| 1367340 | đọc STAT ×10 | prdata=0x00000001, pslverr=0 |
| 1488395 | rx: khung 5N1@4800 data 0x04, δ -2.0 % |  |
| 1501340 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.05 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7285 (STAT 7237, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@4800, 5N2@4800, 5O1@4800, 5O2@4800, 5E1@4800, 5E2@4800, 6N1@4800, 6N2@4800, …); δ đo được -0.0 … +0.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00008145, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@4800 data 0x14 |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 105340 | đọc STAT ×96 | prdata=0x00000009, pslverr=0 |
| 1354540 |  | rts_n = 1 |
| 1364860 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 1364940 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 1364940 |  | rts_n = 0 |
| 1365020 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 1458633 | rx: khung 5N1@4800 data 0x04 |  |
| 1469980 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.06 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7352 (STAT 7304, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@4800, 5N2@4800, 5O1@4800, 5O2@4800, 5E1@4800, 5E2@4800, 6N1@4800, 6N2@4800, …); δ đo được +2.0 … +2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00008145, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@4800 data 0x14, δ +2.0 % |  |
| 380 | đọc STAT ×9 | prdata=0x00000001, pslverr=0 |
| 116300 | đọc STAT ×97 | prdata=0x00000009, pslverr=0 |
| 1354540 |  | rts_n = 1 |
| 1365660 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 1365740 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 1365740 |  | rts_n = 0 |
| 1365820 | đọc STAT ×5 | prdata=0x00000001, pslverr=0 |
| 1430039 | rx: khung 5N1@4800 data 0x04, δ +2.0 % |  |
| 1430220 | đọc STAT ×9 | prdata=0x00000001, pslverr=0 |

### H4.07 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7144 (STAT 7096, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@9600, 5N2@9600, 5O1@9600, 5O2@9600, 5E1@9600, 5E2@9600, 6N1@9600, 6N2@9600, …); δ đo được -2.0 … -2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@9600 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 54460 | đọc STAT ×93 | prdata=0x00000009, pslverr=0 |
| 677500 |  | rts_n = 1 |
| 683140 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 683220 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 683220 |  | rts_n = 0 |
| 683300 | đọc STAT ×10 | prdata=0x00000001, pslverr=0 |
| 744348 | rx: khung 5N1@9600 data 0x04, δ -2.0 % |  |
| 750900 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.08 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7242 (STAT 7194, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@9600, 5N2@9600, 5O1@9600, 5O2@9600, 5E1@9600, 5E2@9600, 6N1@9600, 6N2@9600, …); δ đo được -0.0 … +0.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@9600 data 0x14 |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 53180 | đọc STAT ×95 | prdata=0x00000009, pslverr=0 |
| 677500 |  | rts_n = 1 |
| 680180 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 680260 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 680260 |  | rts_n = 0 |
| 680340 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 729467 | rx: khung 5N1@9600 data 0x04 |  |
| 733140 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.09 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7302 (STAT 7254, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@9600, 5N2@9600, 5O1@9600, 5O2@9600, 5E1@9600, 5E2@9600, 6N1@9600, 6N2@9600, …); δ đo được +2.0 … +2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@9600 data 0x14, δ +2.0 % |  |
| 380 | đọc STAT ×9 | prdata=0x00000001, pslverr=0 |
| 58700 | đọc STAT ×96 | prdata=0x00000009, pslverr=0 |
| 677500 |  | rts_n = 1 |
| 680780 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 680860 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 680860 |  | rts_n = 0 |
| 680940 | đọc STAT ×6 | prdata=0x00000001, pslverr=0 |
| 715169 | rx: khung 5N1@9600 data 0x04, δ +2.0 % |  |
| 719820 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.10 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7022 (STAT 6974, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@19200, 5N2@19200, 5O1@19200, 5O2@19200, 5E1@19200, 5E2@19200, 6N1@19200, 6N2@19200, …); δ đo được -2.0 … -2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00006051, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@19200 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 27900 | đọc STAT ×91 | prdata=0x00000009, pslverr=0 |
| 338980 |  | rts_n = 1 |
| 340940 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 341020 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 341020 |  | rts_n = 0 |
| 341100 | đọc STAT ×10 | prdata=0x00000001, pslverr=0 |
| 372324 | rx: khung 5N1@19200 data 0x04, δ -2.0 % |  |
| 375500 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.11 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7120 (STAT 7072, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@19200, 5N2@19200, 5O1@19200, 5O2@19200, 5E1@19200, 5E2@19200, 6N1@19200, 6N2@19200, …); δ đo được -0.0 … +0.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00006051, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@19200 data 0x14 |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 27260 | đọc STAT ×93 | prdata=0x00000009, pslverr=0 |
| 338980 |  | rts_n = 1 |
| 339740 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 339820 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 339820 |  | rts_n = 0 |
| 339900 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 364883 | rx: khung 5N1@19200 data 0x04 |  |
| 366780 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.12 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7213 (STAT 7165, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@19200, 5N2@19200, 5O1@19200, 5O2@19200, 5E1@19200, 5E2@19200, 6N1@19200, 6N2@19200, …); δ đo được +2.0 … +2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x00006051, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@19200 data 0x14, δ +2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 26620 | đọc STAT ×96 | prdata=0x00000009, pslverr=0 |
| 338980 |  | rts_n = 1 |
| 341500 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 341580 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 341580 |  | rts_n = 0 |
| 341660 | đọc STAT ×5 | prdata=0x00000001, pslverr=0 |
| 357735 | rx: khung 5N1@19200 data 0x04, δ +2.0 % |  |
| 358060 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.13 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6864 (STAT 6816, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@38400, 5N2@38400, 5O1@38400, 5O2@38400, 5E1@38400, 5E2@38400, 6N1@38400, 6N2@38400, …); δ đo được -2.0 … -2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@38400 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 14460 | đọc STAT ×89 | prdata=0x00000009, pslverr=0 |
| 169700 |  | rts_n = 1 |
| 171100 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 171180 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 171180 |  | rts_n = 0 |
| 171260 | đọc STAT ×9 | prdata=0x00000001, pslverr=0 |
| 186312 | rx: khung 5N1@38400 data 0x04, δ -2.0 % |  |
| 187100 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.14 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6949 (STAT 6901, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@38400, 5N2@38400, 5O1@38400, 5O2@38400, 5E1@38400, 5E2@38400, 6N1@38400, 6N2@38400, …); δ đo được -0.0 … +0.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@38400 data 0x14 |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 14140 | đọc STAT ×91 | prdata=0x00000009, pslverr=0 |
| 169700 |  | rts_n = 1 |
| 170660 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 170740 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 170740 |  | rts_n = 0 |
| 170820 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |
| 182592 | rx: khung 5N1@38400 data 0x04 |  |
| 182860 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.15 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 7042 (STAT 6994, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@38400, 5N2@38400, 5O1@38400, 5O2@38400, 5E1@38400, 5E2@38400, 6N1@38400, 6N2@38400, …); δ đo được +2.0 … +2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@38400 data 0x14, δ +2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 13820 | đọc STAT ×93 | prdata=0x00000009, pslverr=0 |
| 169700 |  | rts_n = 1 |
| 170060 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 170140 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 170140 |  | rts_n = 0 |
| 170220 | đọc STAT ×6 | prdata=0x00000001, pslverr=0 |
| 179017 | rx: khung 5N1@38400 data 0x04, δ +2.0 % |  |
| 180300 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.16 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6711 (STAT 6663, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@57600, 5N2@57600, 5O1@57600, 5O2@57600, 5E1@57600, 5E2@57600, 6N1@57600, 6N2@57600, …); δ đo được -2.0 … -2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000201b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@57600 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 9980 | đọc STAT ×87 | prdata=0x00000009, pslverr=0 |
| 113300 |  | rts_n = 1 |
| 114380 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 114460 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 114460 |  | rts_n = 0 |
| 114540 | đọc STAT ×9 | prdata=0x00000001, pslverr=0 |
| 124308 | rx: khung 5N1@57600 data 0x04, δ -2.0 % |  |
| 125340 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.17 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6649 (STAT 6601, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@57600, 5N2@57600, 5O1@57600, 5O2@57600, 5E1@57600, 5E2@57600, 6N1@57600, 6N2@57600, …); δ đo được -0.0 … +0.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000201b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@57600 data 0x14 |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 9980 | đọc STAT ×87 | prdata=0x00000009, pslverr=0 |
| 113300 |  | rts_n = 1 |
| 114380 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 114460 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 114460 |  | rts_n = 0 |
| 114540 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |
| 121828 | rx: khung 5N1@57600 data 0x04 |  |
| 122940 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.18 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6803 (STAT 6755, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@57600, 5N2@57600, 5O1@57600, 5O2@57600, 5E1@57600, 5E2@57600, 6N1@57600, 6N2@57600, …); δ đo được +2.0 … +2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000201b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@57600 data 0x14, δ +2.0 % |  |
| 380 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 9660 | đọc STAT ×90 | prdata=0x00000009, pslverr=0 |
| 113300 |  | rts_n = 1 |
| 114060 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 114140 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 114140 |  | rts_n = 0 |
| 114220 | đọc STAT ×5 | prdata=0x00000001, pslverr=0 |
| 119445 | rx: khung 5N1@57600 data 0x04, δ +2.0 % |  |
| 120020 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |

### H4.19 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6300 (STAT 6252, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@115200, 5N2@115200, 5O1@115200, 5O2@115200, 5E1@115200, 5E2@115200, 6N1@115200, 6N2@115200, …); δ đo được -2.0 … -2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@115200 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |
| 4860 | đọc STAT ×82 | prdata=0x00000009, pslverr=0 |
| 56860 |  | rts_n = 1 |
| 57340 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 57420 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 57420 |  | rts_n = 0 |
| 57500 | đọc STAT ×8 | prdata=0x00000001, pslverr=0 |
| 62304 | rx: khung 5N1@115200 data 0x04, δ -2.0 % |  |
| 62620 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.20 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6239 (STAT 6191, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@115200, 5N2@115200, 5O1@115200, 5O2@115200, 5E1@115200, 5E2@115200, 6N1@115200, 6N2@115200, …); δ đo được -0.0 … +0.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@115200 data 0x14 |  |
| 380 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |
| 4860 | đọc STAT ×82 | prdata=0x00000009, pslverr=0 |
| 56860 |  | rts_n = 1 |
| 57340 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 57420 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 57420 |  | rts_n = 0 |
| 57500 | đọc STAT ×6 | prdata=0x00000001, pslverr=0 |
| 61064 | rx: khung 5N1@115200 data 0x04 |  |
| 61340 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.21 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 48 (BAUD 24, CFG 24) |
| Input: đọc APB | 6169 (STAT 6121, RXDATA 48) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 48 khung (24 cấu hình: 5N1@115200, 5N2@115200, 5O1@115200, 5O2@115200, 5E1@115200, 5E2@115200, 6N1@115200, 6N2@115200, …); δ đo được +2.0 … +2.0 %; data đầu: 14 04 18 13 18 13 16 1e |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 97, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@115200 data 0x14, δ +2.0 % |  |
| 380 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |
| 4860 | đọc STAT ×82 | prdata=0x00000009, pslverr=0 |
| 56860 |  | rts_n = 1 |
| 57340 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 57420 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 57420 |  | rts_n = 0 |
| 57500 | đọc STAT ×4 | prdata=0x00000001, pslverr=0 |
| 59872 | rx: khung 5N1@115200 data 0x04, δ +2.0 % |  |
| 60060 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |

### H4.22 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 14 (BAUD 7, CFG 7) |
| Input: đọc APB | 49 (STAT 42, RXDATA 7) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 7 khung (7 cấu hình: 8N1@2400, 8N1@4800, 8N1@9600, 8N1@19200, 8N1@38400, 8N1@57600, 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 18; 14 xung ngắn 2604–162500 ns |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 15, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000128b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: xung 0 rộng 125000 ns (giữa start bit đọc 1) |  |
| 958740 | đọc STAT ×2 | prdata=0x00000001, pslverr=0 |
| 5125500 | rx: xung 0 rộng 162500 ns (giữa start bit đọc 1) |  |
| 6121420 | đọc STAT ×2 | prdata=0x00000001, pslverr=0 |
| 10288180 | rx: khung 8N1@2400 data 0x14 |  |
| 14246780 |  | rts_n = 1 |
| 14871620 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 14871700 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 14871700 |  | rts_n = 0 |
| 14871780 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H4.23 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 18 (BAUD 9, CFG 9) |
| Input: đọc APB | 27 (STAT 18, RXDATA 9) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 9 khung (9 cấu hình: 8N1@115200, 7E1@115200, 5N2@115200, 8N1@9600, 7E1@9600, 5N2@9600, 8N1@2400, 7E1@2400, …); δ đo được -0.0 … +0.0 %; data đầu: 14 1b 13 18 33 1e 7f 04; 9 xung ngắn 3906–187500 ns |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 19, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: xung 0 rộng 3906 ns (giữa start bit đọc 1) |  |
| 8220 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 12887 | rx: khung 8N1@115200 data 0x14 |  |
| 95460 |  | rts_n = 1 |
| 108460 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 108540 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 108540 |  | rts_n = 0 |
| 108620 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 108700 | ghi CFG = 0x0000001a, pstrb=1111 | pslverr=0 |
| 108700 | rx: xung 0 rộng 3906 ns (giữa start bit đọc 1) |  |

### H4.24 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 20 (BAUD 10, CFG 10) |
| Input: đọc APB | 60 (STAT 40, RXDATA 20) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 20 khung (10 cấu hình: 5O1@115200, 5E1@115200, 6O1@115200, 6E1@115200, 7O1@115200, 7E1@115200, 8O1@115200, 8E1@115200, …); δ đo được -0.0 … +0.0 %; parity sai 10, stop bit = 0: 0; data đầu: 14 04 1b 18 33 39 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 41, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000008, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5O1@115200 data 0x14, parity sai |  |
| 65540 |  | rts_n = 1 |
| 78540 | đọc STAT | prdata=0x00000007, pslverr=0 |
| 78620 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 78620 |  | rts_n = 0 |
| 78700 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 78700 | rx: khung 5O1@115200 data 0x04 |  |
| 143940 |  | rts_n = 1 |
| 156940 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 157020 | đọc RXDATA | prdata=0x00000004, pslverr=0 |

### H4.25 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 12 (BAUD 6, CFG 6) |
| Input: đọc APB | 36 (STAT 24, RXDATA 12) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 12 khung (6 cấu hình: 5N1@115200, 6E1@115200, 7O1@115200, 8N1@115200, 8N1@2400, 8N1@38400); δ đo được -0.0 … +0.0 %; parity sai 0, stop bit = 0: 6; data đầu: 14 04 1b 38 33 79 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 25, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@115200 data 0x14, stop bit = 0 |  |
| 56860 |  | rts_n = 1 |
| 69860 | đọc STAT | prdata=0x00000043, pslverr=0 |
| 69940 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 69940 |  | rts_n = 0 |
| 70020 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 70020 | rx: khung 5N1@115200 data 0x04 |  |
| 126580 |  | rts_n = 1 |
| 139580 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 139660 | đọc RXDATA | prdata=0x00000004, pslverr=0 |

### H4.26 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 8 (BAUD 4, CFG 4) |
| Input: đọc APB | 48 (STAT 32, RXDATA 16) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 16 khung (4 cấu hình: 5N2@115200, 7E2@115200, 8O2@115200, 8N2@115200); δ đo được -0.0 … +0.0 %; parity sai 0, stop bit = 0: 12; data đầu: 14 04 1b 18 33 79 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 33, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000004, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N2@115200 data 0x14, stop bit = 0 |  |
| 65540 |  | rts_n = 1 |
| 78540 | đọc STAT | prdata=0x00000043, pslverr=0 |
| 78620 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 78620 |  | rts_n = 0 |
| 78700 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 78700 | rx: khung 5N2@115200 data 0x04, stop bit = 0 |  |
| 143940 |  | rts_n = 1 |
| 156940 | đọc STAT | prdata=0x00000043, pslverr=0 |
| 157020 | đọc RXDATA | prdata=0x00000004, pslverr=0 |

### H4.27 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 6 (BAUD 3, CFG 3) |
| Input: đọc APB | 18 (STAT 12, RXDATA 6) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 6 khung (3 cấu hình: 8E1@115200, 7O2@115200, 5E2@115200); δ đo được -0.0 … +0.0 %; parity sai 3, stop bit = 0: 3; data đầu: 14 64 1b 78 13 19 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 13, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8E1@115200 data 0x14, parity sai, stop bit = 0 |  |
| 91580 |  | rts_n = 1 |
| 104580 | đọc STAT | prdata=0x00000047, pslverr=0 |
| 104660 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 104660 |  | rts_n = 0 |
| 104740 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 104740 | rx: khung 8E1@115200 data 0x64 |  |
| 196020 |  | rts_n = 1 |
| 209020 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 209100 | đọc RXDATA | prdata=0x00000064, pslverr=0 |

### H4.28 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 10 (BAUD 5, CFG 5) |
| Input: đọc APB | 16781 (STAT 16776, RXDATA 5) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 5 khung (4 cấu hình: 8N1@115200, 8E2@115200, 5N1@38400, 8N1@9600); δ đo được -0.0 … +0.0 %; data đầu: 5a a5 15 3c c3 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 11, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@115200 data 0x5a |  |
| 380 | đọc STAT ×56 | prdata=0x00000001, pslverr=0 |
| 4860 | đọc STAT ×976 | prdata=0x00000009, pslverr=0 |
| 82900 |  | rts_n = 1 |
| 82940 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 104580 | đọc RXDATA | prdata=0x0000005a, pslverr=0 |
| 104580 |  | rts_n = 0 |
| 104660 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 104740 | ghi CFG = 0x0000001f, pstrb=1111 | pslverr=0 |
| 104740 | rx: khung 8E2@115200 data 0xa5 |  |

### H4.29 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 4 (BAUD 2, CFG 2) |
| Input: đọc APB | 59842 (STAT 59742, RXDATA 100) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 100 khung (2 cấu hình: 8N1@115200, 8N1@9600); δ đo được +4.0 … +4.0 %; data đầu: 14 64 1b f8 b3 f9 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 201, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@115200 data 0x14, δ +4.0 % |  |
| 380 | đọc STAT ×56 | prdata=0x00000001, pslverr=0 |
| 4860 | đọc STAT ×976 | prdata=0x00000009, pslverr=0 |
| 82900 |  | rts_n = 1 |
| 82940 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 83020 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 83020 |  | rts_n = 0 |
| 83100 | đọc STAT ×9 | prdata=0x00000001, pslverr=0 |
| 83767 | rx: khung 8N1@115200 data 0x64, δ +4.0 % |  |
| 83820 | đọc STAT ×56 | prdata=0x00000001, pslverr=0 |

### H4.30 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 8 (BAUD 4, CFG 4) |
| Input: đọc APB | 16 (STAT 12, RXDATA 4) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 5 khung (2 cấu hình: 8N1@115200, 8E1@115200); δ đo được +0.0 … +0.0 %; parity sai 1, stop bit = 0: 1; data đầu: 14 64 1b f8 b3 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 9, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@115200 data 0x14 |  |
| 82900 |  | rts_n = 1 |
| 95900 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 95980 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 95980 |  | rts_n = 0 |
| 96060 | đọc STAT ×2 | prdata=0x00000001, pslverr=0 |
| 96300 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 96380 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 96380 | rx: khung 8E1@115200 data 0x64, parity sai |  |
| 187660 |  | rts_n = 1 |

### H4.31 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 8 (CFG 7, BAUD 1) |
| Input: đọc APB | 24 (STAT 14, RXDATA 10) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 7 khung (1 cấu hình: 8N1@9600); δ đo được -0.0 … +0.0 %; data đầu: a5 b1 1b e3 f9 e1 b3 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 15, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@9600 data 0xa5 |  |
| 989980 |  | rts_n = 1 |
| 1146220 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 1146300 | đọc RXDATA | prdata=0x000000a5, pslverr=0 |
| 1146300 |  | rts_n = 0 |
| 1146380 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 1146460 | ghi CFG = 0x00000043, pstrb=0001 | pslverr=0 |
| 1146460 |  | rts_n = 1 |
| 1146540 | đọc RXDATA | prdata=0x000000a5, pslverr=0 |
| 1146620 | đọc STAT | prdata=0x00000021, pslverr=0 |

### H4.32 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 6 (CFG 4, BAUD 2) |
| Input: đọc APB | 9 (STAT 6, RXDATA 3) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 5 khung (1 cấu hình: 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: 11 22 33 44 55 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 9, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000043, pstrb=1111 | pslverr=0 |
| 300 |  | rts_n = 1 |
| 300 | rx: khung 8N1@115200 data 0x11 |  |
| 95786 | rx: khung 8N1@115200 data 0x22 |  |
| 200060 | đọc STAT | prdata=0x00000021, pslverr=0 |
| 200180 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 200260 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 200260 |  | rts_n = 0 |
| 200260 | rx: khung 8N1@115200 data 0x33 |  |
| 282860 |  | rts_n = 1 |
| 295860 | đọc STAT | prdata=0x00000003, pslverr=0 |

### H4.33 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 12 (BAUD 6, CFG 6) |
| Input: đọc APB | 54 (STAT 36, RXDATA 18) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 18 khung (6 cấu hình: 5N1@115200, 5O1@115200, 6N1@115200, 6O1@115200, 7N1@115200, 7O1@115200); δ đo được -0.0 … +0.0 %; data đầu: 14 04 1b 18 13 19 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 37, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@115200 data 0x14 |  |
| 56860 |  | rts_n = 1 |
| 69860 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 69940 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 69940 |  | rts_n = 0 |
| 70020 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 70020 | rx: khung 5N1@115200 data 0x04 |  |
| 126580 |  | rts_n = 1 |
| 139580 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 139660 | đọc RXDATA | prdata=0x00000004, pslverr=0 |

### H4.34 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 10 (BAUD 4, CFG 4, CTRL 2) |
| Input: đọc APB | 10 (STAT 8, RXDATA 2) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 2 lần |
| Input: `rx` | 4 khung (2 cấu hình: 8N1@9600, 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: f0 64 f0 f8 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 9, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@9600 data 0xf0 |  |
| 469140 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 469140 |  | rts_n = 1 |
| 469220 |  | rts_n = 0 |
| 469300 | đọc STAT ×2 | prdata=0x00000001, pslverr=0 |
| 1250500 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 1250580 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 1250580 | rx: khung 8N1@9600 data 0x64 |  |
| 2240260 |  | rts_n = 1 |
| 2396500 | đọc STAT | prdata=0x00000003, pslverr=0 |

### H4.35 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 288 (BAUD 144, CFG 144) |
| Input: đọc APB | 12664 (STAT 12520, RXDATA 144) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 144 khung (72 cấu hình: 5N1@230400, 5N2@230400, 5O1@230400, 5O2@230400, 5E1@230400, 5E2@230400, 6N1@230400, 6N2@230400, …); δ đo được -2.0 … +2.0 %; data đầu: 14 1b 13 18 13 1e 3f 04 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 289, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000d006, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000000, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 5N1@230400 data 0x14, δ -2.0 % |  |
| 380 | đọc STAT ×7 | prdata=0x00000001, pslverr=0 |
| 2900 | đọc STAT ×72 | prdata=0x00000009, pslverr=0 |
| 28780 |  | rts_n = 1 |
| 28820 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 28900 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 28900 |  | rts_n = 0 |
| 40260 | ghi BAUD = 0x0000d006, pstrb=1111 | pslverr=0 |
| 40340 | ghi CFG = 0x00000004, pstrb=1111 | pslverr=0 |
| 40340 | rx: khung 5N2@230400 data 0x1b, δ -2.0 % |  |

### H4.36 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 28 (BAUD 14, CFG 14) |
| Input: đọc APB | 1151 (RXDATA 577, STAT 574) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 574 khung (14 cấu hình: 8N1@2400, 8E2@2400, 8N1@4800, 8E2@4800, 8N1@9600, 8E2@9600, 8N1@19200, 8E2@19200, …); δ đo được -5.0 … +5.0 %; parity sai 0, stop bit = 0: 3; data đầu: 14 64 1b f8 b3 f9 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 1149, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000128b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@2400 data 0x14, δ -5.0 % |  |
| 3958900 |  | rts_n = 1 |
| 5263540 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 5263620 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 5263620 |  | rts_n = 0 |
| 5263620 | rx: khung 8N1@2400 data 0x64, δ -4.8 % |  |
| 9222220 |  | rts_n = 1 |
| 10513060 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 10513140 | đọc RXDATA | prdata=0x00000064, pslverr=0 |
| 10513140 |  | rts_n = 0 |

### H5.01 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 6 (BAUD 3, CFG 3) |
| Input: đọc APB | 18 (STAT 12, RXDATA 6) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 9 khung (3 cấu hình: 8N1@115200, 5E2@38400, 8O1@19200); δ đo được -0.0 … +0.0 %; data đầu: 14 64 1b 18 13 19 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 13, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@115200 data 0x14 |  |
| 82900 |  | rts_n = 1 |
| 87106 | rx: khung 8N1@115200 data 0x64 |  |
| 182700 | đọc STAT | prdata=0x00000083, pslverr=0 |
| 182780 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 182780 |  | rts_n = 0 |
| 182860 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 182860 | rx: khung 8N1@115200 data 0x1b |  |
| 265460 |  | rts_n = 1 |
| 278460 | đọc STAT | prdata=0x00000003, pslverr=0 |

### H5.02 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2 (BAUD 1, CFG 1) |
| Input: đọc APB | 9 (STAT 6, RXDATA 3) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 7 khung (1 cấu hình: 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 18 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 7, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@115200 data 0x14 |  |
| 82900 |  | rts_n = 1 |
| 87106 | rx: khung 8N1@115200 data 0x64 |  |
| 173911 | rx: khung 8N1@115200 data 0x1b |  |
| 269500 | đọc STAT | prdata=0x00000083, pslverr=0 |
| 269580 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 269580 |  | rts_n = 0 |
| 269660 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 269660 | rx: khung 8N1@115200 data 0xf8 |  |
| 352260 |  | rts_n = 1 |

### H5.03 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2 (BAUD 1, CFG 1) |
| Input: đọc APB | 18 (STAT 12, RXDATA 6) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 9 khung (1 cấu hình: 8E1@115200); δ đo được -0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 13, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8E1@115200 data 0x14 |  |
| 91580 |  | rts_n = 1 |
| 95786 | rx: khung 8E1@115200 data 0x64 |  |
| 200060 | đọc STAT | prdata=0x00000083, pslverr=0 |
| 200140 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 200140 |  | rts_n = 0 |
| 200220 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 200220 | rx: khung 8E1@115200 data 0x1b |  |
| 291500 |  | rts_n = 1 |
| 304500 | đọc STAT | prdata=0x00000003, pslverr=0 |

### H5.04 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2 (BAUD 1, CFG 1) |
| Input: đọc APB | 20 (STAT 10, RXDATA 10) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 10 khung (1 cấu hình: 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: f9 ab c9 1d 15 cb da b0 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 21, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 320 | rx: khung 8N1@115200 data 0xf9 |  |
| 82900 |  | rts_n = 1 |
| 87220 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 87340 | đọc RXDATA | prdata=0x000000f9, pslverr=0 |
| 87340 |  | rts_n = 0 |
| 87440 | rx: khung 8N1@115200 data 0xab |  |
| 170020 |  | rts_n = 1 |
| 174340 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 174460 | đọc RXDATA | prdata=0x000000ab, pslverr=0 |
| 174460 |  | rts_n = 0 |

### H5.05 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 6 (CFG 5, BAUD 1) |
| Input: đọc APB | 2 (STAT 1, RXDATA 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 5a |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 5, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi CFG = 0x00000043, pstrb=1111 | pslverr=0 |
| 380 |  | rts_n = 1 |
| 580 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 580 |  | rts_n = 0 |
| 661 | rx: khung 8N1@115200 data 0x5a |  |
| 83260 |  | rts_n = 1 |
| 87580 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 87700 | ghi CFG = 0x00000043, pstrb=1111 | pslverr=0 |
| 87900 | đọc RXDATA | prdata=0x0000005a, pslverr=0 |
| 88100 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |

### H5.06 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 3 (CTRL 3) |
| Input: đọc APB | 3 (STAT 3) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 3 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 7, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 240 | presetn = 1 |  |
| 260 |  | rts_n = 0 |
| 420 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 420 |  | rts_n = 1 |
| 500 |  | rts_n = 0 |
| 580 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 700 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 700 |  | rts_n = 1 |
| 780 |  | rts_n = 0 |
| 860 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 980 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 980 |  | rts_n = 1 |
| 1060 |  | rts_n = 0 |
| 1140 | đọc STAT | prdata=0x00000001, pslverr=0 |

### H5.07 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2 (BAUD 1, CFG 1) |
| Input: đọc APB | 207112 (STAT 206912, RXDATA 200) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 200 khung (1 cấu hình: 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 18 13 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 401, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@115200 data 0x14 |  |
| 380 | đọc STAT ×56 | prdata=0x00000001, pslverr=0 |
| 4860 | đọc STAT ×976 | prdata=0x00000009, pslverr=0 |
| 82900 |  | rts_n = 1 |
| 82940 | đọc STAT ×2 | prdata=0x00000003, pslverr=0 |
| 147580 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 147580 |  | rts_n = 0 |
| 147580 | rx: khung 8N1@115200 data 0x64 |  |
| 147660 | đọc STAT ×56 | prdata=0x00000001, pslverr=0 |
| 152140 | đọc STAT ×976 | prdata=0x00000009, pslverr=0 |

### H5.08 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2 (BAUD 1, CFG 1) |
| Input: đọc APB | 9 (STAT 6, RXDATA 3) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 6 khung (1 cấu hình: 8E1@115200); δ đo được -0.0 … +0.0 %; parity sai 2, stop bit = 0: 1; data đầu: 14 64 1b f8 b3 f9 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 7, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8E1@115200 data 0x14 |  |
| 91580 |  | rts_n = 1 |
| 95786 | rx: khung 8E1@115200 data 0x64, parity sai |  |
| 200060 | đọc STAT | prdata=0x00000083, pslverr=0 |
| 200140 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 200140 |  | rts_n = 0 |
| 200220 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 200220 | rx: khung 8E1@115200 data 0x1b, parity sai |  |
| 291500 |  | rts_n = 1 |
| 295706 | rx: khung 8E1@115200 data 0xf8 |  |

### H6.01 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 13 (TXDATA 4, CTRL 4, BAUD 2, CFG 2, IER 1) |
| Input: đọc APB | 14104 (STAT 14104) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | không có |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 4 khung (2 cấu hình: 8N1@115200, 8N1@9600); δ đo được +0.0 … +0.0 %; data đầu: 14 64 1b f8 |
| Output: `rts_n`, `irq` | đổi 1, 9 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi IER = 0x00000001, pstrb=1111 | pslverr=0 |
| 260 |  | irq = 1 |
| 420 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 500 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 580 | ghi TXDATA = 0x00000014, pstrb=1111 | pslverr=0 |
| 660 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 700 |  | irq = 0 |
| 700 |  | tx: khung 8N1@115200 data 0x14 |
| 44260 | đọc STAT ×541 | prdata=0x00000000, pslverr=0 |
| 87540 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 87540 |  | irq = 1 |
| 87740 | ghi TXDATA = 0x00000064, pstrb=1111 | pslverr=0 |

### H6.02 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 3 (BAUD 1, CFG 1, IER 1) |
| Input: đọc APB | 6 (STAT 3, RXDATA 3) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 3 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 14 64 1b |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 7, 6 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi IER = 0x00000002, pstrb=1111 | pslverr=0 |
| 461 | rx: khung 8N1@115200 data 0x14 |  |
| 83060 |  | rts_n = 1 |
| 83100 |  | irq = 1 |
| 87380 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 87580 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 87580 |  | rts_n = 0 |
| 87620 |  | irq = 0 |
| 87661 | rx: khung 8N1@115200 data 0x64 |  |
| 170260 |  | rts_n = 1 |

### H6.03 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 3 (BAUD 1, CFG 1, IER 1) |
| Input: đọc APB | 8 (STAT 4, RXDATA 4) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 4 khung (1 cấu hình: 8E1@115200); δ đo được +0.0 … +0.0 %; parity sai 2, stop bit = 0: 0; data đầu: 14 64 1b f8 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 9, 4 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 380 | ghi IER = 0x00000004, pstrb=1111 | pslverr=0 |
| 380 | rx: khung 8E1@115200 data 0x14, parity sai |  |
| 91660 |  | rts_n = 1 |
| 91700 |  | irq = 1 |
| 104660 | đọc STAT | prdata=0x00000007, pslverr=0 |
| 104860 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 104860 |  | rts_n = 0 |
| 104900 |  | irq = 0 |
| 104941 | rx: khung 8E1@115200 data 0x64 |  |
| 196220 |  | rts_n = 1 |

### H6.04 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 3 (BAUD 1, CFG 1, IER 1) |
| Input: đọc APB | 8 (STAT 4, RXDATA 4) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 4 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; parity sai 0, stop bit = 0: 2; data đầu: 14 64 1b f8 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 9, 4 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi IER = 0x00000004, pstrb=1111 | pslverr=0 |
| 380 | rx: khung 8N1@115200 data 0x14, stop bit = 0 |  |
| 82980 |  | rts_n = 1 |
| 83020 |  | irq = 1 |
| 95980 | đọc STAT | prdata=0x00000043, pslverr=0 |
| 96180 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 96180 |  | rts_n = 0 |
| 96220 |  | irq = 0 |
| 96261 | rx: khung 8N1@115200 data 0x64 |  |
| 178860 |  | rts_n = 1 |

### H6.05 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 3 (BAUD 1, CFG 1, IER 1) |
| Input: đọc APB | 8 (STAT 4, RXDATA 4) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 6 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 14 64 1b f8 b3 f9 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 9, 4 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 380 | ghi IER = 0x00000004, pstrb=1111 | pslverr=0 |
| 380 | rx: khung 8N1@115200 data 0x14 |  |
| 82980 |  | rts_n = 1 |
| 87186 | rx: khung 8N1@115200 data 0x64 |  |
| 169820 |  | irq = 1 |
| 182780 | đọc STAT | prdata=0x00000083, pslverr=0 |
| 182980 | đọc RXDATA | prdata=0x00000014, pslverr=0 |
| 182980 |  | rts_n = 0 |
| 183020 |  | irq = 0 |
| 183061 | rx: khung 8N1@115200 data 0x1b |  |

### H6.06 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 12 (IER 10, BAUD 1, CFG 1) |
| Input: đọc APB | 2 (STAT 1, RXDATA 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1 khung (1 cấu hình: 8E1@115200); δ đo được +0.0 … +0.0 %; parity sai 1, stop bit = 0: 0; data đầu: 5a |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | không có |
| Output: `rts_n`, `irq` | đổi 3, 7 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8E1@115200 data 0x5a, parity sai |  |
| 91580 |  | rts_n = 1 |
| 95900 | đọc STAT | prdata=0x00000007, pslverr=0 |
| 95980 | ghi IER = 0x00000000, pstrb=1111 | pslverr=0 |
| 96180 | ghi IER = 0x00000002, pstrb=1111 | pslverr=0 |
| 96220 |  | irq = 1 |
| 96380 | ghi IER = 0x00000001, pstrb=1111 | pslverr=0 |
| 96580 | ghi IER = 0x00000004, pstrb=1111 | pslverr=0 |
| 96780 | ghi IER = 0x00000007, pstrb=1111 | pslverr=0 |
| 96980 | ghi IER = 0x00000000, pstrb=1111 | pslverr=0 |

### H6.07 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 9 (CFG 2, BAUD 2, TXDATA 2, CTRL 2, IER 1) |
| Input: đọc APB | 1097 (STAT 1090, RXDATA 2, CFG 1, BAUD 1, IER 1, TXDATA 1, CTRL 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 1 lần |
| Input: `rx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được -0.0 … -0.0 %; data đầu: c3 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1 khung (1 cấu hình: 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: 3c |
| Output: `rts_n`, `irq` | đổi 5, 2 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi CFG = 0x0000001f, pstrb=1111 | pslverr=0 |
| 300 | ghi BAUD = 0x00006051, pstrb=1111 | pslverr=0 |
| 380 | ghi IER = 0x00000007, pstrb=1111 | pslverr=0 |
| 420 |  | irq = 1 |
| 460 | ghi TXDATA = 0x00000077, pstrb=1111 | pslverr=0 |
| 660 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 660 |  | rts_n = 1 |
| 700 |  | irq = 0 |
| 740 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 740 |  | rts_n = 0 |
| 820 | đọc STAT | prdata=0x00000001, pslverr=0 |
| 900 | đọc CFG | prdata=0x00000000, pslverr=0 |
| 88540 | rx: khung 8N1@115200 data 0xc3 |  |
| 1700 |  | tx: khung 8N1@115200 data 0x3c |

### H6.08 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 9 (CTRL 3, BAUD 2, CFG 2, TXDATA 2) |
| Input: đọc APB | 1091 (STAT 1090, RXDATA 1) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 1 lần |
| Input: `rx` | 2 khung (2 cấu hình: 8N1@9600, 8N1@115200); δ đo được -0.0 … +0.0 %; data đầu: f0 c3 |
| Input: `cts_n` | đổi 0 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 2 khung (2 cấu hình: 8N1@9600, 8N1@115200); δ đo được +0.0 … +0.0 %; data đầu: ff 3c |
| Output: `rts_n`, `irq` | đổi 5, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000c0a2, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N1@9600 data 0xf0 |  |
| 380 | ghi TXDATA = 0x0000000f, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N1@9600 data 0xff |
| 469140 | ghi CTRL = 0x00000100, pstrb=1111 | pslverr=0 |
| 469140 |  | rts_n = 1 |
| 469220 |  | rts_n = 0 |
| 469340 | đọc STAT ×2 | prdata=0x00000001, pslverr=0 |
| 2292140 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 2292220 | ghi CFG = 0x00000003, pstrb=1111 | pslverr=0 |

### H7.01 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2040 (TXDATA 1000, CTRL 1000, BAUD 20, CFG 20) |
| Input: đọc APB | 61926 (STAT 60926, RXDATA 1000) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1000 khung (12 cấu hình: 8E1@115200, 7O1@115200, 6E1@115200, 6E2@115200, 8O2@115200, 8E2@115200, 6O2@115200, 8O1@115200, …); δ đo được -0.0 … +0.0 %; data đầu: c8 df ec 41 a0 2d d2 6b |
| Input: `cts_n` | đổi 1010 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1000 khung (12 cấu hình: 8E1@115200, 7O1@115200, 6E1@115200, 6E2@115200, 8O2@115200, 8E2@115200, 6O2@115200, 8O1@115200, …); δ đo được +0.0 … +0.0 %; data đầu: c5 a5 66 76 c2 d6 f8 68 |
| Output: `rts_n`, `irq` | đổi 2001, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001b, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8E1@115200 data 0xc8 |  |
| 380 | ghi TXDATA = 0x000000c5, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8E1@115200 data 0xc5 |
| 540 | đọc STAT ×2 | prdata=0x00000000, pslverr=0 |
| 5100 | đọc STAT ×38 | prdata=0x00000008, pslverr=0 |
| 91580 |  | rts_n = 1 |
| 91740 | đọc STAT ×2 | prdata=0x00000002, pslverr=0 |
| 96300 | đọc STAT | prdata=0x00000003, pslverr=0 |
| 96380 | ghi TXDATA = 0x000000a5, pstrb=1111 | pslverr=0 |

### H7.02 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2244 (TXDATA 1100, CTRL 1100, BAUD 22, CFG 22) |
| Input: đọc APB | 67195 (STAT 66095, RXDATA 1100) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1100 khung (15 cấu hình: 7E2@57600, 5O2@57600, 7N2@57600, 8O2@57600, 7N1@57600, 5N1@57600, 7O1@57600, 6O2@57600, …); δ đo được -0.0 … +0.0 %; data đầu: 1d 02 5f 76 25 43 08 68 |
| Input: `cts_n` | đổi 1090 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1100 khung (15 cấu hình: 7E2@57600, 5O2@57600, 7N2@57600, 8O2@57600, 7N1@57600, 5N1@57600, 7O1@57600, 6O2@57600, …); δ đo được +0.0 … +0.0 %; data đầu: 02 59 3e 28 2e 13 03 7f |
| Output: `rts_n`, `irq` | đổi 2201, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000201b, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001e, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 7E2@57600 data 0x1d |  |
| 380 | ghi TXDATA = 0x00000082, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 7E2@57600 data 0x02 |
| 540 | đọc STAT ×2 | prdata=0x00000000, pslverr=0 |
| 9420 | đọc STAT ×12 | prdata=0x00000008, pslverr=0 |
| 59234 | cts_n = 1 |  |
| 62700 | đọc STAT ×28 | prdata=0x00000008, pslverr=0 |
| 182740 |  | rts_n = 1 |
| 187020 | đọc STAT ×2 | prdata=0x00000002, pslverr=0 |

### H7.03 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2244 (TXDATA 1100, CTRL 1100, BAUD 22, CFG 22) |
| Input: đọc APB | 67771 (STAT 66671, RXDATA 1100) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1100 khung (16 cấu hình: 8N2@38400, 6O1@38400, 8E2@38400, 5N1@38400, 8N1@38400, 7N1@38400, 7N2@38400, 6E1@38400, …); δ đo được -0.0 … +0.0 %; data đầu: 6a 50 4d 83 af 17 09 2e |
| Input: `cts_n` | đổi 1102 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1100 khung (16 cấu hình: 8N2@38400, 6O1@38400, 8E2@38400, 5N1@38400, 8N1@38400, 7N1@38400, 7N2@38400, 6E1@38400, …); δ đo được -0.0 … +0.0 %; data đầu: ed d6 05 ad 06 a4 22 29 |
| Output: `rts_n`, `irq` | đổi 2201, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000b028, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x00000007, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 8N2@38400 data 0x6a |  |
| 380 | ghi TXDATA = 0x000000ed, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 8N2@38400 data 0xed |
| 540 | đọc STAT | prdata=0x00000000, pslverr=0 |
| 1530 | cts_n = 1 |  |
| 7140 | đọc STAT | prdata=0x00000000, pslverr=0 |
| 13740 | đọc STAT ×40 | prdata=0x00000008, pslverr=0 |
| 273860 |  | rts_n = 1 |
| 277740 | đọc STAT ×2 | prdata=0x00000002, pslverr=0 |

### H7.04 (PASS)

| Tín hiệu | Cả test |
|---|---|
| Input: ghi APB | 2040 (TXDATA 1000, CTRL 1000, BAUD 20, CFG 20) |
| Input: đọc APB | 58132 (STAT 57132, RXDATA 1000) |
| Input: reset | `presetn` xuống thêm 0 lần; `soft_rst` 0 lần |
| Input: `rx` | 1000 khung (15 cấu hình: 7E2@115200, 5O1@115200, 6E2@115200, 6E1@115200, 8N2@115200, 5O2@115200, 8E2@115200, 5E2@115200, …); δ đo được -0.0 … +0.0 %; parity sai 12, stop bit = 0: 32; data đầu: 1d 07 37 72 1e 64 06 0c |
| Input: `cts_n` | đổi 1014 lần |
| Output: `pslverr = 1` | 0 lệnh |
| Output: `tx` | 1000 khung (15 cấu hình: 7E2@115200, 5O1@115200, 6E2@115200, 6E1@115200, 8N2@115200, 5O2@115200, 8E2@115200, 5E2@115200, …); δ đo được +0.0 … +0.0 %; data đầu: 47 12 1a 15 7b 01 4c 4c |
| Output: `rts_n`, `irq` | đổi 2001, 0 lần |

| Thời gian (ns) | Input | Output quan sát |
|---|---|---|
| 120 | presetn = 1 |  |
| 140 |  | rts_n = 0 |
| 220 | ghi BAUD = 0x0000900d, pstrb=1111 | pslverr=0 |
| 300 | ghi CFG = 0x0000001e, pstrb=1111 | pslverr=0 |
| 300 | rx: khung 7E2@115200 data 0x1d |  |
| 380 | ghi TXDATA = 0x000000c7, pstrb=1111 | pslverr=0 |
| 460 | ghi CTRL = 0x00000001, pstrb=1111 | pslverr=0 |
| 500 |  | tx: khung 7E2@115200 data 0x47 |
| 540 | đọc STAT ×2 | prdata=0x00000000, pslverr=0 |
| 5100 | đọc STAT ×16 | prdata=0x00000008, pslverr=0 |
| 41452 | cts_n = 1 |  |
| 41580 | đọc STAT ×22 | prdata=0x00000008, pslverr=0 |
| 91580 |  | rts_n = 1 |
| 91740 | đọc STAT ×2 | prdata=0x00000002, pslverr=0 |

## 6. Kết quả theo seed

Chạy ngày 2026-11-30, cùng simulator và tuỳ chọn ở mục 1, trên `src/*.v` của commit `af339b0`. Seed 1, 7, 2026 chọn trước; 134636190 và 639149430 sinh ngẫu nhiên một lần.

| Seed | Public | Hidden | G1 | G2 | G3 | G4 | G5 | G6 | G7 | FAIL | checks (hidden) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 20/20 | 108/108 | 12/12 | 10/10 | 30/30 | 36/36 | 8/8 | 8/8 | 4/4 | 0 | 12527276 |
| 7 | 20/20 | 108/108 | 12/12 | 10/10 | 30/30 | 36/36 | 8/8 | 8/8 | 4/4 | 0 | 12574202 |
| 2026 | 20/20 | 108/108 | 12/12 | 10/10 | 30/30 | 36/36 | 8/8 | 8/8 | 4/4 | 0 | 12586991 |
| 134636190 | 20/20 | 108/108 | 12/12 | 10/10 | 30/30 | 36/36 | 8/8 | 8/8 | 4/4 | 0 | 12375200 |
| 639149430 | 20/20 | 108/108 | 12/12 | 10/10 | 30/30 | 36/36 | 8/8 | 8/8 | 4/4 | 0 | 12334409 |

Không có test FAIL ở seed nào, `errors` = 0 ở mọi test.

Số `checks` thay đổi theo seed ở 9 test hidden (H3.23, H3.24, H3.25, H4.36, H5.07, H7.01, H7.02, H7.03, H7.04), cho thấy seed có đổi kích thích của các test này. Số `checks` của các test còn lại và của bộ public không đổi; chỉ từ CSV không biết được dữ liệu của chúng có đổi theo seed hay không.

CSV: `pub_hid_tb/reports/2026-11-30_{public,hidden}_seed<seed>_q25_summary.csv`.

## 7. Chạy lại ngày 2026-12-14

Cùng simulator và tuỳ chọn ở mục 1, seed 1, commit `c1b9976`. `src/` đã đổi so với các mục trên (`baud_gen.v`, `spi2apb.v`, `uart_regs.v`, commit `b9c2f01`).

| Public | Hidden | G1 | G2 | G3 | G4 | G5 | G6 | G7 | FAIL | checks (hidden) |
|---|---|---|---|---|---|---|---|---|---|---|
| 20/20 | 108/108 | 12/12 | 10/10 | 30/30 | 36/36 | 8/8 | 8/8 | 4/4 | 0 | 12527276 |

CSV: `pub_hid_tb/reports/2026-12-14_{public,hidden}_seed1_q25_summary.csv`. Input/output ở mục 5 vẫn là của lần chạy 2026-11-29, không ghi lại cho RTL mới.
