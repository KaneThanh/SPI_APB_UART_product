# Kịch bản demo APB-UART: STM32F103 + FPGA DE2-115 + app PC (bản 2, 17/12/2026)

Bản này thay bản 1 (lưu ở `kich_ban_demo_stm32_v1.md`). Khác bản 1:
- **Ngưỡng theo giới hạn thật đã đo trên board**, không theo số mô phỏng của kế hoạch khi số đó không đạt được về vật lý (giải thích ở mục 1.3).
- Mỗi kịch bản có dòng **"Vì sao"** giải thích bằng lời thường và dòng **"Nói khi demo"**.
- Chia hai phần: **Phần A – demo chính** (khoảng 25 phút, cho người xem) và **Phần B – kiểm đầy đủ** (phủ 115 checkpoint `Veri_spec`, chạy trước hoặc khi được hỏi).

Nguồn: spec `APB_UART_Specification.md`, `UART_APB_VerificationSpecification.xlsx` (sheet `Veri_spec`), kế hoạch `docs/demo-stm32-app-plan.md`, số đo trên board 16–17/12.

---

## 1. Hiểu nhanh hệ thống

### 1.1. Đường đi của dữ liệu

```
               Chiều A: PC gửi ─────────────────────────────────────►  STM32 nhận
PC app ──USB── FT232RL ──UART── [ IP UART trên FPGA ] ──SPI── STM32F103 ──USB── PC app
               Chiều B: PC nhận ◄─────────────────────────────────────  STM32 gửi
```
- **IP UART** chỉ có **1 byte đệm nhận** và **không có bộ đệm phát**. Đây là điểm quyết định mọi giới hạn tốc độ.
- STM32 đọc/ghi thanh ghi của IP bằng **khung SPI 56 bit** (7 byte). Mỗi khung mất khoảng **33 µs** (26,4 µs truyền + 6,4 µs xử lý ngắt).
- App so dữ liệu nhận với dữ liệu biết trước nên **đếm được từng bit sai** và **tách được byte mất** khỏi lỗi bit.

### 1.2. Bốn màn hình của app

| Màn hình | Nội dung |
|---|---|
| ① UART: PC gửi | byte PC đẩy vào chân `rx` của IP |
| ② UART: PC nhận | byte IP phát ra chân `tx` |
| ③ STM32 gửi | dữ liệu TX và **lệnh thanh ghi kèm 7 byte SPI** |
| ④ STM32 nhận | byte STM32 đọc từ RXDATA, **trả lời lệnh kèm 7 byte MISO**, dòng `LỖI RX` |

Hàng trên là chiều A (① → ④), hàng dưới là chiều B (③ → ②).

### 1.3. Giới hạn thật (đã đo) – đọc trước khi demo

| Giới hạn | Con số | Vì sao |
|---|---|---|
| Chiều A (PC → STM32) | tối đa ≈ **30 000 B/s** | mỗi byte nhận cần 1 khung SPI ≈ 33 µs |
| Chiều B (STM32 → PC), mỗi byte | **1 ký tự + ≈ 59 µs** | IP không có bộ đệm phát: phải chờ phát xong rồi mới tốn 2 khung SPI (ghi TXDATA, ghi start_tx) |
| Song công | chiều B bị RX chen | luật firmware: không bật RTS thì luôn đọc RX trước để không mất byte |
| SCLK | **2,25 MHz** (spec cho ≤ 2,5 MHz) | STM32 chia lũy thừa 2 từ 72 MHz; USB bắt SYSCLK 48/72 MHz nên không ra đúng 2,5 MHz |
| RTS/CTS với module FT232RL | **không có tác dụng** | đã chứng minh ở mức chip: CTS báo dừng mà chip vẫn phát hết 3 000 byte trong 0,25 s (gần như chắc chip nhái) |
| Hệ quả | chiều A chỉ **không mất byte tới 230400** | 460800/921600 PC gửi nhanh hơn 30 000 B/s mà không dừng được → overrun |

**Không phải lỗi của IP:** ở 921600 chiều B truyền 145 200 byte không sai bit nào, nên bộ phát và bộ chia baud của IP chạy đúng; nếu đọc IP thẳng qua APB (80 ns/lần) thì 921600 dư sức. Giới hạn nằm ở cầu SPI và module FT232RL.

### 1.4. Bảng tra nhanh

| Ở đâu | Ý nghĩa |
|---|---|
| FPGA LEDG0 / LEDG1 / LEDG2 | tx_done (IP rảnh) / rx_done (có byte chờ) / irq |
| FPGA LEDR0 / LEDR1 / LEDR2 | parity_err / rts_n (1 = IP đầy) / cts_n (= SW0) |
| FPGA SW0 / KEY0 | 1 = cấm IP phát / reset IP |
| App đèn rx_done, tx_done, irq, parity | 4 chân trạng thái STM32 đọc (10 lần/giây) |
| App đèn **PC CTS** | xanh: IP sẵn sàng nhận; đỏ: IP đầy |
| MISO byte cuối (B6) | `00` OK; `01` lỗi APB (E1–E5); `02` lệnh sai (cmd_err) |
| STAT 0x01 / 0x03 / 0x07 / 0x43 / 0x83 | rảnh / có byte chờ / byte lỗi parity / byte lỗi frame / overrun |

Khung SPI: byte 0 = `{bit 7 ghi=1/đọc=0, 000, địa chỉ}`, byte 2–5 = dữ liệu, byte 6 = 00. Địa chỉ: 0 TXDATA, 1 RXDATA, 2 CFG, 3 CTRL, 4 STAT, 5 BAUD, 6 IER.

