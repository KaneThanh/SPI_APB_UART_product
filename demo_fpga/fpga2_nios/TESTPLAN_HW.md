# Testplan phần cứng FPGA2 (Nios V trên DE2-115) — viết trước RTL / Platform Designer

Phạm vi: hệ Platform Designer `nios_sys` + top `fpga2_top` + gán chân. Logic firmware đã có testplan riêng
(`firmware/TESTPLAN.md`, 24 ca chạy bằng gcc trên PC) — không lặp lại ở đây.
Nguồn: HANDOFF mục 6.3–6.4, `firmware/README.md` (tên thành phần), `firmware/hal_niosv.c` (cách dùng từng khối),
spec SPI (§SPI, REQ-SPI-01…11), DE2-115 User Manual.

## 1. Thiết kế cần kiểm

### Hệ `nios_sys` (Platform Designer, clock 50 MHz trực tiếp từ CLOCK_50)

| Tên (phải khớp `hal_niosv.c`) | IP | Cấu hình | Lý do |
|---|---|---|---|
| `cpu` | Nios V/m | reset vector = `onchip_ram` | CPU nhỏ nhất, đủ cho vòng lặp |
| `onchip_ram` | On-Chip Memory | 64 KiB | chứa .elf |
| `jtag_uart_0` | JTAG UART | mặc định | kênh với app PC |
| `spi_0` | SPI (3 Wire Serial) | master, 1 slave, 8 bit, MSB trước, CPOL 0, CPHA 0, **SCLK 2,5 MHz** (14/12 khuya, Nhật duyệt; trước là 2 MHz → thật 1,923 MHz) | 50 MHz / 20 = đúng 2,5 MHz = pclk/10, mức spec dùng để tính khung 22,4 µs. Kiểm: `actualClockRate` = 2500000 trong `nios_sys.sopcinfo`; `slowclock = slowcount == 4'h9` trong `nios_sys_spi_0.v` |
| `pio_gpio_in` | PIO vào | 4 bit: [0] tx_done, [1] rx_done, [2] parity_err, [3] irq | `hal.h` PIN_* |
| `pio_ledr` / `pio_ledg` | PIO ra | 18 / 9 bit | |
| `pio_hex_lo` / `pio_hex_hi` | PIO ra | 28 bit (HEX3–0 / HEX7–4, 7 bit mỗi số, firmware đã đảo mức) | |
| `pio_sw` / `pio_key` | PIO vào | 18 / 4 bit | |

### Top `fpga2_top`

| Chân board | Chiều | Nối với |
|---|---|---|
| CLOCK_50 | vào | clock `nios_sys` |
| KEY[3] | vào, nhấn = 0 | **reset Nios** (KEY0 đã dùng cho firmware: xoá số byte nhận) |
| KEY[3:0], SW[17:0] | vào | `pio_key`, `pio_sw` |
| GPIO_OUT[0] / [1] / [2] (JP5 GPIO[0..2]) | ra | `spi_0` SS_n[0] / SCLK / MOSI |
| GPIO_IN[3] | vào | `spi_0` MISO |
| GPIO_IN[4..7] | vào | `pio_gpio_in[0..3]` (tx_done, rx_done, parity_err, irq) |
| GPIO_NC[35:8] | Z | không dùng |
| LEDR[17:13], LEDR[8:0] | ra | `pio_ledr` cùng bit |
| LEDR[12] / [11] / [10] / [9] | ra | **RTL kéo dài xung** của cs_n (mức thấp) / sclk / mosi / miso, ~50 ms (firmware không ghi các bit này) |
| LEDG[8:0] | ra | `pio_ledg` |
| HEX0…HEX7 | ra | `pio_hex_lo` [6:0]=HEX0 … [27:21]=HEX3; `pio_hex_hi` tương tự HEX4…HEX7 |

Dây giữa 2 board: GPIO[0..7] nối thẳng chân cùng số (JP5 chân 1–8), GND chân 12. Hai đầu cùng 3,3 V (JP6).

## 2. Mức kiểm

| Mức | Kiểm gì | Cách |
|---|---|---|
| A. Mô phỏng RTL | `fpga2_top` (phần keo: gán chân, kéo dài xung, reset) | `nios_sys` thay bằng stub có cùng cổng; testbench lái cổng stub |
| B. Mô phỏng 2 board | `fpga2_top` (stub) nối dây với `fpga1_top` thật | testbench lái stub như SPI master: chứng minh dây chéo đúng chiều |
| C. Biên dịch | Platform Designer sinh hệ; Quartus fit; timing; BSP sinh `system.h` có đủ tên | đọc báo cáo, `grep` `system.h` |
| D. Trên board | khởi động thật, theo thứ tự từ dễ đến khó | danh sách B1…B8 |

## 3. Ca kiểm

