# Kịch bản demo APB-UART trên 2 board DE2-115

Nguồn: spec `APB_UART_Specification_vi.md`, `UART_APB_VerificationSpecification.xlsx` (sheet `Veri_spec`).
Mỗi kịch bản (KB) ghi **Làm gì** và **Đạt khi**. Kết quả "Đạt khi" lấy từ spec, ghi trước khi chạy; lúc demo chỉ tick Đạt / Không đạt.
Bản cập nhật 15/12 theo firmware mới (điều khiển theo dây, SPI 2,5 MHz) và kết quả thử board 15/12.

---

## 0. Chuẩn bị (làm theo đúng thứ tự)

1. **Nạp** board 1: `fpga1.sof`. Board 2: `fpga2.sof` (SPI 2,5 MHz) rồi `app.elf` mới. Lệnh: `HANDOFF.md` mục 8.
2. **Dây** giữa 2 board: SPI (cs_n, sclk, mosi, miso) + 4 dây trạng thái (tx_done, rx_done, parity_err, irq) + **GND chung**. Cáp CH340 vào cổng DB9 board 1.
3. **Reset:** KEY0 board 1 **trước**, KEY3 board 2 **sau**. (Ngược lại thì IP về 5N1, byte echo sai — xem KB12.)
4. **App** `UartDemo.exe`: chọn COM của cáp CH340 → bấm **Kết nối Nios** → bấm **Kết nối COM**.
5. **Kiểm cấu hình hai bên trùng nhau** (lỗi hay gặp nhất):
   - Khung PC (trên cùng): 115200, 8, None, 1.
   - Khung **"Cấu hình IP trên FPGA"**: cũng phải là 115200 / 8 / None / 1. Ô Baud ở đây có thể đang để **9600** — nếu bấm "Ghi lên FPGA" lúc đó, IP chuyển 9600 còn PC vẫn 115200 → chỉ nhận rác.
6. **Kiểm dây:** để yên 1 phút. Khung Chẩn đoán phải báo `mis = 0`. Khác 0 → sửa dây trước khi làm tiếp.
7. Mặc định: Nios echo bật, SW0 = SW1 = SW2 = 0.

**Lưu ý chung**
- Bộ đếm `nhận / echo / parity / frame / overrun` nằm trong Nios, **cộng dồn từ lúc reset**. Nút **Xoá** trên app chỉ xoá màn hình và đếm Echo phía PC. Muốn đếm lại từ 0: nhấn **KEY3 board 2**.
- Muốn đổi khung bên PC: **Ngắt COM** → đổi ô (hoặc bấm **Giống FPGA**) → **Kết nối COM**. Windows chỉ áp khung lúc mở cổng.
- Trong dòng ST mọi số là **hex** (`n=C8` = 200); app đã đổi ra thập phân khi hiện.

**Bảng tra nhanh**

| Ở đâu | Ý nghĩa |
|---|---|
| App, khung Chẩn đoán | `mis`: dây lệch STAT (phải 0). `tmax`: vòng nhận byte lâu nhất, so với 1 ký tự. `drop`: byte echo bỏ vì hàng đợi đầy. `tslow`: vòng có lệnh/hiển thị (chỉ tham khảo) |
| Board 2 LEDR16/15/14/13 | dây tx_done / rx_done / parity_err / irq (irq = có lỗi, vì IER = 4) |
| Board 2 LEDR7..0 | STAT (bit 0 tx_done, 1 rx_done, 2 parity_err, 3 rx_busy, 4 tx_dis, 5 rx_dis, 6 frame_err, 7 overrun); cập nhật chậm (50 ms) |
| Board 2 LEDR8 / LEDR17 | fault firmware / lỗi SPI (B6 ≠ 0) |
| Board 2 LEDG7..0, LEDG8 | byte nhận cuối, echo bật |
| Board 2 HEX | SW1 = 0: baud + khung (`1152 8n1`); SW1 = 1: số byte nhận + byte cuối; HEX3 = `H` khi HOLD |
| Board 1 SW0 | 1 = chặn IP phát (cts_n = 1) |
| Board 2 SW2 | 1 = HOLD (Nios ngừng đọc byte) |

---

## 1. Bảng phủ: mọi tính năng UART → kịch bản