---

## 2. Chuẩn bị (làm theo thứ tự)

1. Nạp FPGA `demo_stm32/fpga/quartus/output_files/demo_stm32.sof` → LEDG0 sáng.
2. Firmware STM32 đã nạp sẵn (bản có kéo PA12: nạp/reset không cần rút cáp USB).
3. Dây (chỉ tín hiệu + GND, **không nối nguồn giữa các board**, JP6 = 3,3 V, jumper FT232RL = 3,3 V):

| Từ | JP5 | Tín hiệu IP |
|---|---|---|
| STM32 PA4 / PA5 / PA7 / PA6 | 1 / 2 / 3 / 4 | cs_n / sclk / mosi / miso |
| STM32 PB1 / PB0 / PB11 / PB10 | 5 / 6 / 7 / 8 | tx_done / rx_done / parity_err / irq |
| FT232RL TX / RX / CTS | 14 / 15 / 16 | rx / tx / rts_n |
| GND (cả hai) | 12 hoặc 30 | GND |

4. Mở app **bản Python mới nhất** (không dùng `dist\UartDemo.exe` cũ):
   ```powershell
   python demo_stm32/app/main.py
   ```
5. FT232RL chọn COM11 → Kết nối; STM32 chọn COM10 → Kết nối. Thanh trạng thái: `STM32: giao thức v1, SCLK 2250 kHz, hàng đợi TX 1024 byte`.
6. **Cấu hình chuẩn:** 115200 / 8 / N / 1, **RTS/CTS bỏ tick** → **Áp dụng cho PC + IP** → badge xanh "PC = IP ✔".
7. File thử có sẵn trong `demo_stm32/data/`: `demo_1k.txt` (1 000 B), `demo_2k.txt` (2 048 B), `demo_10k.txt` (10 000 B), nội dung `0123456789…`.

**Lưu ý chung:** sau bước nào ghi CFG/BAUD/IER/soft reset bằng tay, badge đỏ là đúng; bấm lại **Áp dụng**. Muốn đọc RXDATA bằng tay phải bật **HOLD RX** trước, không thì ④ ghi "TỪ CHỐI" (firmware đang tự đọc).

---

## Phần A. Demo chính (khoảng 25 phút)

Mỗi bước: **Làm → Thấy gì → Nói gì**. Đánh dấu ✔ khi đúng.

### A1. Kết nối và cấu hình (2 phút)
- **Làm:** Kết nối hai cổng, chọn 115200 8N1, **Áp dụng**.
- **Thấy:** ③ hiện 3 lệnh ghi CFG, BAUD, IER và 3 lệnh đọc lại, ④ mọi dòng MISO byte cuối `00`; badge "PC = IP ✔".
- **Nói:** "App cấu hình cả hai đầu: PC (FT232RL) và IP (qua SPI). Mỗi lệnh đều ghi rồi đọc lại để chắc IP đã nhận đúng."
- [ ] ✔

### A2. Truyền chữ hai chiều (2 phút)
- **Làm:** ① gõ `Hello` → Gửi; ③ gõ `World` → Gửi; ① **File** → `demo_2k.txt`.
- **Thấy:** ④ `Hello`; ② `World`; ④ nhận đủ chuỗi tới `…01234567`, không có dòng `LỖI RX`.
- **Nói:** "Chiều A: PC → chân rx của IP → STM32 đọc qua SPI. Chiều B: STM32 ghi qua SPI → chân tx của IP → PC. Bên PC là UART thương mại nên nó giải mã đúng nghĩa là khung UART của IP đúng chuẩn."
- [ ] ✔

### A3. Nhìn thấy khung SPI (2 phút)
- **Làm:** tick **Hiện khung USB**; bấm **Đọc STAT**; gõ khung tự nhập `10 00 00 00 00 00 00` → Gửi khung SPI.
- **Thấy:** ③ `USB A5 03 … 04 00 00 00 00 00 00 …` và `SPI 04 00 00 00 00 00 00`; ④ `STAT = 0x01: tx_done  SPI 00 00 00 00 00 01 00`. Khung `10 …` → ④ `LỖI cmd_err`, MISO cuối `02`.
- **Nói:** "Lệnh đi qua hai lớp: bản tin USB bọc khung SPI 7 byte. Byte cuối của MISO là trạng thái: lệnh sai thì IP từ chối ngay trong khung đó, không làm gì sai."
- [ ] ✔

### A4. Cố ý gây lỗi – chứng minh số 0 lỗi là thật (5 phút)
| Làm | Thấy | Vì sao |
|---|---|---|
| Áp dụng **8E1**, bấm **Parity lệch** | ④ 64 dòng `LỖI RX … STAT = 0x07 … parity_err`, dữ liệu vẫn 64 chữ `U` | PC gửi parity lẻ, IP chờ parity chẵn: IP phát hiện từng byte |
| Áp dụng 8N1, bấm **BREAK** | ④ đúng 1 byte `\x00` + 1 dòng `STAT = 0x43 … frame_err` | BREAK giữ đường dây ở 0 lâu hơn 1 khung: bit stop đọc ra 0 |
| Bấm **HOLD không RTS** | ④ `STAT = 0x83 … overrun`, `RXDATA = 0x30 '0'` | firmware ngừng đọc, PC gửi `0123456789` liền: IP giữ byte đầu, bỏ 9 byte sau, bật cờ overrun |
- **Nói:** "Nếu app chỉ hiện số 0 thì chưa đủ tin. Ở đây cố ý làm sai ba kiểu, IP báo đúng cả ba."
- [ ] ✔

