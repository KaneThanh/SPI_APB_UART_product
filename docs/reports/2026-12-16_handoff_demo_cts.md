# Handoff: demo APB-UART mất byte ở 460800 và 921600

Ngày 2026-12-16. Viết cho phiên làm việc sau. Plan của demo: [demo-stm32-app-plan.md](../plans/demo-stm32-app-plan.md).

## 1. Tóm tắt

**Chiều PC → IP mất 70–85% byte ở 460800 và 921600, vì PC không dừng gửi khi IP báo bận (`rts_n` = 1).** Tín hiệu bận đã tới PC, nhưng bộ phát của cổng COM không làm theo. Nghi ngờ số 1 là app chưa mở cổng COM với `rtscts=True`. **Chưa xác nhận**: chưa ai xem mã app hoặc in `ser.rtscts`.

Không có bằng chứng lỗi ở IP, dây hay mức TTL. Không cần sửa RTL.

**Việc kế tiếp:** lấy câu trả lời cho câu hỏi 1 ở mục 5.

## 2. Hệ thống

```
PC app ─USB─ FT232RL ─ TX, RX, CTS ─ FPGA (IP) ─ SPI 2,25 MHz ─ STM32F103 ─USB CDC─ PC app
```

- Chiều A: PC → FT232RL → IP → STM32 → PC. Chiều B: ngược lại. Đo một phía bằng UART, phía kia bằng USB của STM32.
- `rts_n` của IP nối vào CTS của FT232RL. `cts_n` của IP là SW0 trên FPGA. LEDR1 = `rts_n`.
- IP chỉ giữ 1 byte chưa đọc. Một khung SPI mất 24,9 µs, dài hơn một byte ở 460800 (21,7 µs) và 921600 (10,9 µs). Vì vậy từ 460800, PC **bắt buộc** phải dừng theo `rts_n` từng byte. Tới 230400 thì không cần.
- Người làm demo giữ mã firmware, app và top FPGA. Repo này **không có** các mã đó.

## 3. Số đo nhận được

8N1, SCLK 2250 kHz, mỗi lần khoảng 10 s. `bit_err`, `goi_mat`, `parity`, `frame` đều bằng 0 ở mọi hàng.

| Baud | RTS | A gửi / nhận (byte) | A (B/s) | B gửi = nhận (byte) | B (B/s) | Overrun |
|---:|---:|---:|---:|---:|---:|---:|
| 2400 | 0 | 2560 / 2560 | 240 | 3200 | 237 | 0 |
| 4800 | 0 | 4928 / 4928 | 480 | 5600 | 467 | 0 |
| 9600 | 0 | 9792 / 9792 | 962 | 10000 | 909 | 0 |
| 19200 | 0 | 19584 / 19584 | 1924 | 18000 | 1717 | 0 |
| 38400 | 0 | 39168 / 39168 | 3842 | 31600 | 3074 | 0 |
| 57600 | 0 | 58752 / 58752 | 5772 | 42000 | 4129 | 0 |
| 115200 | 0 | 117376 / 117376 | 11519 | 58600 | 5779 | 0 |
| 230400 | 0 | 229824 / 229824 | 22552 | 40000 | 3926 | 0 |
| 460800 | 1 | 246976 / **74553** | 6725 | 47800 | 4758 | 64952 |
| 921600 | 1 | 359808 / **55532** | 5275 | 59800 | 5952 | 52088 |

Ở chiều A, hai baud cuối, app báo "không khóa được gói" và `bits` = 0, nên không có BER.

## 4. Các phép thử đã làm

Kết quả do người đo báo lại qua người dùng.

| Phép thử | Kết quả | Suy ra |
|---|---|---|
| 1. 115200, bật RTS/CTS, HOLD RX, gửi 100 byte liền, chờ 1 s, bỏ HOLD | Chỉ nhận **1 byte** | PC không dừng khi `rts_n` = 1. 99 byte bị IP bỏ |
| 2. 921600, gửi từng byte, cách nhau ≥ 2 ms, khoảng 5000 byte | Đúng hết | Dây, mức 3,3 V và IP nhận tốt ở 921600 khi các byte cách nhau |
| 3. HOLD RX, gửi 1 byte, xem đèn | LEDR1 sáng, đèn PC CTS **đỏ** | IP báo bận đúng, tín hiệu tới được PC. Dây CTS đúng |

Vì sao loại giả thuyết "giới hạn mạch TTL": phép thử 2 đúng hết, `frame` = 0 ở mọi hàng, và chiều B ở 921600 không sai bit nào trong 478 208 bit. Phép thử 2 chưa kiểm việc gửi liên tục ở baud cao; lần đo lại sau khi sửa CTS sẽ kiểm phần này.

## 5. Câu hỏi cần người làm demo trả lời

**Về lỗi CTS (ưu tiên):**

1. In `ser.rtscts` ngay trước khi gửi: `True` hay `False`?
2. Ở phép thử 1, ô RTS/CTS trên app có thật sự bật không? Bảng đo ghi `rts = 0` ở 115200, nên app có thể tự tắt ở baud này.
3. Ô RTS/CTS có truyền giá trị xuống `serial.Serial(..., rtscts=...)`, hay chỉ ghi vào cột `rts` của CSV?
4. Nút "Áp dụng" hoặc chỗ đổi baud có mở lại cổng và đặt `rtscts` về `False` không?
5. Nếu `ser.rtscts` = `True` mà vẫn chỉ nhận 1 byte: FT232RL là chip thật hay nhái, dùng driver nào? Xin đoạn mã mở cổng và gửi dữ liệu.

**Về bảng đo:**

