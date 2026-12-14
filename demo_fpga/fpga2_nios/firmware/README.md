# Firmware Nios V (FPGA2)

Điều khiển IP UART trên FPGA1 qua SPI, echo byte, hiển thị LED/HEX, nói chuyện với app PC qua JTAG UART (dòng `ST`, lệnh `CFG`/`BAUD`/`IER`/`ECHO`/`DUMP`).

| File | Vai trò |
|---|---|
| `main.c` | `app_init()` rồi `for(;;) app_step()` |
| `app.c` | Logic: nhận, echo, đổi cấu hình, lệnh JTAG, phím, LED/HEX, fault |
| `uart_ip.c/.h` | Khung SPI 7 byte, đọc/ghi thanh ghi IP |
| `display.c/.h` | Mã 7 đoạn, baud, khung |
| `hal.h` | Giao diện phần cứng |
| `hal_niosv.c` | Phần cứng thật (Nios V HAL) — **chỉ biên dịch trong BSP** |
| `test/` | IP giả + 24 ca kiểm (`TESTPLAN.md`) |

Thứ tự đọc: `hal.h` → `uart_ip.c` → `app.c` (từ `app_init`, `app_step`, rồi từng `service_*`) → `display.c` → `hal_niosv.c`.

## Test trên PC (không cần board)

```bash
gcc -std=c99 -Wall -Wextra -I. app.c uart_ip.c display.c test/mock_hw.c test/host_test.c -o host_test && ./host_test
```

## Platform Designer: đặt tên thành phần đúng như sau (hoặc sửa `#define` đầu `hal_niosv.c`)

| Tên | IP | Cấu hình |
|---|---|---|
| `spi_0` | SPI (3 Wire Serial) | Master, 1 slave, 8 bit, MSB trước, CPOL 0, CPHA 0, SCLK 2 MHz |
| `pio_gpio_in` | PIO | 4 bit vào (tx_done, rx_done, parity_err, irq) |
| `pio_ledr` / `pio_ledg` | PIO | 18 / 9 bit ra |
| `pio_hex_lo` / `pio_hex_hi` | PIO | 28 bit ra: HEX3–0 / HEX7–4, 7 bit mỗi số |
| `pio_sw` / `pio_key` | PIO | 18 / 4 bit vào |
| `jtag_uart_0` | JTAG UART | mặc định |

Thêm: Nios V/m, On-Chip RAM 64 KiB. `hal_ms()` dùng đồng hồ hệ thống HAL (mtime của Nios V).

## Đã cố ý khác HANDOFF (cần Nhật xác nhận)

- **HEX baud hiện `1152` thay `115.2`:** LED 7 đoạn DE2-115 không nối dấu chấm. Cũng vì vậy không làm được nhịp tim bằng dấu chấm HEX0.
- **TX chờ quá 2 s → chỉ gửi `EV`, không fault** (Nhật chốt): IP chờ cts_n là bình thường khi demo bắt tay luồng.