### A5. Bắt tay và công tắc SW0 (3 phút)
| Làm | Thấy | Vì sao |
|---|---|---|
| Gạt **SW0 = 1**, ③ gửi `A`, chờ 3 s, gạt SW0 = 0 | lúc chờ: ② trống, đèn tx_done đỏ, LEDG0 tắt; gạt về 0 → ② `A` | SW0 nối `cts_n`: = 1 thì IP không được phát, chờ tới khi được phép |
| Bật **HOLD RX**, ① gửi `X`; rồi bỏ HOLD | đèn **PC CTS đỏ**, LEDR1 sáng; bỏ HOLD → xanh, ④ `X` | IP có byte chưa đọc thì đưa `rts_n` = 1 báo "đầy" |
- **Nói:** "Hai dây bắt tay của IP làm đúng spec: `cts_n` chặn phát, `rts_n` báo đầy."
- [ ] ✔

### A6. Đo hiệu năng (6 phút)
- **Làm:** khung Hiệu năng → **Chiều A**, 10 s → Bắt đầu; lặp **Chiều B**; lặp **Song công**. Làm ở 115200 rồi 230400 (Áp dụng trước mỗi baud).
- **Thấy và Đạt khi** (mọi dòng: bit lỗi 0, byte mất 0, overrun 0):

| Baud | Chiều A (B/s) | Chiều B (B/s) | Song công A / B (B/s) | Đo 17/12 |
|---:|---:|---:|---:|---|
| 115200 | ≥ 10 368 | ≥ 6 173 | ≥ 10 368 / ≥ 5 200 | 11 519 / 6 883 / 11 519 + 5 779 |
| 230400 | ≥ 20 640 | ≥ 8 789 | ≥ 20 640 / ≥ 3 370 | 22 552 / 9 803 / 22 552 + 3 926 |

- **Vì sao chiều B thấp hơn chiều A:** IP không có bộ đệm phát. Mỗi byte phải: chờ IP phát xong (1 ký tự) → ghi TXDATA (1 khung SPI) → ghi start_tx (1 khung SPI). Ba việc nối tiếp, không chồng lên nhau được. Ở 115200: 86,8 + 2 × 33 ≈ 146 µs/byte ≈ 6 900 B/s.
- **Vì sao song công ở 230400 chiều B chỉ ≈ 3 900:** chiều A đến 23 000 byte/s, mỗi byte chiếm 1 khung 33 µs → SPI bận ≈ 75 % chỉ để đọc. Chiều B còn ≈ 25 % thời gian, mỗi byte cần 2 khung → ≈ 3 700–3 900 B/s.
- **Nói:** "Lõi UART chạy đủ tốc độ; giới hạn là cầu SPI 2,25 MHz và IP không có FIFO. Đây là đánh đổi để IP nhỏ cho chip Tiny Tapeout."
- [ ] ✔

### A7. Giới hạn ở 460800 / 921600 – nói thật (3 phút)
- **Làm:** Áp dụng **460800** (app tự tick RTS/CTS) → **Chiều B** 10 s; rồi **Chiều A** 10 s.
- **Thấy:**
  - Chiều B: bit lỗi 0, byte mất 0, ≈ 12 500 B/s (921600: ≈ 14 500 B/s).
  - Chiều A: cột BER `KHÔNG KHÓA ĐƯỢC GÓI`, mất 40–85 %, overrun hàng chục nghìn.
- **Vì sao:** chiều A cần ≤ 30 000 B/s (giới hạn SPI) nên PC phải chờ theo RTS/CTS. IP báo đầy đúng (đèn PC CTS đổi), nhưng chip FT232RL trên module **bỏ qua CTS** (đã kiểm bằng thư viện FTDI: CTS báo dừng mà chip vẫn phát hết). PC đẩy quá nhanh → IP bị đè byte.
- **Nói:** "IP và firmware báo bắt tay đúng; module USB–UART này không tôn trọng CTS. Với bộ chuyển tôn trọng CTS (FTDI chính hãng, hoặc STM32 thứ hai), chiều A sẽ không mất byte, chỉ chậm lại ≈ 30 000 B/s."
- **Xong:** Áp dụng lại 115200 8N1, bỏ tick RTS/CTS.
- [ ] ✔

### A8. Sự cố thường gặp (2 phút)
| Làm | Thấy |
|---|---|
| Nhấn **KEY0** (reset IP) khi không đo | trong 2 s badge "PC ≠ IP" đỏ (IP về 115200 5N1); Áp dụng → xanh lại |
| Đang đo Chiều A, **rút USB FT232RL** | app báo `MẤT KẾT NỐI FT232RL`, không treo; cắm lại → Kết nối → Áp dụng → đo lại được |
| Áp dụng **7N1**, ① gõ HEX `80` | app báo "Khung 7 bit không gửi được byte 0x80", không gửi |
- [ ] ✔

---

## Phần B. Kiểm đầy đủ theo Veri_spec

Chạy trước buổi demo hoặc khi được hỏi. Mỗi KB: **Thông số / Làm / Đạt khi / Vì sao**.