| Nhóm tính năng (spec) | Trường hợp | KB |
|---|---|---|
| Reset, thanh ghi | Giá trị reset (KB1); ghi rồi đọc lại CFG/BAUD/IER (KB2 chuẩn bị) | KB1, KB2 |
| Phát + thu cơ bản | 1 byte, tx_done/rx_done, đọc RXDATA xoá cờ | KB2 |
| Khung (CFG) | 24 dạng khung, che bit khi < 8 bit | mô phỏng (mục 3) |
| Baud | 7 mức bắt buộc + 3 mức cộng điểm | mô phỏng (mục 3); 115200 dùng xuyên suốt demo |
| Dung sai baud | ±1,9 % đạt; ±4,8 % lỗi | KB3 |
| Lỗi parity | parity sai, parity chẵn/lẻ ngược | KB4 |
| Lỗi frame | stop bit sai (lệch baud, lệch khung) | KB5 |
| Overrun | bộ đệm 1 byte đầy, byte mới bị bỏ | KB6 |
| Bắt tay cts_n | chặn phát, nhả thì phát tiếp | KB7 |
| Bắt tay rts_n | báo bộ đệm đầy; RTS/CTS với PC | KB7 |
| Ngắt | 3 nguồn (tx_done, rx_done, lỗi), theo mức, xoá ngắt | KB8 |
| Tắt phát / thu | tx_dis, rx_dis, rts_n khi rx_dis | KB9 |
| Lỗi APB qua SPI | E5 (div_int = 0), E4 (đổi cấu hình khi bận) | KB10 |
| Truyền liên tục | bên phát gửi sát nhau, giới hạn hệ thống | KB11 |
| Reset không đồng bộ | reset lẻ 1 board | KB12 |
| Không demo được | E1, E2, E3, cmd_err, soft reset, xung nhiễu start bit… | mục 3 |

---

## 2. Các kịch bản

### KB1. Giá trị thanh ghi sau reset
- **Mục đích:** sau reset, thanh ghi IP đúng giá trị spec; Nios đọc được qua SPI.
- **Làm:**
  1. Nhấn **KEY0 board 1** (chỉ reset IP; Nios vẫn chạy, chưa biết IP bị reset).
  2. App: bấm **Đọc lại (DUMP)** (Nios đọc lại thanh ghi IP qua SPI).
- **Đạt khi:**
  - FPGA: board 2 HEX = `1152 5n1`; LEDR7..0 chỉ LEDR0 sáng (STAT = 0x01); LEDR17 tắt. Board 1 LEDG0 (tx_done) sáng, LEDG2 (irq) tắt.
  - App: `STAT 0x01, CFG 0x00 (5N1), BAUD 0x900D, IER 0x0, B6 0x00`.
- **Lưu ý:** khung Chẩn đoán lúc này có thể đỏ (`mis` tăng khi giữ KEY0; `tmax` so với khung 5N1) — bỏ qua, KB2 bước chuẩn bị sẽ đưa về bình thường.
- [ ] Đạt

### KB2. Gửi và nhận một ký tự
- **Mục đích:** Nios ghi cấu hình xuống IP được; IP nhận đúng 1 byte, Nios đọc, IP phát lại đúng.
- **Chuẩn bị:** nhấn **KEY3 board 2** — Nios khởi động lại, ghi 115200 8N1, IER = 4 xuống IP rồi đọc lại; bộ đếm về 0.
  - FPGA: board 2 HEX = `1152 8n1`; LEDR8 (fault) tắt.
  - App: ô Sự kiện có `EV boot`; DUMP thấy `CFG 0x03, IER 0x4, B6 0x00`. Để yên 1 phút: `mis = 0`.
- **Làm:** gõ `A`, bấm **Gửi**. Gạt SW1 = 1 ở board 2.
- **Đạt khi:**
  - Ô RX của app nhận `A`; dòng Echo: khớp 1.
  - Board 2: LEDG = `0x41` (01000001); HEX1–0 = `41`, HEX7–6 tăng 1.
  - Khung Chẩn đoán: `nhận` và `echo` tăng 1, lỗi 0.
- [ ] Đạt

### KB3. Dung sai baud
- **Mục đích:** bộ thu chịu được hai bên lệch nhau ±2 %, lệch ±5 % thì báo lỗi.
- **Làm:** PC giữ 115200. App chỉ chọn được baud chuẩn, nên gõ lệnh BAUD lệch bằng `juart-terminal` (bấm **Ngắt Nios** trên app trước, xong thì Kết nối Nios lại), lần lượt:

