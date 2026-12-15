# Testplan firmware Nios V (FPGA2) — viết từ spec và HANDOFF mục 6, trước khi viết code

Chạy trên PC, không cần board: `gcc -std=c99 -Wall -Wextra -I. app.c uart_ip.c display.c test/mock_hw.c test/host_test.c -o host_test && ./host_test`.
`test/mock_hw.c` là mô hình IP giả (thanh ghi, khung SPI, lỗi E1/E2/E4/E5, cmd_err, xoá cờ khi đọc RXDATA) và giả GPIO/LED/HEX/SW/KEY/JTAG/đồng hồ.

## Nguồn yêu cầu
- Khung SPI 7 byte (spec §SPI): B0 lệnh (bit 7 ghi, [6:4] = 000, [3:0] chỉ số thanh ghi), B1 turnaround, B2–B5 dữ liệu MSB trước, B6 MISO: [0] pslverr, [1] cmd_err.
- Chỉ số thanh ghi: 0 TXDATA, 1 RXDATA, 2 CFG, 3 CTRL, 4 STAT, 5 BAUD, 6 IER.
- Đọc RXDATA xoá rx_done, parity_err, frame_err, overrun (REQ-RX-08). Ghi CFG/BAUD khi bận bị từ chối (E4). BAUD div_int = 0 bị từ chối (E5).
- HANDOFF 6.1, 6.3, 6.5: vòng lặp không chặn, hàng đợi echo, FSM đổi cấu hình (chờ rảnh → ghi → đọc lại, timeout 2 s), TX kẹt 2 s, fault giữ đến reset, LED/HEX, dòng `ST`, lệnh JTAG.

## Ca kiểm

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| F1 | Đóng khung ghi BAUD 0x900D | MOSI `85 00 00 00 90 0D 00` | H-10 |
| F2 | Đóng khung đọc STAT; MISO `00 00 00 00 00 01 00` | MOSI `04 00 00 00 00 00 00`, giá trị 0x00000001 | H-11 |
| F3 | MISO B6 = 0x01 / 0x02 | pslverr / cmd_err | bảng B6 |
| I1 | app_init với IP vừa reset | IP có BAUD 0x900D, CFG 0x03, IER 0x07; không fault; có 1 dòng `ST` | HANDOFF 6.6 bước 0 |
| E1 | PC gửi 'A' (8N1 đúng), echo bật | TX đúng 'A'; đếm nhận 1, echo 1; LEDG7–0 = 0x41; RXDATA đã đọc (rx_done về 0) | 6.1 |
| E2 | Gửi 3 byte liên tiếp, TX chỉ xong từng byte một | Echo đủ 3 byte đúng thứ tự | hàng đợi echo |
| E3 | Echo tắt, gửi 'B' | Không ghi TXDATA; đếm nhận 1, echo 0 | lệnh `ECHO 0` |
| P1 | Byte có parity_err | đếm parity 1; LEDR2 (STAT[2]) sáng trong lần hiển thị đó | STAT bit 2 |
| P2 | Byte có frame_err và overrun | đếm frame 1, overrun 1 | STAT bit 6, 7 |
| C1 | Lệnh `CFG 1B` khi IP rảnh | IP có CFG 0x1B; dòng `ST` báo `cfg=1B` | 6.5 |
| C2 | `BAUD C0A2` khi IP đang bận (tx_done = 0), rảnh sau 500 ms | Chưa ghi khi bận; ghi sau khi rảnh; không fault | E4, FSM chờ rảnh |
| C3 | `CFG 1B` nhưng IP bận quá 2 s | fault (LEDR8) và giữ nguyên | timeout 2 s |
| C4 | `BAUD 9000` (div_int = 0) | IP từ chối (pslverr), đọc lại sai → fault; đếm pslverr ≥ 1; LEDR17 sáng | E5 |
| C5 | Lệnh sai `CFG ZZ`, `ABC` | Dòng `EV` báo lỗi, không ghi IP | giao thức |
| T1 | tx_done = 0 liên tục quá 2 s (IP chờ cts_n) | Đúng 1 dòng `EV`, **không** fault (Nhật chốt: IP chờ là bình thường) | 6.1, quyết định 14/12 |
| S1 | Lệnh `DUMP` | Đúng một dòng dạng `ST stat=HH rx=HH cfg=HH baud=HHHH ier=H pin=bbbb b6=HH n=a/b/c/d/e/f` | 6.5 |
| L1 | Lỗi SPI một lần | LEDR17 sáng, tắt sau ~500 ms | 6.3 |
| L2 | GPIO tx_done, rx_done, parity_err, irq | LEDR16/15/14/13 theo đúng chân | 6.3 |
| L3 | Echo bật / tắt | LEDG8 = 1 / 0 | 6.3 |
| H1 | SW1 = 0, BAUD 0x900D, CFG 0x03 | HEX7–4 hiện baud, HEX2–0 hiện `8n1` | 6.3 |
| H2 | SW1 = 1, đã nhận 2 byte, byte cuối 0x6F | HEX7–6 `02`, HEX1–0 `6F` | 6.3 |
| K1 | Nhấn KEY0 (giữ > 20 ms) | Số byte nhận về 0 | 6.3 |
| K2 | KEY0 dội < 20 ms | Không xoá | chống dội 20 ms |