### K1. Reset và giá trị sau reset
- **Thông số:** cấu hình chuẩn; giữ KEY0 3 s.
- **Làm:** giữ KEY0 → thả → **Đọc tất cả** → khung **Đọc CTRL** `03 00 00 00 00 00 00`.
- **Đạt khi:** lúc giữ: PC CTS đỏ, LEDR1 sáng, LEDG2 tắt, ② 0 byte. Sau khi thả: TXDATA 0x00, CFG 0x00 (5N1), STAT 0x01, BAUD 0x900D, IER 0x0, CTRL 0; mọi B6 = 00; badge "PC ≠ IP" trong ≤ 2 s.
- **Vì sao:** reset không đồng bộ đưa mọi output và thanh ghi về giá trị spec ngay; `rts_n` = 1 khi reset nên PC thấy "IP chưa sẵn sàng".
- [ ] Đạt

### K2. Thanh ghi, bit dự phòng, khung SPI
- **Thông số:** IP rảnh; ghi giá trị toàn bit 1 rồi đọc lại.

| Khung ghi | Đọc lại | Vì sao |
|---|---|---|
| IER `86 00 FF FF FF FF 00` | 0x7 | IER chỉ 3 bit; bit 31:3 dự phòng, ghi không có tác dụng |
| TXDATA `80 00 FF FF FF 5A 00` | 0x5A | chỉ 8 bit thấp |
| BAUD `85 00 FF FF D0 06 00` | 0xD006 | chỉ 16 bit thấp |
| CFG `82 00 FF FF FF FF 00` | 0x7F | chỉ 7 bit thấp |
| CTRL `83 00 00 00 00 01 00`, đọc CTRL | 0 | bit lệnh (start_tx, soft_rst) tự xoá, không lưu |
| `10 00 00 00 00 00 00` | B6 = 02 | cmd[6:4] ≠ 0: lệnh sai, IP không chạy |
| `07 00 00 00 00 00 00` | B6 = 01 | địa chỉ 7 không tồn tại (E1) |

- **Đạt khi:** như bảng; Đọc STAT cho MISO `00 00 00 00 00 01 00` (B0, B1 luôn 00). Tuỳ chọn máy hiện sóng JP5 chân 1–4: SCLK chu kỳ 444 ns, 56 xung/khung, khung ≈ 24,9 µs, MISO = 0 khi CS = 1.
- **Xong:** Áp dụng.
- [ ] Đạt

### K3. Trình tự host: phát và nhận 1 ký tự
- **Phát – Làm:** khung `82 00 00 00 00 03 00` (CFG 8N1) → `85 00 00 00 90 0D 00` (BAUD) → `86 00 00 00 00 01 00` (IER tx_ie) → Đọc STAT → `80 00 00 00 00 41 00` (TXDATA 'A') → `83 00 00 00 00 01 00` (start_tx) → Đọc STAT.
- **Đạt khi:** mọi B6 00; ② đúng 1 byte `A`; STAT 0x01. Gửi `83 00 00 00 00 00 00` (start_tx = 0) → ② không thêm byte.
- **Nhận – Làm:** Ghi IER `0x2`; bật HOLD RX; ① HEX `5A`; Đọc STAT; khung Đọc RXDATA `01 00 00 00 00 00 00`; Đọc STAT.
- **Đạt khi:** trước khi đọc: STAT 0x03, đèn rx_done và irq sáng, PC CTS đỏ. Sau khi đọc: RXDATA 0x5A, STAT 0x01, đèn tắt, PC CTS xanh.
- **Vì sao:** đây là đúng trình tự phần mềm host theo spec mục 13; đọc RXDATA xoá rx_done, irq và `rts_n` cùng lúc.
- **Tuỳ chọn rx_busy:** Áp dụng 2400; ① File `demo_1k.txt` (phát 4,2 s); bấm Đọc STAT ≥ 10 lần: có lần STAT 0x09 (rx_busy).
- **Xong:** bỏ HOLD, Áp dụng.
- [ ] Đạt

### K4. Dạng khung 7/8 bit, parity, stop, che bit
- **Làm:**
  1. Trước buổi demo: Quét tự động, **Song công**, 2 s, tick "quét cả 12 khung" (120 cấu hình, ≈ 7 phút) → Lưu CSV.
  2. Áp dụng **7N1**; khung `80 00 00 00 00 C1 00` rồi `83 00 00 00 00 01 00`; Đọc tất cả.
  3. ③ HEX `C1` → Gửi.
- **Đạt khi:**
  1. Các dòng ở baud ≤ 230400: bit_err = gói mất = parity = frame = overrun = 0. (Dòng 460800/921600 chiều A: xem A7, không tính.)
  2. ② nhận **0x41**; TXDATA đọc lại **0xC1**.
  3. App báo "Khung 7 bit không gửi được byte 0xC1", không gửi.
- **Vì sao:** khung 7 bit chỉ phát 7 bit thấp nhưng thanh ghi vẫn giữ đủ 8 bit. App chặn từ trước để người dùng không tưởng đã gửi 0xC1. Khung 5/6 bit: FT232RL không hỗ trợ → chỉ mô phỏng.
- [ ] Đạt

### K5. Mười mức baud và dung sai baud
- **Làm 1 (baud):** Quét tự động, **Chiều B**, 10 s, khung 8N1 (10 baud, ≈ 2 phút) → Lưu CSV.
- **Đạt khi:** cả 10 dòng bit_err = 0, mất 0; throughput ≥ ngưỡng (90 % của 1 / (1 ký tự + 59 µs), mô hình đã khớp số đo):

| Baud | Ngưỡng B (B/s) | Đo 17/12 | Baud | Ngưỡng B (B/s) | Đo 17/12 |
|---:|---:|---:|---:|---:|---:|
| 2400 | 213 | 237 | 57600 | 3 869 | 4 306 |
| 4800 | 420 | 467 | 115200 | 6 173 | 6 883 |
| 9600 | 818 | 909 | 230400 | 8 789 | 9 803 |
| 19200 | 1 552 | 1 726 | 460800 | 11 152 | 12 502 |
| 38400 | 2 818 | 3 136 | 921600 | 12 885 | 14 475 |

