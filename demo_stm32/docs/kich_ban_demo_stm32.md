# Kịch bản demo APB-UART

### KB1. Cấu hình UART hai đầu và reset
**Ý nghĩa:** PC và IP phải cùng baud, cùng khung thì mới nói chuyện được. Reset đưa IP về mặc định.

| # | Làm | Thấy |
|---|---|---|
| 1 | Chọn 115200 8N1 → **Áp dụng** | badge "PC = IP ✔"; ④ ghi rồi đọc lại CFG, BAUD, IER đều đúng |
| 2 | Giữ **KEY0** 3 s | đèn PC CTS đỏ, ② không nhận byte rác |
| 3 | Thả KEY0, chờ 2 s, **Đọc tất cả** | badge "PC ≠ IP"; IP về mặc định: `CFG = 0x00 (5N1)`, `BAUD = 0x900D (115200)`, `STAT = 0x01` |
| 4 | ① gửi `Hello` | ④ ra chữ sai (PC 8 bit, IP 5 bit) |
| 5 | **Áp dụng**, ① gửi lại `Hello` | ④ `Hello` |
| 6 | Bấm **Soft reset**, rồi **Áp dụng** | như bước 3 rồi bước 5 (reset bằng lệnh cho kết quả giống KEY0) |

**Nói:** "Hai đầu UART lệch cấu hình là ra rác; app phát hiện và đồng bộ lại bằng một nút."
- [ ] Đạt

### KB2. Cầu SPI: STM32 điều khiển IP như thế nào (kịch bản SPI duy nhất)
**Ý nghĩa:** chip Tiny Tapeout có ít chân nên mọi thanh ghi UART được đọc/ghi qua **câu hỏi 7 byte** trên SPI. IP trả lời 7 byte; byte cuối là IP tự báo lỗi.

| Byte | Câu hỏi (MOSI) | Câu trả lời (MISO) |
|---|---|---|
| 1 | lệnh: đọc/ghi + thanh ghi (0 TXDATA, 1 RXDATA, 2 CFG, 3 CTRL, 4 STAT, 5 BAUD, 6 IER) | 00 |
| 3–6 | dữ liệu ghi | giá trị đọc |
| 7 | 00 | `00` OK · `01` lệnh không hợp lệ · `02` lệnh sai định dạng |

Gõ vào ô **Khung SPI tự nhập** → **Gửi khung SPI**; câu hỏi hiện ở ③, trả lời ở ④:

| # | Khung | Thấy ở ④ | Ý nghĩa |
|---|---|---|---|
| 1 | nút **Đọc STAT** | `SPI 00 00 00 00 00 01 00` | IP rảnh, không lỗi |
| 2 | `86 00 FF FF FF FF 00` rồi `06 00 00 00 00 00 00` | `IER = 0x7` | ghi toàn bit 1, thanh ghi chỉ giữ đúng 3 bit spec |
| 3 | `80 00 FF FF FF 5A 00` rồi `00 00 00 00 00 00 00` | `TXDATA = 0x5A` | chỉ giữ 8 bit |
| 4 | `03 00 00 00 00 00 00` | `CTRL = 0` | bit lệnh tự xoá |
| 5 | `10 00 00 00 00 00 00` | byte 7 = `02` (cmd_err) | câu hỏi sai định dạng |
| 6 | `07 00 00 00 00 00 00` | byte 7 = `01` (E1) | thanh ghi không tồn tại |
| 7 | `81 00 00 00 00 55 00` | byte 7 = `01` (E2) | ghi vào thanh ghi chỉ đọc |
| 8 | `85 00 00 00 00 00 00` | byte 7 = `01` (E5); Đọc BAUD vẫn `0x900D` | BAUD = 0 bị cấm, không đổi gì |
| 9 | SW0 = 1, ③ gửi `A`; rồi `80 00 00 00 00 42 00`, `82 00 00 00 00 1B 00` | cả hai byte 7 = `01` (E3, E4); SW0 = 0 → ② đúng 1 `A` | IP đang phát thì cấm đổi dữ liệu/cấu hình; lệnh bị từ chối không để lại dấu vết |

Tuỳ chọn: tick **Hiện khung USB** để thấy gói USB `A5 …` bọc câu hỏi 7 byte.
**Nói:** "Mỗi nút trên app là một câu hỏi 7 byte; IP từ chối mọi lệnh sai hoặc có thể làm hỏng khung đang phát."
**Xong:** Áp dụng.
- [ ] Đạt

### KB3. Truyền và nhận dữ liệu hai chiều
**Ý nghĩa:** chức năng chính của UART: dữ liệu đi qua IP theo hai chiều mà không sai.