### A. Mô phỏng `fpga2_top` (stub thay `nios_sys`)

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| A1 | Stub đặt ss_n = 0, sclk, mosi | GPIO_OUT[0..2] theo đúng; GPIO_IN[3] → miso của stub | bảng chân |
| A2 | GPIO_IN[4..7] = 1010 | `pio_gpio_in` của stub = 4'b0101 đúng thứ tự (tx_done = bit 0) | `hal.h` |
| A3 | Stub ghi ledr = 0x3FFFF | LEDR[17:13], [8:0] sáng; LEDR[12:9] **không** theo PIO | firmware không lái 12:9 |
| A4 | Một xung sclk 250 ns | LEDR11 sáng ≥ 40 ms rồi tắt (≤ 60 ms) | HANDOFF 6.3 (~50 ms) |
| A5 | cs_n thấp một khung 28 µs | LEDR12 sáng ~50 ms | 6.3 |
| A6 | Nhấn KEY3 | reset_n của stub = 0; nhả → 1 (đồng bộ theo clock) | quyết định KEY3 |
| A7 | Stub ghi hex_lo = 7 bit cho HEX0 | chân HEX0[6:0] = đúng giá trị (không đảo thêm) | firmware đã đảo |
| A8 | Suốt mô phỏng | GPIO_NC = Z | tránh chập dây |

### B. Mô phỏng 2 board (`fpga2_top` stub ↔ `fpga1_top` thật)

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| B1 | Stub gửi khung đọc STAT `04 00 00 00 00 00 00` (mode 0, 2,5 MHz) | Stub nhận `00 00 00 00 00 01 00` | H-11 |
| B2 | Peer UART gửi 0x41 5N1 vào FPGA1 | `pio_gpio_in` bit 1 (rx_done) = 1 qua dây GPIO5 | dây chéo |
| B3 | Stub ghi BAUD 0x900D | B6 = 0x00 | H-10 |

### C. Biên dịch

| ID | Kỳ vọng |
|---|---|
| C1 | Platform Designer sinh hệ không lỗi; `system.h` có `SPI_0_BASE`, `PIO_GPIO_IN_BASE`, `PIO_LEDR_BASE`, `PIO_LEDG_BASE`, `PIO_HEX_LO_BASE`, `PIO_HEX_HI_BASE`, `PIO_SW_BASE`, `PIO_KEY_BASE`, `JTAG_UART_0_BASE` |
| C2 | Quartus fit 0 lỗi; timing dương mọi corner |
| C3 | Firmware biên dịch với BSP thật (`hal_niosv.c` + `app.c` …) 0 lỗi, `.elf` vừa 64 KiB |

### D. Trên board (thứ tự khởi động)

| ID | Việc | Đạt khi |
|---|---|---|
| D1 | Nạp `fpga2.sof` + chương trình chỉ in "hello" | `juart-terminal` thấy chữ |
| D2 | Firmware thật, chưa nối FPGA1 | Có dòng `ST`; `b6` = 00 hoặc lỗi được báo (không treo) |
| D3 | Nối dây với FPGA1 (đã nạp), `DUMP` | `cfg=03 baud=900D ier=7` (HANDOFF 6.6 bước 0) |
| D4 | Gửi 'A' từ app | Echo về PC; HEX1–0 `41` (SW1 = 1); LEDR12–9 nháy |
| D5 | Gạt SW1 | HEX đổi giữa baud/khung và số byte/byte cuối |
| D6 | Nhấn KEY0 | Số byte nhận về 00 |
| D7 | Nhấn KEY3 | Nios khởi động lại, in lại dòng `ST` đầu |
| D8 | Kịch bản 6.6 bước 1–5 | Như HANDOFF |

## 4. Đã cố ý khác HANDOFF

- Reset Nios dùng **KEY3** (HANDOFF giao KEY0 cho xoá bộ đếm).
- Từ firmware README: HEX hiện `1152` thay `115.2` (DE2-115 không nối dấu chấm), nên không có nhịp tim dấu chấm.

## Bổ sung (14/12 khuya): SPI 2,5 MHz, firmware -O2

Lý do: SCLK thật 1,923 MHz → khung 56 bit = 29,1 µs; 3 khung/byte = 87,4 µs > 86,8 µs (1 ký tự 115200). Khung SPI giữ nguyên theo spec, chỉ đổi tần số.

| ID | Kiểm | Kỳ vọng |
|---|---|---|
| K1 | `nios_sys.sopcinfo` sau khi sinh lại | `targetClockRate` = `actualClockRate` = 2500000 |
| K2 | `nios_sys/synthesis/submodules/nios_sys_spi_0.v` | `slowclock = slowcount == 4'h9` (nửa chu kỳ 10 × 20 ns) |
| K3 | Biên dịch Quartus | có `fpga2.sof` mới; slack setup/hold mọi clock ≥ 0 |
| K4 | `app/build/CMakeCache.txt`, cờ biên dịch | `CMAKE_BUILD_TYPE=Release`, cờ C có `-O2` |
| K5 | Host test, sim test, self-test app | vẫn PASS (mock đã dùng khung 22,4 µs = 2,5 MHz) |
| K6 | Trên board | đo SCLK = 2,5 MHz (máy hiện sóng / LA); `tmax` trong khung Chẩn đoán |