- **Vì sao chiều B ở 921600 đạt:** chứng minh bộ phát và bộ chia baud của IP đúng tới 921600 (BAUD 0xB001, 27 chu kỳ/bit, sai số +0,47 %).
- **Làm 2 (dung sai):** PC giữ 115200 8N1. Ghi BAUD lệch bằng khung tự nhập; mỗi mức ① gửi `Hello`, ③ gửi `World`.

| Khung | Chu kỳ/bit (chuẩn 217) | IP so với PC | Đạt khi |
|---|---:|---|---|
| `85 00 00 00 50 0D 00` | 213 | nhanh 1,9 % | đúng `Hello`/`World`, 0 `LỖI RX` |
| `85 00 00 00 D0 0D 00` | 221 | chậm 1,8 % | như trên; thêm ① File `demo_2k.txt` đủ chuỗi |
| `85 00 00 00 30 0D 00` | 211 | nhanh 2,8 % | như trên (cộng điểm) |
| `85 00 00 00 F0 0D 00` | 223 | chậm 2,8 % | như trên (cộng điểm) |
| `85 00 00 00 F0 0C 00` | 207 | nhanh 4,8 % | sai chữ hoặc `LỖI RX … frame_err` |
| `85 00 00 00 40 0E 00` | 228 | chậm 4,8 % | sai chữ hoặc `LỖI RX … frame_err` |

- **Vì sao:** bộ thu lấy mẫu giữa bit; lệch tích luỹ qua 10 bit vẫn nằm trong nửa bit khi lệch ≤ ~3 %, quá 4–5 % thì mẫu bit stop rơi sai chỗ. Ở mức lệch, app không cho đo BER (badge "PC ≠ IP") nên kiểm bằng nội dung chữ.
- **Xong:** Áp dụng.
- [ ] Đạt

### K6. Lỗi đường truyền: parity, frame, overrun
| Bước | Làm | Đạt khi |
|---|---|---|
| 1 | Áp dụng **8E1** → **Parity lệch** | 64 dòng `LỖI RX … STAT = 0x07`, 64 chữ `U` đúng |
| 2 | Áp dụng **7O1** → **Parity lệch** | như trên (parity tính đúng trên 7 bit) |
| 3 | Áp dụng 8E1, ① gửi `UUUU` | 0 dòng `LỖI RX` (đối chứng) |
| 4 | Áp dụng 8N1 → **BREAK** | đúng 1 byte `\x00`, 1 dòng `STAT = 0x43` |
| 5 | Giữ PC 8N1, **Ghi khung** `8N2` (chỉ IP), ① gửi `UUUUUUUU` | ≥ 1 dòng `… frame_err` |
| 6 | Áp dụng 8N1 → **HOLD không RTS** | `STAT = 0x83`, `RXDATA = 0x30` |
| 7 | **Đọc STAT** | 0x01 (đọc RXDATA đã xoá cờ) |
| 8 | Bật HOLD RX, Đọc RXDATA khi không có byte mới | B6 00, trả 0x30, STAT vẫn 0x01 |
- **Vì sao bước 5:** IP chờ 2 bit stop nhưng PC chỉ gửi 1; bit stop thứ hai của IP rơi đúng vào start bit (0) của ký tự kế.
- **Vì sao bước 6:** IP có 1 byte đệm; đầy thì giữ byte cũ, bỏ byte mới, bật overrun (9 byte bị bỏ vẫn chỉ là 1 cờ).
- **Xong:** bỏ HOLD, Áp dụng.
- [ ] Đạt

### K7. Bắt tay cts_n, rts_n
| Bước | Làm | Đạt khi |
|---|---|---|
| 1 | SW0 = 1, ③ gửi `A`, chờ 3 s, SW0 = 0 | lúc chờ ② trống, tx_done đỏ; sau đó ② `A` |
| 2 | Áp dụng **2400**; ③ File `demo_1k.txt` (phát 4,2 s); gạt SW0 lên/xuống 4 lần | ② đủ chuỗi tới `…789`, không ký tự lạ: khung đang phát không bị cắt giữa chừng |
| 3 | Áp dụng 115200; HOLD RX; ① gửi `X`; bỏ HOLD | PC CTS đỏ + LEDR1 sáng khi giữ; bỏ HOLD → xanh, ④ `X` |
| 4 | Áp dụng 115200 **RTS/CTS bật**; HOLD RX; ① gửi `XYZ`; chờ 2 s; bỏ HOLD | **Với module FT232RL hiện tại:** ④ chỉ `X`, overrun (chip bỏ qua CTS). Với bộ chuyển tôn trọng CTS: `XYZ` |
- **Vì sao bước 2:** `cts_n` chỉ được xét trước start bit; một khung đã bắt đầu thì phát hết rồi mới dừng.
- **Xong:** SW0 = 0, HOLD tắt, Áp dụng (RTS/CTS bỏ tick).
- [ ] Đạt