## Bổ sung (sau thử board 14/12): JTAG không chặn, HOLD

Lỗi trên board: mỗi byte firmware in 1 dòng `ST` (~90 ký tự) mà FIFO JTAG 64 byte, PC rút chậm → `hal_jtag_puts` đứng chờ
vài ms → byte UART kế tiếp tới (0,5 ms ở 19200) đè nhau trong IP (overrun). Sửa: ghi JTAG không chặn qua bộ đệm vòng;
`ST` chỉ được đưa vào bộ đệm khi đủ chỗ, không thì giữ `dirty` để gửi bản mới nhất sau. HOLD: cố ý ngừng đọc RXDATA để demo overrun.

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| J1 | PC không rút JTAG (FIFO luôn đầy), gửi 5 byte cách 1 ms | Cả 5 byte echo, IP không overrun, firmware không đứng | sửa lỗi overrun |
| J2 | Sau J1, PC rút JTAG trở lại | Nhận được dòng `ST` mới nhất có `n=5/5/...` | không mất trạng thái |
| HD1 | Lệnh `HOLD 1`, gửi 'A' | Không đọc RXDATA: IP giữ rx_done = 1, đếm nhận 0 | demo overrun |
| HD2 | Đang HOLD, gửi thêm 'B' | IP overrun (spec: bỏ 'B', giữ 'A') | H-17 |
| HD3 | `HOLD 0` | Đọc ra 'A', đếm nhận 1, đếm overrun 1 | H-17 |
| HD4 | SW2 = 1 (không lệnh) | Như HOLD 1; HEX3 hiện `H`; dòng `ST` có `hold=1` | chọn bật trên board |

## Bổ sung 2: không dựa vào 4 dây trạng thái để điều khiển

Trên board, dây breadboard chân 5–8 chập chờn: STAT (SPI) báo tx_done = rx_done = 1 nhưng dây đọc 0 → Nios đọc trễ → overrun cả ở 9600.
Sửa: mỗi vòng đọc STAT qua SPI để quyết định đọc RXDATA / echo / đổi cấu hình; 4 dây chỉ để hiện LEDR16–13 và trường `pin=`.

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| W1 | 4 dây trạng thái hỏng (luôn đọc 0), gửi "hello" cách 1 ms | Echo đủ 5 byte, IP không overrun | sửa lỗi dây |
| W2 | 4 dây hỏng, IP rảnh | LEDR16 (dây tx_done) = 0 dù STAT tx_done = 1: đèn phản ánh đúng dây thật | chẩn đoán dây |

## Bổ sung 3 (14/12 tối, chờ duyệt): điều khiển theo dây, lưới STAT

Lý do: ở 115200 một ký tự dài 86,8 µs. Điều khiển theo STAT cần 4 khung SPI (STAT, RXDATA, TXDATA, CTRL) = 89,6 µs → luôn trễ,
overrun sau khoảng 10–15 byte liên tục (spec mục 13: khung 22,4 µs ở f_SCLK = 2,5 MHz). Theo dây: 3 khung = 67,2 µs, dư ~19,6 µs cho CPU.

Thiết kế cần kiểm:
- Đường nhanh: dây `rx_done` = 1 → đọc RXDATA; dây `tx_done` = 1 và hàng đợi còn byte → ghi TXDATA + CTRL. Không đọc STAT.
- `IER = 4` (chỉ err_ie): dây `irq` = 1 nghĩa là byte đang chờ có lỗi (parity, frame, overrun) → đọc STAT trước RXDATA để đếm lỗi.
- Lưới STAT: cứ 50 ms đọc STAT một lần; lệch với dây → `mis++`; STAT có `rx_done` / `tx_done` mà dây không báo → vẫn đọc byte / vẫn echo.
- Việc chậm (dòng `ST`, LED/HEX) chỉ chạy tối đa mỗi 20 ms, không chạy lại theo từng byte.
- Dòng `ST` thêm `mis=N tmax=U` (U = vòng lặp lâu nhất, µs, đo bằng `mcycle` trên board).

