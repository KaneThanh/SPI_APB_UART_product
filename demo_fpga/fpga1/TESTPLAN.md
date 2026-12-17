# Testplan FPGA1 (IP UART trên DE2-115) — viết trước RTL

Nguồn: `docs/specs/APB_UART_Specification_vi.md` (main), `HANDOFF.md` mục 6.2 và 6.4, DE2-115 User Manual (bảng 4-1…4-18).

## Thiết kế cần kiểm

`fpga1_top` = PLL 50 → 25 MHz + đồng bộ reset + `tt_um_hust_apb_uart` (RTL `src/` của main, không sửa) + nối chân board.

| Chân board | Chiều | Nối với |
|---|---|---|
| CLOCK_50 (Y2) | vào | PLL → pclk 25 MHz |
| KEY[0] (M23) | vào, nhấn = 0 | reset IP (cùng `locked` của PLL) |
| SW[0] (AB28) | vào | `cts_n` IP = SW0 OR (PC RTS không bật) |
| UART_RXD (G12) | vào | `ui_in[0]` rx |
| UART_TXD (G9) | ra | `uo_out[0]` tx |
| UART_RTS (J13) | vào | RTS từ PC (mức chân khi PC bật RTS: tham số `RTS_ASSERTED_LEVEL`, mặc định 0, chờ đo trên board) |
| UART_CTS (G14) | ra | `uo_out[1]` rts_n |
| GPIO_IN[0] / [1] / [2] (JP5 GPIO[0..2]) | vào | spi_cs_n / spi_sclk / spi_mosi (`ui_in[2..4]`) |
| GPIO_OUT[3] | ra | spi_miso (`uo_out[2]`) |
| GPIO_OUT[4] / [5] / [6] / [7] | ra | tx_done / rx_done / parity_err / irq (`uo_out[3..6]`) |
| GPIO_NC[35:8] | thả nổi (Z) | không dùng |
| LEDG0 / 1 / 2 | ra | tx_done / rx_done / irq |
| LEDR0 / 1 / 2 | ra | parity_err / rts_n / cts_n (tín hiệu vào IP) |

## Môi trường mô phỏng

- Top thật (`fpga1_top`) với CLOCK_50 = 50 MHz và PLL thật (thư viện `altera_mf` của Questa).
- Peer UART trong testbench: gửi/nhận byte theo baud và khung chọn (115200: 1 bit = 8680 ns ≈ 217 chu kỳ 25 MHz).
- SPI master trong testbench: khung 7 byte, mode 0, MSB trước, SCLK 2 MHz (≤ pclk/10).
- Mỗi ca in PASS/FAIL; cuối in tổng. Chạy: `vsim -c` qua `sim/run_sim.sh` (Git Bash).

## Ca kiểm

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| T1 | Nhấn KEY0 (= 0) | UART_TXD = 1, UART_CTS (rts_n) = 1, GPIO7 irq = 0, LEDG0 tx_done = 1 trong reset | REQ-IO-02, H-01, H-20 (uo_out[3] = 1 khi reset) |
| T2 | Nhả KEY0, chờ PLL khoá + 2 chu kỳ | rts_n = 0 (UART_CTS = 0), tx_done = 1 (GPIO4, LEDG0) | H-01, H-02 (STAT reset 0x01) |
| T3 | Không cấu hình, peer gửi 0x15 khung **5N1** 115200 | rx_done = 1 (GPIO5, LEDG1), rts_n = 1 (UART_CTS, LEDR1) | CFG reset 0x00 = 5N1, BAUD reset 0x900D; H-17 |
| T4 | SPI đọc STAT (`04 00…`) | MISO B2–B5 = `00 00 00 03`, B6 = 0x00 | H-11, REQ-SPI-06 |
| T5 | SPI đọc RXDATA (`01 00…`) | MISO B5 = 0x15; sau đó rx_done = 0, rts_n = 0 | H-15, REQ-RX-08 |
| T6 | SPI ghi CFG = 0x03, TXDATA = 0x41, CTRL = 0x01; RTS PC bật, SW0 = 0 | UART_TXD phát 8N1 0x41: `0 1000 0010 1` (LSB trước), mỗi bit 8680 ns: từ sườn xuống start tới giữa stop bit = 9,5 bit = 82 460 ns ± 80 ns; tx_done 1 → 0 → 1 | H-14, H-05 |
| T7 | SW0 = 1, ghi TXDATA + start_tx | Không có khung trên UART_TXD trong 2 khung; LEDR2 = 1. Hạ SW0 = 0 → khung phát | H-16, cách C (HANDOFF 6.2) |
| T8 | SW0 = 0, PC RTS **không** bật (chân RTS = 1 với mức mặc định), start_tx | Không phát; bật RTS → phát | cách C |
| T9 | SPI ghi IER = 0x02, peer gửi 1 byte 8N1 | GPIO7 irq = 1, LEDG2 = 1; đọc RXDATA → irq = 0 | H-18 |
| T10 | Peer gửi 8N1 sai parity sau khi ghi CFG = 0x1B (8E1) | GPIO6 parity_err = 1, LEDR0 = 1; đọc RXDATA xoá | T-3.3.1 |
| T11 | Suốt mô phỏng | GPIO[35:8] = Z | chống tranh chấp dây với FPGA2 |
| T12 | SPI lệnh sai `90 00…` (cmd[6:4] ≠ 0) | B6 = 0x02 (cmd_err) | H-12, REQ-SPI-07 |

Không kiểm lại logic bên trong IP (đã có 87 ca + hidden); chỉ kiểm phần nối board, PLL, reset, cts_n.

## Lint

`verilator --lint-only -Wall` cho `fpga1_top.v` + `src/*.v` (PLL thay bằng mô hình rỗng khi lint, vì `altpll` là khối của Intel). Cổng GPIO tách thành GPIO_IN / GPIO_OUT / GPIO_NC: một bus `inout` chung làm verilator báo vòng tổ hợp giả (UNOPTFLAT).