### K8. Tắt bộ phát, tắt bộ thu
| Bước | Làm | Đạt khi |
|---|---|---|
| 1 | **TX on/off** (tx_dis = 1), Đọc STAT, khung `83 00 00 00 00 01 00` | STAT 0x11; B6 00; ② trống |
| 2 | ③ gửi `A`, chờ 2 s, **TX on/off** | lúc tắt ② trống; bật lại → ② `A` (firmware giữ byte trong hàng đợi) |
| 3 | **RX on/off** (rx_dis = 1), Đọc STAT, ① gửi `B`, chờ 2 s, **RX on/off** | STAT 0x21; PC CTS đỏ, LEDR1 sáng; ④ không có `B` |
- **Vì sao:** tắt phát không phải lỗi nên start_tx không báo pslverr, chỉ không phát. Tắt thu thì IP bỏ khung và báo "đầy" (`rts_n` = 1) để bên gửi dừng.
- **Xong:** Áp dụng.
- [ ] Đạt

### K9. Ngắt (IER)
IER có 3 bit: **bit 0** irq khi IP rảnh, **bit 1** khi có byte chờ, **bit 2** khi byte nhận lỗi. `irq` là ngắt **mức**: giữ 1 tới khi nguyên nhân hết. Đổi bằng ô **Ghi IER**; nhìn đèn irq và LEDG2, mỗi trạng thái 3 s.

| Bước | IER | Tình huống | irq |
|---|---|---|---|
| 1 | 0x0 | bất kỳ | tắt |
| 2 | 0x2 | IP rảnh, không có byte | tắt (bit 1 không phản ứng với "rảnh") |
| 3 | 0x1 | IP rảnh | sáng ngay |
| 4 | 0x1 | SW0 = 1, ③ gửi `A` | tắt (đang chờ phát); SW0 = 0 → sáng lại |
| 5 | 0x0 → 0x1 | SW0 = 1, ③ gửi `A`, rồi ghi IER 0x1 | giữ tắt; SW0 = 0 → sáng khi phát xong |
| 6 | 0x2 | HOLD RX, ① gửi `X`, chờ 3 s | sáng và giữ suốt 3 s; bỏ HOLD → tắt |
| 7 | 0x4 | HOLD RX, BREAK, chờ 3 s | sáng và giữ; bỏ HOLD → tắt |
| 8 | 0x0 | sau bước 3 | tắt ngay |
- **Vì sao:** ghép 8 bước là kiểm đúng công thức `irq = bit0·tx_done | bit1·rx_done | bit2·lỗi` và tính chất ngắt mức.
- **Xong:** SW0 = 0, HOLD tắt, Áp dụng (IER về 0x04: firmware cần giá trị này để tự đếm lỗi).
- [ ] Đạt

### K10. Soft reset
| Bước | Làm | Đạt khi |
|---|---|---|
| 1 | IP rảnh: khung `83 00 00 00 01 01 00` (soft_rst + start_tx), Đọc tất cả, Đọc CTRL | B6 00; ② trống; thanh ghi về giá trị reset (CFG 0x00, BAUD 0x900D, IER 0, STAT 0x01); CTRL 0 |
| 2 | Áp dụng; SW0 = 1; ③ gửi `A` (tx_done đỏ); khung `83 00 00 00 01 01 00`; chờ 2 s; SW0 = 0 | B6 00 dù IP đang bận; tx_done xanh ngay; ② **không** có `A` |
| 3 | Áp dụng; ③ gửi `A` | ② `A`: UART chạy lại, không cần ghi soft_rst = 0 |
- **Vì sao:** soft reset ưu tiên hơn start_tx khi ghi cùng lúc, huỷ khung đang chờ phát, và không bao giờ báo lỗi kể cả lúc bận.
- [ ] Đạt

### K11. Lỗi APB (E1–E5) và truy cập hợp lệ khi bận
| Bước | Điều kiện | Khung | B6 | Kiểm thêm |
|---|---|---|---|---|
| E1 | rảnh | `07 …`, `08 00 00 00 00 00 00` | 01 | dữ liệu 0 |
| E2 | rảnh | `81 00 00 00 00 55 00`, `84 00 00 00 00 FF 00` | 01 | STAT vẫn 0x01 (thanh ghi chỉ đọc) |
| E5 | rảnh | `85 00 00 00 00 00 00`, `85 00 00 00 90 00 00` | 01 | BAUD vẫn 0x900D (phần nguyên = 0 bị cấm) |
| – | SW0 = 1, ③ gửi `A` | | | tx_done đỏ |
| E3 | bận | `80 00 00 00 00 42 00`, `83 00 00 00 00 01 00` | 01 | TXDATA vẫn 0x41 |
| E4 | bận | `82 00 00 00 00 1B 00`, `85 00 00 00 D0 06 00` | 01 | CFG 0x03, BAUD 0x900D không đổi |
| OK | bận | `83 00 00 00 00 00 00`, `86 00 00 00 00 04 00`, Đọc tất cả | 00 | ghi IER và đọc luôn hợp lệ |
| – | SW0 = 0 | | | ② đúng **1** `A`, không `B` |
- **Vì sao:** IP từ chối mọi lệnh có thể làm hỏng khung đang phát (E3, E4) hoặc vô nghĩa (E1, E2, E5), và lệnh bị từ chối không để lại tác dụng nào.
- **Xong:** Áp dụng.
- [ ] Đạt

### K12. Hiệu năng, BER, trễ
- **Thông số:** 8N1, 10 s mỗi dòng.