Mô hình test cần thêm (`mock_hw`): đồng hồ µs; mỗi khung SPI tốn `mock_frame_us` (mặc định 22,4 µs); PC gửi chuỗi theo lịch
(byte thứ k xong ở `t0 + k·T_char`); dây có thể kẹt 0 riêng từng chân (`mock_pin_stuck0`); đếm số khung theo loại thanh ghi.

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| R1 | 115200 (T_char 86,8 µs), 200 byte liên tục, dây tốt, khung 22,4 µs | Echo đủ 200 byte đúng thứ tự; IP không overrun; `n=200/200/0/0/0/0` | mục tiêu ≥ 115200 |
| R2 | Như R1 | Mỗi byte không lỗi tốn đúng 3 khung (RXDATA, TXDATA, CTRL), 0 khung STAT ngoài lưới | 67,2 µs < 86,8 µs |
| R3 | 9600, 19200, 38400, 57600: mỗi mức 100 byte liên tục | Echo đủ, không overrun | lỗi overrun ở 9600 |
| R4 | Đối chứng: R1 nhưng firmware buộc đọc STAT mỗi byte (4 khung) | Có overrun | chứng minh R1 bắt được lỗi |
| R5 | IP rảnh 1 s, dây tốt | Số khung SPI ≤ 1 lần đọc STAT mỗi 50 ms (~20 khung) | không polling SPI khi rảnh |
| Q1 | Byte có parity_err | Đọc STAT trước RXDATA; đếm parity 1 | dây irq, IER = 4 |
| Q2 | Byte có frame_err; rồi byte có overrun | Đếm frame 1, overrun 1 | STAT bit 6, 7 |
| Q3 | Sau init | IP có IER = 4 | thiết kế |
| N1 | Dây `rx_done` kẹt 0, PC gửi 'A' | Trong ≤ 60 ms vẫn đọc và echo 'A'; `mis` ≥ 1 | lưới STAT |
| N2 | Dây `tx_done` kẹt 0, hàng đợi có byte | Echo vẫn ra trong ≤ 60 ms mỗi byte; không treo | lưới STAT, lỗi 6 |
| N3 | Dây tốt, chạy 1 s | `mis=0` trong dòng `ST` | chẩn đoán dây |
| N4 | Cả 4 dây kẹt 0, gửi 'A', 'B' cách nhau 100 ms | Echo đủ 2 byte, không treo | lưới STAT |
| D1 | R1 (200 byte liên tục) | Số dòng `ST` in ra ≤ thời gian chạy / 20 ms + 2 | việc chậm không theo từng byte |
| D2 | Đổi trạng thái (nhận 1 byte) khi đang rảnh | Dòng `ST` mới xuất hiện trong ≤ 20 ms | app PC vẫn cập nhật nhanh |
| M1 | Dòng `ST` | Có trường `mis=` và `tmax=` | chẩn đoán trên board |

Ca cũ phải đổi theo thiết kế này (chờ Nhật duyệt trước khi sửa test):
- **I1**: IER sau init 0x07 → 0x04 (bật tx_done_ie/rx_done_ie làm dây irq luôn = 1, mất nghĩa "có lỗi").
- **W1** (dây hỏng, 5 byte cách 1 ms, không overrun): thiết kế mới cố ý tin dây, nên dây hỏng + byte dày sẽ overrun. Thay bằng N4 (byte thưa, không treo).
- **W2**: giữ nguyên.

Trên board (TESTPLAN_HW.md, khi có board): 9600 → 115200 dán `123123123` và chuỗi 200 byte; ghi `mis`, `tmax`, `n=`.
Đạt khi `mis=0`, `tmax` < 86,8 µs (một vòng gồm cả 3 khung SPI), overrun 0 ở mọi mức ≤ 115200.

### Bổ sung 3b (sau khi chạy mock thời gian, Nhật duyệt 14/12)

Mock cho thấy echo luôn chậm hơn nhận: IP không có FIFO phát, chỉ ghi TXDATA được khi `tx_done = 1` (E3), rồi ghi CTRL →
giữa 2 byte phát có ≥ 2 khung (44,8 µs). PC gửi liên tục ở 115200: echo ≈ 7 600 byte/s < nhận 11 520 byte/s, hàng đợi echo dài dần.
Phía **nhận** vẫn phải không overrun; echo đủ chỉ khi hàng đợi chưa tràn.

- R1, R3: thời gian chờ = n·(T_char + 60 µs) + 2 ms (đợi hàng đợi xả).
- Hàng đợi echo `QSIZE` 64 → 512 byte.
- Dòng `ST` thêm `drop=N`: số byte echo bị bỏ vì hàng đợi đầy.
- S1: `ier == 4` (theo I1).

| ID | Kích thích | Kỳ vọng | Nguồn |
|---|---|---|---|
| R6 | 115200, 9000 byte liên tục (nhiều hơn hàng đợi 8192, nhưng echo ngay trong vòng nhận nên hàng đợi không đầy) | Không overrun; `n=2328/…`; `drop=0` đọc được từ dòng ST (không có trường drop thì FAIL); firmware không treo | giới hạn không FIFO phát |