| Lệnh | Chu kỳ/bit | Lệch | Đạt khi (gõ `Hello`) |
|---|---|---|---|
| `BAUD 500D` | 213 | +1,9 % | nhận đúng `Hello` |
| `BAUD D00D` | 221 | −1,8 % | nhận đúng `Hello` |
| `BAUD F00C` | 207 | +4,8 % | rác hoặc frame_err tăng |
| `BAUD 400E` | 228 | −4,8 % | rác hoặc frame_err tăng |

- Xong: `BAUD 900D`.
- [ ] Đạt

### KB4. Lỗi parity
- **Mục đích:** IP phát hiện parity sai.
- **Làm:**
  1. IP: 8**O**1 (Ghi lên FPGA). PC: 8**E**1 (Ngắt COM → đổi Parity → Kết nối COM). Gõ `Hello`.
  2. IP: 8E1. PC: 8**N**1. Gõ `Hello`.
- **Đạt khi:**
  - Bộ đếm **parity** tăng; LEDR14 + LEDR2 board 2 sáng; LEDR13 (irq = lỗi) sáng.
  - Đèn parity_err trên app sáng và giữ tới khi bấm Xoá.
- Xong: cả hai 8N1.
- [ ] Đạt

### KB5. Lỗi frame
- **Mục đích:** IP phát hiện **stop bit sai** (frame_err). Bộ thu lấy mẫu bit stop ở đúng vị trí theo khung **của IP**; nếu ở đó đường dây là 0 (không phải 1) thì báo frame_err.
- **Vì sao phải làm khung dài khác nhau:** frame_err chỉ xảy ra khi bit stop của IP rơi vào một bit **0** của PC. Nếu hai khung dài bằng nhau (ví dụ PC 8N1 và IP 7O1, cùng 10 bit) thì stop hai bên trùng chỗ → **không** có frame_err (chỉ có thể có parity_err).

```
Bước 2: PC 8E1 (11 bit), IP 8N1 (10 bit), gửi 'A' = 0x41 (hai bit 1 -> parity chẵn = 0)
bit:      0      1..8       9           10
PC 8E1:  start  d0..d7     parity=0    stop
IP 8N1:  start  d0..d7     STOP?  <- đọc thấy 0  => frame_err
```

- **Làm:**
  1. **Lệch baud:** PC 57600, IP 115200 (Ngắt COM → PC chọn 57600 → Kết nối COM), gõ `Hello`. Bit của PC dài gấp đôi, IP lấy mẫu lệch hẳn → stop rơi vào bit 0 → frame_err.
  2. **Lệch độ dài khung:** cả hai 115200; IP **8N1** (Ghi lên FPGA), PC **8E1** (Ngắt COM → Parity = Even → Kết nối COM). Gửi `A`.
- **Đạt khi:**
  - FPGA board 2: **LEDR6** (frame_err) sáng; **LEDR13** (irq = có lỗi, vì IER = 4) sáng.
  - App: bộ đếm **frame** tăng; đèn frame_err giữ tới khi bấm Xoá.
  - Bước 2: ký tự có parity chẵn = 1 (ví dụ `C` = 0x43, ba bit 1) thì **không** lỗi frame — đúng như sơ đồ, dùng để đối chứng.
- **Xong:** cả hai 115200 8N1.
- [ ] Đạt

### KB6. Overrun
- **Mục đích:** bộ đệm nhận 1 byte; đầy thì **giữ byte cũ, bỏ byte mới**, bật overrun.
- **Làm:** tick **Tạm dừng đọc (HOLD)** trên app (hoặc SW2 board 2 = 1). Gửi `A`, rồi gửi `B`. Bỏ tick HOLD.
- **Đạt khi:**
  - Lúc HOLD: HEX3 = `H`; sau `B`: LEDR7 (overrun) sáng.
  - Bỏ HOLD: app nhận lại `A` (không có `B`); bộ đếm overrun = 1.
- [ ] Đạt

### KB7. Bắt tay luồng (cts_n, rts_n)
- **Mục đích:** hai dây bắt tay của IP làm đúng spec:
  - **cts_n** (vào IP): = 1 thì IP **không được phát**; = 0 thì phát tiếp.
  - **rts_n** (ra từ IP): = 1 khi IP **đầy** (có byte chưa đọc, hoặc rx_dis) để báo bên kia dừng gửi.

```
          PC (CH340)                         Board 1 (IP)
  ô "PC RTS" / driver  ── RTS ──►  cts_n = SW0 OR (PC RTS tắt)   → LEDR2 board 1
  dòng "PC CTS" trên app ◄── CTS ──  rts_n (1 = IP đầy)           → LEDR1 board 1
```