| Baud | RTS/CTS | Chiều | Ngưỡng (B/s) | Byte nhận tối thiểu | Đo 17/12 |
|---:|---|---|---:|---:|---:|
| 115200 | tắt | A / B | 10 368 / 6 173 | 103 680 / 61 730 | 11 519 / 6 883 |
| 115200 | tắt | Song công A / B | 10 368 / 5 200 | 103 680 / 52 000 | 11 519 / 5 779 |
| 230400 | tắt | A / B | 20 640 / 8 789 | 206 400 / 87 890 | 22 552 / 9 803 |
| 230400 | tắt | Song công A / B | 20 640 / 3 370 | 206 400 / 33 700 | 22 552 / 3 926 |
| 460800, 921600 | bật | B | 11 152 / 12 885 | | 12 502 / 14 475 |
| 460800, 921600 | bật | A | **không tính** (FT232RL bỏ qua CTS, xem A7) | | mất 40–85 % |

- **Đạt khi** (mọi dòng tính): bit_err 0, byte mất 0, `rx_drop` 0, `Mất trên USB` 0, `spi_err` 0.
- **Nguồn ngưỡng:** chiều A = 90 % baud/10 (≈ 0,45 % sai số baud ở 230400 đã tính); chiều B = 90 % của 1 / (1 ký tự + 59 µs); song công 230400 chiều B = 90 % của (1 − 23 040·T)/(2T), T = 32,75 µs; song công 115200 chiều B = 90 % số đo (giới hạn do chuỗi phát nối tiếp, không do SPI).
- **Khác kế hoạch:** kế hoạch ghi song công 230400 chiều B ≥ 8 910 B/s; con số đó cần 40 860 khung SPI/s, vượt mức tối đa 40 177 khung/s ở 2,25 MHz kể cả khi xử lý tốn 0 µs, nên không thể đạt.
- **BER dài:** 230400 Chiều A 180 s (3,3·10⁷ bit) và Chiều B 360 s (2,8·10⁷ bit): bit_err = 0, BER hiển thị `< 1e-07` cỡ đó.
- **Trễ:** `rx_lat_max` Chiều A riêng ≤ 10 µs (đo 5 µs); song công ≤ 40 µs ở 230400 (đo 29–32 µs). Thỉnh thoảng có giá trị ≈ 1 ký tự trong khi overrun = 0: lỗi đo hiếm, bỏ qua; tiêu chí thật là overrun = 0.
- **Chứng minh bộ đếm thật:** 460800, bỏ tick RTS/CTS, tick **Vẫn chạy**, Chiều A 5 s → mất > 0, overrun > 0, `Mất trên USB` = 0, bit_err 0 (mất byte không bị tính thành lỗi bit).
- [ ] Đạt

### K13. Tình huống thực tế khi dùng
| Bước | Làm | Đạt khi |
|---|---|---|
| R1 | Chiều A 60 s, giây ~20 rút USB FT232RL | ≤ 1 s báo `MẤT KẾT NỐI FT232RL`, app không treo; cắm lại → Kết nối → Áp dụng → đo được |
| R2 | Như R1 với USB STM32 | như trên |
| R3 | SW0 = 1, ③ gửi `A`, bấm Áp dụng | sau 1–1,5 s báo "IP đang chờ CTS, kiểm tra SW0", hỏi Soft reset |
| R4 | Nhấn KEY0 khi không đo | ≤ 2 s badge "PC ≠ IP"; Áp dụng → "PC = IP" |
| R5 | Áp dụng 7N1; ① gõ `é` hoặc HEX `80` | báo lỗi, không gửi |
| R6 | Trong lúc đo bấm nút khác | mọi nút khoá trừ Dừng; Dừng → dừng ≤ 1 s |
| R7 | 230400 Chiều A 300 s (≈ 108 000 gói, số thứ tự quay vòng) | mất 0; RAM app chênh < 50 MB giữa giây 60 và 300 |
| R8 | Quét 10 baud, bấm Dừng ở cấu hình thứ 2 | quét dừng hẳn, lịch sử thêm ≤ 2 dòng |
| R9 | Nhấn nút reset của STM32 | ≤ 3 s COM10 dùng lại được (firmware tự kéo D+ cho PC nhận lại) |
- [ ] Đạt

---

## 3. Bảng phủ: checkpoint Veri_spec → kịch bản