6. Mỗi cặp A/B được đo riêng hay **song công**? Nghi là song công, vì hai hàng của cùng baud có chung thời lượng và chung `overrun`.
7. Khoảng nghỉ giữa hai khung SPI (CS lên đến CS xuống) đo bằng máy hiện sóng là bao nhiêu?
8. `rx_lat_max_us` và `rx_drop` của STM32 là bao nhiêu?

### Đoạn mã kiểm tra độc lập với app

Ngắt FT232RL trong app, giữ kết nối STM32. IP ở 115200 8N1, bật HOLD RX.

```python
import serial, time
s = serial.Serial("COM5", 115200, rtscts=True, write_timeout=2)  # đổi đúng cổng
print("rtscts", s.rtscts, "| CTS truoc:", s.cts)   # mong đợi: True | True
s.write(b"A"); time.sleep(0.2)
print("CTS sau 1 byte:", s.cts)                    # mong đợi: False
s.write(bytes(range(100)))
input("Bo HOLD RX, xem man hinh 4, roi Enter")     # mong đợi: đủ 101 byte
s.close()
```

CTS tích cực mức thấp: đèn đỏ, chân ở mức 1 và `s.cts` = `False` là cùng một trạng thái "không được gửi".

| Kết quả | Chỗ lỗi | Cách sửa |
|---|---|---|
| Đủ 101 byte | App | Mở cổng với `rtscts=True` ở mọi chỗ, kể cả "Áp dụng" |
| Thiếu vài byte | FT232RL gửi lố sau khi CTS báo dừng | Thử PC 8N2 (IP vẫn 8N1), rồi thay bằng STM32F103 thứ hai làm cầu USB–UART có CTS phần cứng |
| Chỉ 1 byte | Driver hoặc module FT232RL | Đổi module hoặc driver, hoặc dùng STM32F103 thứ hai |

Datasheet FT232R không ghi số ký tự gửi thêm sau khi CTS báo dừng. Có người dùng báo adapter FTDI gửi thêm một hoặc vài ký tự.

## 6. Vấn đề thứ hai: chiều B chậm

Không liên quan tới CTS. Dữ liệu chiều B đúng hoàn toàn. Nếu bảng là đo song công (câu hỏi 6), số đo khớp với mô phỏng khi firmware nghỉ khoảng **7–10 µs** giữa hai khung SPI. Mục tiêu trong plan là ≤ 3 µs.

| Baud | B đo được (B/s) | B mô phỏng, nghỉ 8 µs | B mô phỏng, nghỉ 3 µs |
|---:|---:|---:|---:|
| 57600 | 4129 | 4180 | 4314 |
| 115200 | 5779 | 5749 | 6385 |
| 230400 | 3926 | 3482 | 6111 |

Đây là suy luận từ mô phỏng, chưa đo trên board. Hướng sửa: bỏ hàm HAL trong ngắt, dùng LL hoặc ghi thẳng thanh ghi, bật `-O2`.

## 7. Lỗi trong app và bảng đo

- `goi_mat` = 0 khi không khóa được gói là sai. Phải tính gói gửi − gói nhận đúng: khoảng 3859 gói ở 460800 và 5622 gói ở 921600.
- `thoi_luong_s` là thời gian cài đặt, không phải thời gian truyền thật: 2560 byte / 10 s vượt trần 240 B/s của 2400 baud.
- Thiếu cột: chế độ đo (A, B, song công), số byte mất, `rx_bytes`, `rx_drop`, `rx_lat_max_us`.
- `overrun` là số **lần** báo cờ, không phải số byte mất. IP bỏ byte **mới** và giữ byte cũ.
- `sclk_khz` là xung SPI, không phải clock hệ thống. IP chạy 25 MHz.

## 8. Việc còn lại

- [ ] Lấy câu trả lời ở mục 5, sửa CTS.
- [ ] Làm lại phép thử 1 ở 115200, rồi 921600. Phải nhận đủ 100 byte.
- [ ] Đo lại 460800 và 921600: riêng A, riêng B, rồi song công.
- [ ] Giảm khoảng nghỉ giữa hai khung SPI, đo lại chiều B.
- [ ] Đo các khung khác 8N1, phép thử cố ý gây lỗi, và một lần chạy dài. 10 giây chỉ chứng minh được BER < 1,6·10⁻⁶.
- [ ] **Sửa plan mục 5.2:** cột song công của chiều B quá cao, vì phép mô phỏng cũ tính cả đoạn TX chạy một mình sau khi RX kết thúc. Số đúng khi firmware nghỉ 3 µs đến 1 µs: 6 390–6 580 B/s ở 115200 và 6 110–7 310 B/s ở 230400. Các cột A riêng, B riêng và hai hàng 460800, 921600 không đổi.

## 9. Chạy lại mô phỏng

Testbench nằm ngoài repo, trên máy của chủ dự án: `~/Workspace/SPI_APB_UART_demo_sim/`.

```bash
cd ~/Workspace/SPI_APB_UART_demo_sim
iverilog -g2012 -o f4 f4.sv ../SPI_APB_UART_product/src/*.v
./f4 +MODE=3 +BR=230400 +B=D006 +RTS=0 +FAIR=0 +OH=8000 +N=1000   # song công, OH = khoảng nghỉ (ns)
```

| File | Dùng để |
|---|---|
| `f4.sv` | Song công ổn định, SCLK 2,25 MHz. Ở 460800 trở lên đặt `+RTS=1 +FAIR=1` |
| `f103.sv` | `+MODE=0` in các khung SPI mẫu. `MODE=1` chỉ RX, `MODE=2` chỉ TX |
| `fi.sv` | `+MODE=0`: overrun khi HOLD, BREAK, lệch stop bit, ngắt |
| `rx.sv` | RX liên tục với SCLK 2,5 MHz, có hoặc không RTS |