| # | Làm | Thấy |
|---|---|---|
| 1 | ① gửi `Hello` | ④ `Hello` (chiều A: PC → rx của IP → STM32) |
| 2 | ③ gửi `World` | ② `World` (chiều B: STM32 → tx của IP → PC) |
| 3 | ① HEX `00 55 AA FF` | ④ đúng 4 byte đó (cả byte 0x00, 0xFF) |
| 4 | ① **File** `demo_10k.txt` | ④ đủ 10 000 byte tới `…789`, 0 dòng `LỖI RX` |
| 5 | ③ **File** `demo_1k.txt` | ② đủ 1 000 byte tới `…789` |
| 6 | ① gõ `ping`, tick **Lặp 200 ms**; ③ gõ `pong`, tick Lặp 200 ms; để 10 s | ④ toàn `ping`, ② toàn `pong`, không lẫn, không lỗi (hai chiều chạy cùng lúc) |

**Nói:** "PC dùng UART thương mại; nó giải mã đúng từng byte nghĩa là khung UART của IP đúng chuẩn: start bit 0, dữ liệu bit thấp trước, stop bit 1."
- [ ] Đạt

### KB4. Các mức baud
**Ý nghĩa:** IP chạy đúng từ 2 400 tới 921 600 baud.

| # | Làm | Thấy |
|---|---|---|
| 1 | Đổi baud trong ô Baud (8N1) → Áp dụng → ① `Hello`, ③ `World`: thử **2400, 9600, 57600, 115200, 230400** | luôn đúng hai chiều |
| 2 | Hiệu năng → **Chiều B**, 10 s, 8N1 → **Quét tự động** (10 baud) | 10 dòng: bit lỗi 0, mất 0; throughput ≥ ngưỡng dưới |
| 3 | Hiệu năng → **Chiều A**, 10 s, 2400 → 230400 | bit lỗi 0, mất 0, hiệu suất ≈ 1,0 (đạt trần baud) |

| Baud | 2400 | 4800 | 9600 | 19200 | 38400 | 57600 | 115200 | 230400 | 460800 | 921600 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Ngưỡng B (B/s) | 213 | 420 | 818 | 1 552 | 2 818 | 3 869 | 6 173 | 8 789 | 11 152 | 12 885 |
| Đo 17/12 | 237 | 467 | 909 | 1 726 | 3 136 | 4 306 | 6 883 | 9 803 | 12 502 | 14 475 |

Ngưỡng B = 90 % × 1 / (1 ký tự + 59 µs). Chiều A ở 460800/921600 không đo vì module FT232RL bỏ qua CTS (lỗi chip phía PC).
**Nói:** "Ở 921600 chiều B không sai bit nào: bộ phát và bộ chia baud của IP đúng tới mức cao nhất spec cho phép."
- [ ] Đạt

### KB5. Dung sai baud: hai đầu lệch nhau một chút
**Ý nghĩa:** hai thạch anh không bao giờ bằng nhau tuyệt đối; UART phải chịu được lệch vài phần trăm.

PC giữ 115200. Đổi baud của riêng IP bằng khung tự nhập (ghi BAUD), mỗi mức ① gửi `Hello`, ③ gửi `World`:

| Khung | IP lệch | Thấy |
|---|---|---|
| `85 00 00 00 50 0D 00` / `85 00 00 00 D0 0D 00` | ±1,9 % | đúng chữ; ở `D0 0D` thêm ① File `demo_2k.txt` đủ chuỗi |
| `85 00 00 00 30 0D 00` / `85 00 00 00 F0 0D 00` | ±2,8 % | đúng chữ |
| `85 00 00 00 F0 0C 00` / `85 00 00 00 40 0E 00` | ±4,8 % | sai chữ hoặc `LỖI RX … frame_err` |

**Nói:** "Lệch dưới 3 % vẫn nhận đúng kể cả gửi liền mạch; lệch 5 % thì bit cuối lấy mẫu sai chỗ và IP báo lỗi khung."
**Xong:** Áp dụng.
- [ ] Đạt

### KB6. Phát hiện lỗi đường truyền
**Ý nghĩa:** khi dữ liệu trên dây bị sai, IP phải báo đúng loại lỗi. Nhờ vậy "0 lỗi" khi đo là đáng tin.

| # | Làm | Lỗi | Thấy ở ④ |
|---|---|---|---|
| 1 | Áp dụng **8E1** → nút **Parity lệch** | sai bit chẵn/lẻ | 64 dòng `LỖI RX … parity_err`, chữ `U` vẫn đúng |
| 2 | Áp dụng **7O1** → **Parity lệch** | như trên, khung 7 bit | như trên |
| 3 | Áp dụng 8N1 → nút **BREAK** | dây giữ 0 quá lâu, không có stop bit | 1 byte `\x00` + `LỖI RX … frame_err` |
| 4 | Giữ PC 8N1, **Ghi khung** `8N2` (chỉ IP), ① gửi `UUUUUUUU` | IP chờ 2 stop, PC chỉ gửi 1 | ≥ 1 dòng `frame_err` |
| 5 | Áp dụng 8N1 → nút **HOLD không RTS** | gửi 10 byte khi IP chỉ chứa 1 | `STAT … overrun`, `RXDATA = 0x30`: giữ byte đầu, bỏ 9 byte sau |
| 6 | **Đọc STAT** | | `0x01`: đọc byte đã xoá mọi cờ lỗi |