- **Trên app có 2 chế độ, khác nhau ở chỗ đổi được lúc nào:**
  - **Không bắt tay** (ô "Bắt tay RTS/CTS" bỏ tick): RTS do **ô "PC RTS"** quyết định — ô này bấm được **ngay cả khi đang Kết nối COM**.
  - **Có bắt tay**: driver Windows tự lái RTS và tự dừng gửi khi CTS tắt. Ô "Bắt tay RTS/CTS" **bị khoá khi COM đang mở** (Windows chỉ áp chế độ này lúc mở cổng) → muốn đổi phải **Ngắt COM → tick → Kết nối COM**.

#### Phần A — không bắt tay (COM đang mở, ô Bắt tay bỏ tick)
| Bước | Làm | Nhìn trên FPGA | Đạt khi |
|---|---|---|---|
| A1 | Board 1 gạt **SW0 = 1**, gõ `A`, chờ 3 s, gạt SW0 = 0 | Board 1 LEDR2 (cts_n) sáng khi SW0 = 1; board 2 LEDR16 (tx_done) tắt lúc chờ | Lúc SW0 = 1 app không nhận echo; sau 2 s app có dòng `EV TX cho qua 2 s`; gạt SW0 = 0 → nhận `A` |
| A2 | **Bỏ tick "PC RTS"**, gõ `B`, rồi tick lại | Board 1 LEDR2 sáng khi bỏ tick | Bỏ tick → không echo; tick lại → nhận `B` |
| A3 | Bật **HOLD**, gõ `C`; nhìn rồi bỏ HOLD | Board 1 **LEDR1 (rts_n) sáng** khi `C` nằm chờ trong IP; tắt khi bỏ HOLD | App dòng "PC CTS: off = IP đầy" khi HOLD, về "asserted" khi bỏ HOLD; nhận `C` |

#### Phần B — có bắt tay (Ngắt COM → tick "Bắt tay RTS/CTS" → Kết nối COM)
| Bước | Làm | Nhìn trên FPGA | Đạt khi |
|---|---|---|---|
| B1 | Bật **HOLD**, gửi `XYZ` **một lần**; chờ 2 s; bỏ HOLD | Board 1 LEDR1 sáng khi IP đầy; board 2 **LEDR7 (overrun)** sáng | App nhận **`XZ`**: `X` vào IP → rts_n = 1 → CTS tắt → PC dừng, **nhưng CH340 dừng trễ 1 byte** nên `Y` vẫn tới và bị bỏ (overrun = 1); `Z` được PC giữ lại, gửi sau khi bỏ HOLD |
| B2 | Đối chứng: **bỏ bắt tay** (Ngắt COM → bỏ tick → Kết nối COM), lặp lại B1 | như B1 | App chỉ nhận **`X`**: không bắt tay thì PC gửi luôn cả `Y`, `Z` → mất cả hai |

- **Kết luận nói khi demo:** bắt tay **có tác dụng** (B1 giữ được `Z`, B2 thì mất), nhưng **không cứu hết** được vì IP chỉ có 1 byte đệm mà CH340 dừng trễ 1 byte. Khi truyền liên tục không HOLD, Nios đọc byte trong vài chục µs nên CTS gần như không tắt → bật/tắt bắt tay cho kết quả như nhau (xem KB11).
- **Xong:** bỏ tick Bắt tay (Ngắt COM → bỏ tick → Kết nối COM), tick PC RTS, SW0 = 0, HOLD tắt.
- [ ] Đạt

### KB8. Ngắt
- **Mục đích:** 3 nguồn ngắt, ngắt theo mức, tự xoá khi nguyên nhân hết.
- **Làm:** khung IP không có ô IER → dùng `juart-terminal` (Ngắt Nios trước) gõ `IER …`, nhìn **LEDR13 board 2** (dây irq):

| Lệnh | Tình huống | Đạt khi irq (LEDR13) |
|---|---|---|
| `IER 0` | bất kỳ | tắt |
| `IER 1` (tx_done) | IP rảnh | sáng |
| `IER 2` (rx_done) | HOLD 1, gửi 1 byte | sáng; `HOLD 0` (Nios đọc) → tắt |
| `IER 4` (lỗi) | gửi byte lệch parity | sáng; tắt sau khi Nios đọc byte |

- Xong: `IER 4` (chế độ của firmware).
- [ ] Đạt