| Nhóm | Checkpoint (Spec ID) | Ở đâu |
|---|---|---|
| APB, giao diện | 1.1.1.4 | K1 |
| | 1.1.1.1, 1.1.1.2, 1.1.1.3, 1.1.1.5, 1.1.2.1, 1.1.2.2, 1.1.3.1, 1.2.1, 1.2.3, 1.3.2.2 | Mô phỏng |
| Reset | 1.2.2, 2.6.1, 2.1.1.2 | K1 |
| Wrapper Tiny Tapeout | 1.3.1, 1.3.2 | K2 (cả demo chạy qua ui_in/uo_out) |
| Bản đồ thanh ghi | 2.1.1.1, 2.1.1.3, 2.1.1.4, 2.3.1.3, 2.3.2.1 | K2 |
| CFG khung | 2.2.1.1, 2.2.1.2, 2.2.1.3, 2.2.1.4 | K4 |
| tx_dis, rx_dis | 2.2.2.1, 2.2.2.2, 2.4.3.1, 2.11.1.3 | K8 |
| start_tx, cờ TX/RX | 2.3.1.1, 2.3.1.2, 2.4.1.1, 2.4.2.1, 2.4.2.2, 2.9.2.3 | K3 |
| Cờ lỗi | 2.4.4.1, 2.4.4.2, 2.4.4.3 | K6 |
| IER, ngắt | 2.5.1, 2.12.1.1, 2.12.1.2, 2.12.2.1, 2.12.2.2, 2.12.3.1, 2.12.3.2 | K9 |
| | 2.12.1.3 | Mô phỏng |
| Soft reset | 2.7.1.1, 2.7.1.2, 2.7.2.2, 2.7.3, 4.1.1.1, 4.1.1.2 | K10 |
| | 2.7.1.3, 2.7.1.4, 2.7.2.1 | Mô phỏng |
| Baud | 2.8.1.2, 2.8.2.1, 2.8.2.2, 4.4.1 | K5 |
| | 2.8.1.1 | K5 (dung sai; máy hiện sóng tuỳ chọn) |
| Phát khung | 2.9.1.1, 2.9.1.4 | A2, K3 |
| | 2.9.1.2, 2.9.1.3, 2.9.1.5 (12/24 dạng), 2.9.1.6 | K4 |
| | 2.9.2.1, 2.9.2.2 | Mô phỏng |
| cts_n | 2.9.3.1, 4.2.1 | K7 |
| Nhận khung | 2.10.1.1 (12/24 dạng), 2.10.1.2, 2.10.1.3 | K4, K6 |
| | 2.10.3.1 | A2, K3 |
| | 2.10.3.2, 2.10.3.4 | K6 |
| | 2.10.2.1, 2.10.2.2, 2.10.3.3 | Mô phỏng |
| Dung sai baud | 2.10.4.1, 2.10.4.2, 4.3.1 | K5 |
| rts_n | 2.11.1.1, 2.11.1.2 | K7 |
| spi2apb | 2.13.1.1, 2.13.1.2, 2.13.1.3, 2.13.1.4, 2.13.1.5, 2.13.2.1, 2.13.2.2, 2.13.3.1, 2.13.3.2 | K2 |
| | 2.13.4.1, 2.13.4.2 | Mô phỏng |
| Trình tự host | 2.14.1.1, 2.14.1.2 | K3 |
| Lỗi APB phải báo | 3.1.1.1, 3.1.2, 3.1.3.1, 3.1.3.2, 3.1.4.1, 3.1.4.2, 3.1.4.3, 3.1.5, 3.1.6 | K11 |
| | 3.1.1.2 | Mô phỏng |
| Lỗi APB không được báo | 3.2.1.1 → K12 (song công spi_err = 0); 3.2.1.3, 3.2.1.4 → K11 | K11, K12 |
| | 3.2.1.2 | Mô phỏng |
| Lỗi đường truyền | 3.3.1, 3.3.2.1, 3.3.2.2, 3.3.3 | K6 |

### Chỉ kiểm bằng mô phỏng (lý do)
| Checkpoint | Lý do |
|---|---|
| 1.1.1.1, 1.1.1.2, 1.1.1.3, 1.1.3.1, 1.1.1.5 | pha APB, pready, psel theo từng chu kỳ 40 ns: bên trong FPGA |
| 1.1.2.1, 1.1.2.2, 3.2.1.2 | cầu SPI luôn ghi đủ 4 byte (pstrb = 1111) |
| 3.1.1.2 | cầu SPI luôn tạo địa chỉ chia hết cho 4 |
| 1.2.1, 1.3.2.2, 1.2.3 | kiểm trên netlist / elaboration |
| 2.7.1.3, 2.7.1.4, 2.7.2.1, 2.9.2.1, 2.9.2.2, 2.12.1.3, 2.10.3.3 | độ trễ 1–2 chu kỳ pclk hoặc cần đúng chu kỳ |
| 2.10.2.1, 2.10.2.2 | cần tạo xung nhiễu có điều khiển ở start bit |
| 2.13.4.1, 2.13.4.2 | firmware luôn gửi đủ 56 bit, không huỷ khung giữa chừng |
| Khung 5 và 6 bit (trong 2.9.1.5, 2.10.1.1, 2.10.1.2) | FT232RL chỉ có 7 và 8 bit |

---

## 4. Dự phòng
1. Board hỏng: `python demo_stm32/app/main.py --sim` (giả lập có ô SW0; thêm `--drop 0.001 --flip 0.001` để thấy lỗi).
2. COM10 báo "device not functioning": rút cắm USB STM32 (firmware đã tự xử lý reset, trường hợp này hiếm).
3. Cần chiều A ở 460800/921600: thay FT232RL bằng cáp FTDI chính hãng hoặc STM32 thứ hai làm cầu USB–UART có CTS.
4. Thiếu thời gian: chỉ làm Phần A; Phần B mở CSV/ảnh đã chạy trước.

## 5. Vì sao kết quả đáng tin
1. Ngưỡng ghi trước, kèm nguồn (spec, hoặc mô hình vật lý đã đối chiếu với số đo); không chỉnh theo kết quả buổi demo.
2. Hai đường độc lập (UART qua FT232RL, SPI qua STM32), so với dữ liệu biết trước sinh lại từ số thứ tự.
3. Tách lỗi bit khỏi mất byte; chỉ ra mất ở UART/IP hay ở USB.
4. Có ca âm: parity lệch, BREAK, overrun cố ý, baud lệch 4,8 %, E1–E5, cmd_err, tắt RTS ở 460800.
5. Kiểm chéo: ghi đều đọc lại; B6 báo lỗi; đèn 4 chân so với STAT; ③ ④ in đúng byte trên dây SPI.
6. Cùng RTL với testbench (`github/main/src`, commit 0e91d35), FPGA top không sửa IP.

**Giới hạn nói rõ:** FPGA không phải chip sky130; SCLK 2,25 MHz; IP 1 byte đệm, không FIFO phát; module FT232RL đang dùng bỏ qua CTS; khung 5/6 bit không kiểm được trên board.