## Bổ sung 4 (14/12 khuya, Nhật duyệt): bỏ phép chia khỏi vòng lặp

Nios V/m build `-march=rv32i`: không có lệnh nhân/chia, mỗi `/` `%` (trừ chia lũy thừa 2) là hàm phần mềm.
- `hal_ms`: `alt_nticks()` đã đếm ms (`ALT_CPU_TICKS_PER_SEC = 1000`) → trả thẳng, `#error` nếu khác 1000.
- `tmax`: đo bằng chu kỳ thô (`hal_cycles`), chỉ đổi ra µs lúc in dòng ST.
- HEX: chữ số baud tính 1 lần khi BAUD đổi, lưu lại.
- Dòng ST/EV tự ghép, **mọi số là hex** (cả `n=`, `mis`, `tmax`, `drop`); app PC đọc hex (P1, P8, P11 bên app).
- Kiểm không cần board: `objdump` của `app.elf`, các hàm `app_step`, `service_*`, `print_st`, `hal_ms` không gọi `__udivsi3`, `__umodsi3`, `__udivdi3`, `__muldi3`.

| ID | Kích thích | Kỳ vọng |
|---|---|---|
| X1 | 12 byte | `n=C/C/0/0/0/0` |
| X2 | `BAUD C0A2` rồi `BAUD 900D` | HEX `96` rồi `1152` |
| X3 | `DUMP` | đuôi dòng `mis=0 tmax=<hex> drop=0 tslow=<hex> tspi=<hex> sum=0\n` |
| R1b, R6, S1 | như cũ | số đọc theo hex (`n=C8`, `n=2328`) |

## Bổ sung 5 (15/12, sau thử board): overrun không được đếm, tách tmax/tslow

Trên board 115200: PC gửi 372 byte, Nios nhận 367, mất đúng 5 ký tự lẻ (dấu hiệu overrun: IP giữ byte cũ, bỏ byte mới) nhưng `overrun` = 0.
Nguyên nhân: firmware quyết định đọc STAT theo dây irq **đọc ở đầu vòng**; byte thứ 2 tới sau đó → overrun, rồi đọc RXDATA xoá cờ → không đếm.
`tmax` cũ gộp cả vòng có việc chậm / lệnh PC (≈ 375–548 µs) nên app luôn báo đỏ.

| ID | Kích thích | Kỳ vọng |
|---|---|---|
| Q4 | Có byte `A` chờ; byte `B` tới ngay sau lần đọc dây đầu vòng | overrun được đếm: `n=1/1/0/0/1/0` |
| X4 | Hai lệnh `DUMP` (mỗi lệnh 4 khung = 89,6 µs) | `tslow` ≥ 89 µs; `tmax` (vòng nhanh) < 87 µs |
| X3 | `DUMP` | đuôi dòng `mis= tmax= drop= tslow= tspi= sum=` rồi xuống dòng |
| MS1 | Khung 24,9 µs; gửi `A` rồi `B` | `sum=83` (0x41 + 0x42) |
| MS2 | như MS1 | `tspi=18` (24 µs, 1 khung SPI) |
| MS3 | `boot` lại | `sum=0` |

## Bổ sung 6 (15/12): cổng echo theo ngân sách thời gian, QSIZE 8192

`echo_inline = 3 × tspi_us + 5 ≤ char_us` (char_us = nbits × (16·div_int + div_frac) / 25), tính lại trong `read_config` và mỗi lần chạy việc chậm.
Không đủ ngân sách: `service_tx` không echo khi `now − last_rx < T_QUIET_MS` (chờ RX yên).

| ID | Kích thích | Kỳ vọng |
|---|---|---|
| BG1 | 115200 8N1, khung 24,9 µs, CPU 2 µs; stream 400 byte | `overrun_count == 0`, `nsent == 400`, đúng thứ tự |
| BG2 | `BAUD D006`, khung 24,9 µs, CPU 2 µs; stream 400 byte ở 230400 | khi byte cuối vào IP: overrun 0, `nsent == 0`; sau 50 ms: `nsent == 400` đúng thứ tự, ST `n=190/190/` |
| BG3 | như BG2, stream 8200 byte | `overrun_count == 0`, `drop=8` (hàng đợi 8192) |
| BG4 | 115200, khung 22,4 µs, CPU 0 | echo ngay: `nsent > 0` trước khi stream xong, không overrun |
| BG5 | 115200, khung 30 µs (3×30+5 > 86) | lúc stream `nsent == 0`, overrun 0; sau 50 ms `nsent == 200` |
| BG6 | khung 24,9 µs, boot 115200 rồi `BAUD D006`, stream 200 byte ở 230400 | `overrun_count == 0` (ngân sách tính lại sau đổi BAUD) |