### KB9. Tắt bộ phát / bộ thu
- **Mục đích:** CFG tx_dis, rx_dis; STAT chép lại hai bit này; rts_n = 1 khi rx_dis.
- **Làm (juart-terminal):** `CFG 23` (tx_dis) → gõ `A`. `CFG 43` (rx_dis) → gõ `B`. Cuối: `CFG 03`.
- **Đạt khi:**
  - tx_dis: IP nhận `A` (đếm nhận tăng) nhưng không phát lại; LEDR4 sáng.
  - rx_dis: đếm nhận không tăng; LEDR5 sáng; "PC CTS: off".
- [ ] Đạt

### KB10. Lỗi APB báo qua SPI
- **Mục đích:** IP từ chối ghi sai bằng pslverr (E5, E4), firmware báo lỗi.
- **Làm:**
  - (a) juart-terminal: `BAUD 9000` (div_int = 0).
  - (b) SW0 board 1 = 1, gõ `A` (IP kẹt chờ phát); trên app chọn baud khác → **Ghi lên FPGA**. Chờ 3 s. SW0 = 0.
- **Đạt khi:**
  - (a) `B6 = 0x01`, LEDR17 sáng, LEDR8 (fault) sáng; BAUD đọc lại vẫn `900D`.
  - (b) Firmware không ghi khi IP bận; quá 2 s → fault (LEDR8). BAUD giữ nguyên.
- Xong: KEY3 board 2 để xoá fault.
- [ ] Đạt

### KB11. Truyền liên tục nhiều dữ liệu (giới hạn hệ thống)
- **Mục đích:** PC gửi một chuỗi dài sát nhau (không nghỉ giữa các byte) ở các mức baud; đo IP + Nios nhận kịp bao nhiêu, có và không có bắt tay RTS/CTS.
- **Chuỗi dùng (200 ký tự):**
  `UART IP demo on two DE2-115 boards. Board 1 runs the APB UART IP, board 2 runs a Nios V that reads it over SPI. This line is sent in one burst to check the receiver keeps up without any overrun!`
- **Mỗi lần đo (mọi bước dưới đây):**
  1. **KEY3 board 2** (đếm về 0). KEY3 đưa IP về 115200, nên làm bước này **trước** khi đổi baud. Bấm **Xoá** trên app.
  2. Đổi baud **cả hai bên**: khung IP chọn Baud chuẩn → **Ghi lên FPGA**; rồi **Ngắt COM → Giống FPGA → Kết nối COM**. Kiểm HEX board 2 hiện đúng baud.
  3. Dán chuỗi, bấm **Gửi** một lần. Chờ 2 s, bấm **DUMP**.
  4. Ghi: `nhận` (Nios) / 200, `overrun`, `tmax`, dòng Echo (khớp / sai / chờ). Nhìn board 2 **LEDR7** (overrun) và **LEDR13** (irq).
- **Giới hạn tính trước (ghi trước khi đo):** mỗi byte cần **3 khung SPI = 67,2 µs** + CPU Nios (đo 15/12: vòng nhận ~90–120 µs). Byte tới nhanh hơn thế thì bị đè (overrun: IP giữ byte cũ, bỏ byte mới).

#### Phần A — không bắt tay (ô "Bắt tay RTS/CTS" bỏ tick, "PC RTS" tick)

| Baud | 1 ký tự (8N1) | Dự kiến nhận / 200 | Ghi chú |
|---|---|---|---|
| 9600 – 57600 | 1042 – 174 µs | 200 / 200, overrun 0 | đối chứng: Nios dư thời gian |
| **115200** | 86,8 µs | ~197 / 200 (đo 15/12: mất ~1,3 %) | sát giới hạn |
| **230400** | 43,4 µs | ~95 / 200 (≈ 1 byte mỗi 2) | ước lượng |
| **460800** | 21,7 µs | ~50 / 200 | ước lượng |
| **921600** | 10,9 µs | ~25 / 200, hoặc rác | 1 khung SPI (22,4 µs) đã dài hơn 1 ký tự; trên 230400 chip RS-232 (ZT3232 + cáp) có thể làm hỏng cả ký tự đơn |

- **Đạt khi:** số nhận ≈ bảng (±20 %), **overrun > 0 ở mọi mức ≥ 115200**, `mis = 0`. Đây là phép đo giới hạn, không phải "phải nhận đủ".
- **Nếu ra rác** (ký tự lạ, frame_err tăng) ở 460800/921600 mà gõ **từng phím** cũng sai → giới hạn chip RS-232, không phải overrun; ghi lại riêng.

