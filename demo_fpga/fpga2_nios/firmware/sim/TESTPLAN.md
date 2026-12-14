# Testplan board_sim — giả lập 2 board cho app PC (viết trước code)

`board_sim.exe` thay cả 2 board: firmware thật (`app.c`) chạy trên mô hình IP (`test/mock_hw.c`) theo thời gian thật.
App nối 2 đường như với board:
- **JTAG**: app chạy `board_sim.exe` thay cho `juart-terminal` (stdin = lệnh, stdout = dòng `ST`/`EV`).
- **UART**: app nối TCP `127.0.0.1:5000` thay cho COM.

Build và test (Git Bash, thư mục `firmware`):
```bash
gcc -std=c99 -Wall -Wextra -I. app.c uart_ip.c display.c test/mock_hw.c sim/sim_core.c sim/sim_test.c -o /tmp/st && /tmp/st
gcc -std=c99 -O2 -Wall -Wextra -I. app.c uart_ip.c display.c test/mock_hw.c sim/sim_core.c sim/board_sim.c -lws2_32 -lwinmm -static -o sim/board_sim.exe
```
Dùng: app chọn cổng **SIM (giả lập)** (ô kênh Nios tự đổi sang `board_sim.exe`) → Kết nối Nios → Kết nối COM.

Không giả lập: tốc độ CPU thật của Nios (chỉ tham số `cpu_us`), chip RS-232, LED/HEX/SW/KEY của board.

## Giao thức TCP (thay dây RS-232)

| Chiều | Gói | Nghĩa |
|---|---|---|
| app → sim | `'D' b` | PC phát 1 byte |
| app → sim | `'F' baud(4 byte, little-endian) cfg flow` | Khung bên PC: baud, CFG cùng định dạng thanh ghi IP, flow = 1 khi bật bắt tay RTS/CTS |
| app → sim | `'R' 0/1` | PC RTS (→ cts_n của IP), dùng khi không bắt tay |
| sim → app | `'D' b` | Byte IP phát tới PC |
| sim → app | `'C' 0/1` | PC CTS = 1 khi `rts_n` IP = 0 (IP còn chỗ) |

## Mô hình đường truyền (theo cách UART lấy mẫu, spec mục RX)

- Byte PC phát chiếm đúng 1 ký tự theo khung **PC** (start + data + parity + stop). Byte xong mới vào IP.
- Khung khớp (cùng số bit, cùng parity, baud lệch ≤ 3 %): IP nhận đúng.
- Baud lệch > 3 % hoặc số bit data khác: IP nhận byte sai, `frame_err` = 1.
- Cùng bit/baud, PC có parity, IP không: IP đọc bit parity của PC làm bit stop → bit đó = 0 thì `frame_err`.
- IP có parity, PC không: IP đọc bit stop (= 1) làm bit parity → sai thì `parity_err`.
- Cả hai có parity nhưng khác loại (E/O): `parity_err`.
- IP `rx_dis` (CFG bit 6): byte bị bỏ.
- Chiều IP → PC khung không khớp: app nhận `'?'` (giống `SerialPort.ParityReplace`).
- `rts_n` IP = `rx_done` OR `rx_dis`. Bắt tay bật: PC dừng khi CTS tắt nhưng **trễ 1 byte** (giống CH340).
- `cts_n` IP = PC RTS tắt (không bắt tay): IP giữ byte phát, chưa phát.
- Byte IP phát tới PC khi phát xong (sau 1 ký tự), không phải lúc ghi CTRL.

## Ca kiểm (`sim/sim_test.c`, chạy trong thời gian ảo, không cần socket)

| ID | Kích thích | Kỳ vọng |
|---|---|---|
| G1 | Khởi động | JTAG có dòng `ST` với `ier=4`, `baud=900D`, `cfg=03` |
| G2 | PC 115200 8N1 gửi `'A'` | PC nhận `'A'` |
| G3 | PC gửi `hello` một lần (TCP gộp) | Byte vào IP cách nhau đúng 1 ký tự; PC nhận `hello`; overrun 0 |
| G4 | PC gửi 10 byte ở 9600 | Byte cuối vào IP không sớm hơn 10 × 1041,7 µs |
| L1 | PC 8E1, IP 8N1, gửi `'A'` (parity chẵn = 0) | `frame_err` được đếm (`n=…/…/0/1/…`) |
| L2 | PC 8N1, IP 8E1 (lệnh `CFG 1B`), gửi `'A'` | `parity_err` được đếm |
| L3 | PC 9600, IP 115200, gửi `'A'` | `frame_err` được đếm |
| L4 | PC 8E1, IP 8N1, IP echo | PC nhận `'?'` |
| H1 | Bắt tay bật, `HOLD 1`, PC gửi `ABC` | IP giữ `A`; `B` lố vào → overrun 1; `C` chưa gửi; CTS = 0 |
| H2 | Tiếp H1, `HOLD 0` | `A` được đọc; CTS = 1; `C` vào IP và echo; PC nhận `A`, `C` |
| H3 | Không bắt tay, PC RTS = 0, PC gửi `'A'` | IP nhận, nhưng echo chưa ra PC; RTS = 1 thì PC nhận `'A'` |
| W1 | `stuck = 2` (dây rx_done kẹt 0), gửi `'A'` | Vẫn echo `'A'` (lưới STAT); dòng `ST` có `mis` ≥ 1 |
| C1 | `cpu_us = 100`, PC gửi 50 byte ở 115200 | Có overrun; `tmax` > 87 |
| C2 | `cpu_us = 5`, như C1 | Overrun 0 |
| J1 | Gửi 60 lệnh `DUMP` (> 256 ký tự tổng) | Lệnh cuối vẫn được xử lý (mock cũ hết chỗ sau 256 ký tự) |
| P1 | Bộ tách gói app → sim nhận gói bị cắt đôi (`'F'` 7 byte chia 3 + 4) | Tách đúng 1 gói F |

App (`pc_app/SelfTest.cs`): mã hoá gói `'D'`, `'F'`, `'R'`; tách gói sim → app khi bị cắt đôi.