**Nói:** "Ba lỗi kinh điển của UART (parity, frame, overrun) đều được phát hiện; dữ liệu không bị đổi khi có lỗi parity."
**Xong:** Áp dụng.
- [ ] Đạt

### KB7. Bắt tay luồng, tắt phát / tắt nhận
**Ý nghĩa:** UART có hai dây bắt tay: `cts_n` (bên kia cho phép IP phát) và `rts_n` (IP báo mình đầy).

| # | Làm | Thấy |
|---|---|---|
| 1 | **SW0 = 1** (cấm phát), ③ gửi `A`, chờ 3 s, SW0 = 0 | trong 3 s ② trống, đèn tx_done đỏ; thả → ② `A` |
| 2 | Áp dụng **2400**; ③ File `demo_1k.txt` (4,2 s); gạt SW0 lên/xuống 4 lần | ② đủ chuỗi, không ký tự lạ: ký tự đang phát luôn phát trọn mới dừng |
| 3 | Áp dụng 115200; **HOLD RX** (STM32 ngừng đọc), ① gửi `X`; bỏ HOLD | lúc giữ: PC CTS đỏ, LEDR1 sáng (IP báo đầy); bỏ HOLD → xanh, ④ `X` |
| 4 | **TX on/off** (tắt phát), ③ gửi `A`, chờ 2 s, **TX on/off** | lúc tắt ② trống, STAT có `tx_dis`; bật lại → ② `A` |
| 5 | **RX on/off** (tắt nhận), ① gửi `B`, chờ 2 s, **RX on/off** | PC CTS đỏ, STAT có `rx_dis`; ④ không có `B` |

**Nói:** "Bắt tay của IP đúng spec. Module FT232RL phía PC không dừng theo CTS (lỗi chip), nên khi đo hiệu năng ta tắt RTS/CTS và dùng tới 230400."
**Xong:** SW0 = 0, HOLD tắt, Áp dụng.
- [ ] Đạt

### KB8. Ngắt báo sự kiện UART
**Ý nghĩa:** thay vì CPU hỏi liên tục, IP kéo chân `irq` khi có sự kiện: phát xong, có byte mới, hoặc byte lỗi. Chọn sự kiện bằng **Ghi IER**.

| # | Ghi IER | Tình huống | Đèn irq (LEDG2) |
|---|---|---|---|
| 1 | `0x0` | bất kỳ | tắt |
| 2 | `0x1` (phát xong) | IP rảnh | sáng; SW0 = 1 + ③ gửi `A` → tắt (đang chờ phát); SW0 = 0 → sáng lại |
| 3 | `0x2` (có byte mới) | HOLD RX, ① gửi `X`, chờ 3 s | sáng suốt 3 s; bỏ HOLD (STM32 đọc byte) → tắt |
| 4 | `0x4` (byte lỗi) | HOLD RX, bấm **BREAK** | sáng và giữ; bỏ HOLD → tắt |

**Nói:** "Ngắt giữ mức tới khi sự kiện được xử lý, mỗi bit IER chỉ mở đúng sự kiện của nó."
**Xong:** SW0 = 0, HOLD tắt, Áp dụng (IER về 0x04).
- [ ] Đạt

### KB9. Hiệu năng và tỉ lệ lỗi bit (BER)
**Ý nghĩa:** đo thật tốc độ và lỗi bit khi truyền liên tục; app gửi gói biết trước nên đếm được từng bit sai.

| Baud | Chiều | Ngưỡng (B/s) | Đo 17/12 |
|---:|---|---:|---:|
| 115200 | A / B | 10 368 / 6 173 | 11 519 / 6 883 |
| 115200 | Song công A / B | 10 368 / 5 200 | 11 519 / 5 779 |
| 230400 | A / B | 20 640 / 8 789 | 22 552 / 9 803 |
| 230400 | Song công A / B | 20 640 / 3 370 | 22 552 / 3 926 |

- **Làm:** 8N1, RTS/CTS tắt; Hiệu năng → chọn chiều → 10 s → Bắt đầu. **Đạt khi:** bit lỗi 0, byte mất 0, throughput ≥ ngưỡng.
- **BER dài:** 230400, Chiều A 180 s và Chiều B 360 s (≥ 3·10⁷ bit) → bit lỗi 0, BER `< 1e-07`.
- **Chứng minh đo thật:** 460800, bỏ RTS/CTS, tick **Vẫn chạy**, Chiều A 5 s → byte mất > 0, overrun > 0, bit lỗi vẫn 0.
- **Vì sao chiều B chậm hơn:** IP không có bộ đệm phát; mỗi byte phải đợi byte trước phát xong rồi STM32 mới nạp byte kế (2 câu hỏi SPI ≈ 59 µs). Song công còn phải nhường SPI cho việc đọc chiều A.
- **Sự cố:** đang đo rút USB FT232RL → app báo mất kết nối, không treo; cắm lại, Kết nối, Áp dụng, đo tiếp.

**Nói:** "Chiều A đạt trần baud; chiều B thấp hơn vì IP không có FIFO phát và cầu SPI 2,25 MHz, đánh đổi để IP nhỏ cho chip Tiny Tapeout."
- [ ] Đạt