#### Phần B — có bắt tay RTS/CTS (Ngắt COM → tick "Bắt tay RTS/CTS" → Kết nối COM)

Lặp đúng các mức của phần A.

| Baud | Dự kiến với cáp CH340 + driver 3.5.2019.1 | Dự kiến nếu cáp tôn trọng CTS (FTDI) |
|---|---|---|
| 115200 → 921600 | **giống phần A** (cùng số nhận, cùng overrun) | nhận 200 / 200, overrun 0, chỉ chậm hơn |

- **Vì sao giống phần A:** đo 15/12 (`cts_check.ps1`): CTS tắt tới đúng PC (`CtsHolding = False`) nhưng driver CH340 3.5.2019.1 **vẫn phát** (`BytesToWrite = 0`). Driver 4.0 thì không mở được cổng với chip này.
- **Thấy trong lúc gửi:** board 1 **LEDR1 (rts_n)** chớp — IP vẫn báo đầy đúng spec; dòng "PC CTS" trên app có thể chớp "off".
- **Đạt khi:** phía IP đúng spec (rts_n lên khi đầy); kết quả nhận ghi lại để so với phần A.
- [ ] A đo xong   - [ ] B đo xong

### KB12. Reset lẻ một board
- **Mục đích:** thấy vì sao phải reset đúng thứ tự (reset không đồng bộ).
- **Làm:** đang chạy, chỉ nhấn **KEY0 board 1**, gõ `A`. Rồi KEY3 board 2, gõ lại `A`.
- **Đạt khi:** sau KEY0: IP về 5N1 (DUMP thấy `CFG 0x00`), echo sai (ví dụ `\x01`). Sau KEY3: chạy bình thường.
- [ ] Đạt

---

## 3. Không demo được trên board (kiểm bằng mô phỏng)

| Mục | Lý do |
|---|---|
| E1 (địa chỉ sai), E2 (ghi RXDATA), E3 (ghi TXDATA khi bận), cmd_err | Firmware chưa có lệnh ghi thô (`RAW`) |
| Soft reset (CTRL bit 8) khi đang phát / nhận | Như trên |
| 5 bit + 2 stop | Windows không mở được khung này |
| Xung nhiễu ở start bit, huỷ khung SPI, đồng bộ đầu vào | Cần tạo tín hiệu lỗi có điều khiển |
| Pha APB, pready, pstrb; soft_rst cùng start_tx; D nhỏ nhất ở mức tick | Theo từng chu kỳ clock, không thấy từ board |
| Đủ 24 dạng khung, 10 mức baud | Lược khỏi demo cho gọn (15/12); đã PASS trong mô phỏng RTL và GLS |
| Baud > 230400 qua DB9 | Chip RS-232 giới hạn (cần USB-TTL) |

## 4. Dự phòng nếu KB11 ở 115200 không đạt

1. Demo chuỗi 200 ký tự ở **57600**; ở 115200 gửi chuỗi ngắn / gõ từng phím.
2. Giải thích bằng số: 1 byte cần 3 khung SPI × 22,4 µs = 67,2 µs; 1 ký tự ở 115200 = 86,8 µs; phần còn ~19 µs cho CPU Nios — hiện thiếu vài µs (`tmax`).
3. Hướng cải tiến (chưa làm): bớt khoảng hở giữa 7 byte SPI; ngắt PIO cho riêng RX; hoặc pclk FPGA1 50 MHz + SPI 5 MHz.

## 5. Vì sao kết quả đáng tin

1. **Dự kiến ghi trước** từ spec, không chỉnh theo kết quả.
2. **Bên kiểm độc lập:** PC dùng CH340 + driver Windows (UART thương mại). App so từng byte gửi/nhận.
3. **Có ca âm:** lệch parity, lệch baud ±5 %, HOLD, `BAUD 9000` đều phải báo lỗi.
4. **Kiểm chéo:** ghi thanh ghi đều đọc lại; B6 báo pslverr; dây so với STAT (`mis`).
5. **Cùng RTL đã qua:** testbench RTL 87 test PASS; Yosys 20/20; GLS tt/ss/ff 20/20; GLS hidden ss 107/108 (H4.31 FAIL, đang mở); mô phỏng FPGA1 16/16; mô phỏng 2 board 12/12; lint sạch.

**Giới hạn nói rõ:** FPGA không phải chip sky130 (timing chip kiểm bằng STA/GLS); baud > 230400 bị chip RS-232 giới hạn; truyền liên tục bị giới hạn bởi cầu SPI và IP không có FIFO.
