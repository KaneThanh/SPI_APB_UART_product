# Testplan app PC demo UART (viết từ spec, trước khi viết code)

Nguồn: `docs/specs/APB_UART_Specification_vi.md` (nhánh main) và giao thức dòng chữ đã chốt.
Chạy: `UartDemo.exe --self-test` → ghi `self-test.txt` (PASS/FAIL từng mục), không mở COM, không chạy juart-terminal.

## Giao thức Nios ↔ PC (JTAG UART, mỗi lệnh một dòng)

Nios → PC:
- `ST stat=HH rx=HH cfg=HH baud=HHHH ier=H pin=bbbb b6=HH n=a/b/c/d/e/f hold=b` (`hold` có từ bản firmware 14/12; thiếu thì coi là 0)
  - `pin` = 4 chân GPIO theo thứ tự tx_done, rx_done, parity_err, irq (ký tự `0`/`1`)
  - `b6` = byte B6 của khung SPI gần nhất: bit 0 pslverr, bit 1 cmd_err
  - `n` = bộ đếm: nhận / echo / parity_err / frame_err / overrun / pslverr
- `EV <chữ tự do>`: sự kiện, app chỉ ghi log
- Dòng khác: ghi log, không lỗi

PC → Nios: `CFG HH`, `BAUD HHHH`, `IER H`, `ECHO 0|1`, `HOLD 0|1`, `DUMP`

## Ca kiểm

| ID | Hàm | Đầu vào | Kỳ vọng | Lý do (spec) |
|---|---|---|---|---|
| S1 | DecodeStat | 0x00 | không cờ nào | — |
| S2 | DecodeStat | 0x83 | tx_done, rx_done, overrun | H-17 / T-3.3.3: STAT = 0x83 |
| S3 | DecodeStat | 0x47 | tx_done, rx_done, parity_err, frame_err | C-07: STAT = 0x47 |
| S4 | DecodeStat | 0x31 | tx_done, tx_dis, rx_dis | T-2.4.3.1: STAT[5:4] = CFG[6:5] |
| C1 | DecodeCfg | 0x00 | `5N1` | CFG reset = 0x00 (5N1) |
| C2 | DecodeCfg | 0x03 | `8N1` | [1:0] = N − 5 |
| C3 | DecodeCfg | 0x07 | `8N2` | bit 2 = 2 stop |
| C4 | DecodeCfg | 0x1B | `8E1` | bit 3 parity bật, bit 4 = chẵn |
| C5 | DecodeCfg | 0x0B | `8O1` | bit 4 = 0 → lẻ |
| C6 | DecodeCfg | 0x63 | `8N1 tx_dis rx_dis` | bit 5, bit 6 |
| B1 | BaudRate | 0x900D | 115 207 (25e6 / 217) | div_int = [11:0] = 13, div_frac = [15:12] = 9 |
| B2 | BaudRate | 0x200E | 110 619 (25e6 / 226) | H-04 |
| B3 | BaudRate | 0x0001 | 1 562 500 (25e6 / 16) | C-01 |
| B4 | BaudRate | 0x9000 | không hợp lệ (div_int = 0) | E5 |
| I1 | DecodeIer | 0x07 | tx_done_ie, rx_done_ie, err_ie | IER[2:0] |
| I2 | DecodeIer | 0x02 | rx_done_ie | — |
| P1 | ParseStatus | dòng `ST` đầy đủ | đọc đúng mọi trường | giao thức |
| P2 | ParseStatus | thiếu `baud=` | báo lỗi, không trả kết quả nửa vời | tránh hiện số sai |
| P3 | ParseStatus | `stat=ZZ` | báo lỗi hex | — |
| P4 | ParseStatus | thêm khóa lạ `foo=1` | vẫn đọc được | Nios đời sau thêm trường |
| P5 | ParseStatus | dòng `EV …` | không phải dòng trạng thái | — |
| P6 | ParseStatus | `b6=03` | pslverr = 1, cmd_err = 1 | B6 bit 0, bit 1 |
| K1 | Lệnh | CfgCommand(0x1B) | `CFG 1B` | giao thức |
| K2 | Lệnh | EchoCommand(false) | `ECHO 0` | giao thức |
| E1 | EchoChecker | gửi `AB`, nhận `AB` | khớp 2, sai 0, chờ 0 | echo đúng |
| E2 | EchoChecker | gửi `AB`, nhận `AC` | khớp 1, sai 1 | phát hiện byte sai |
| E3 | EchoChecker | gửi `ABC`, nhận `A` | khớp 1, chờ 2 | byte chưa về |
| E4 | EchoChecker | không gửi, nhận `X` | dư 1 | byte lạ (nhiễu, echo cũ) |
| F1 | BuildCfg | 8 bit, None, 1 stop | 0x03 | bảng CFG |
| F2 | BuildCfg | 8 bit, Even, 1 stop | 0x1B | bit 3 + bit 4 |
| F3 | BuildCfg | 7 bit, Odd, 2 stop | 0x0E | bit 2 + bit 3, bit 4 = 0 |
| F4 | BuildCfg | 5 bit, None, 1 stop | 0x00 | CFG reset |
| R1 | BaudValue | 115200 | 0x900D | 25e6/115200 ≈ 217 = 16·13 + 9 (spec) |
| R2 | BaudValue | 230400 | 0xD006 | ≈ 109 = 16·6 + 13 (bảng H-03) |
| R3 | BaudValue | 460800 | 0x6003 | ≈ 54 = 16·3 + 6 (bảng H-03) |
| R4 | BaudValue | 921600 | 0xB001 | ≈ 27 = 16·1 + 11 (bảng H-03) |
| R5 | BaudValue | 9600 | 0xC0A2 | ≈ 2604 = 16·162 + 12 |
| K3 | Lệnh | BaudCommand(0x900D) | `BAUD 900D` | giao thức |
| W1 | PcFrameError | 5 bit, 2 stop | báo lỗi (Windows không cho 5 bit + 2 stop) | giới hạn SerialPort |
| W2 | PcFrameError | 8 bit, 2 stop | hợp lệ (null) | — |
| W3 | PcFrameError | 5 bit, 1 stop | hợp lệ (null) | — |
| E5 | EchoChecker | gửi `AB`, nhận `A`, rồi Reset() | khớp 0, sai 0, chờ 0, dư 0 | nút Xoá bắt đầu đợt thử mới |
| P7 | ParseStatus | dòng có `hold=1` / không có `hold` | Hold = true / false | HOLD qua lệnh hoặc SW2 |
| K4 | Lệnh | HoldCommand(true) | `HOLD 1` | giao thức |
| G1 | LatchErrors | trước 0x00, STAT 0x83 rồi 0x01 | 0x80 giữ nguyên sau lần 2 | cờ lỗi chỉ sống tới khi đọc RXDATA; đèn phải giữ đến khi bấm Xoá |
| G2 | LatchErrors | trước 0x00, STAT 0x47 | 0x44 (parity_err, frame_err), không giữ bit thường | chỉ 3 cờ lỗi [2], [6], [7] |
| G3 | LatchCounters | đếm trước 0/0/0/0/0/0, sau 2/2/1/0/3/0 | bật parity_err (0x04) và overrun (0x80) | firmware gộp dòng ST, cờ có thể không kịp xuất hiện trong STAT gửi lên |
| P8 | ParseStatus | dòng có ` mis=3 tmax=61 drop=0` | Mis = 3, Tmax = 61, Drop = 0 | firmware mới (bổ sung 3, chẩn đoán dây / CPU / hàng đợi) |
| P9 | ParseStatus | dòng không có mis/tmax/drop | cả 3 = null (app hiện "—") | firmware cũ vẫn dùng được |
| P10 | ParseStatus | `mis=x` | báo lỗi số | tránh hiện số sai |
| T1 | CharTimeUs | CFG 0x03 (8N1, 10 bit), BAUD 0x900D | 86,8 µs (10·217/25 MHz) | ngân sách tmax ở 115200 |
| T2 | CharTimeUs | CFG 0x1B (8E1, 11 bit), BAUD 0xC0A2 | 1145,76 µs (11·2604/25 MHz) | khung có parity dài hơn |
| T3 | CharTimeUs | BAUD 0x9000 (div_int = 0) | null | BAUD không hợp lệ |
| M1 | SimProto.Frame | 115200, CFG 0x03, bắt tay | `46 00 C2 01 00 03 01` | gói F tới board_sim |
| M2 | SimProto.Data | `AB` | `44 41 44 42` | gói D |
| M3 | SimProto.Rts | tắt | `52 00` | gói R |
| M4 | SimDecoder | `44` / `41 43 00 44` / `42 43 01` (gói bị cắt) | dữ liệu `AB`, CTS cuối = 1 | TCP cắt gói tuỳ ý |
| P11 | ParseStatus | `n=FA0/…` | nhận = 4000 | **từ 14/12 khuya: mọi số trong dòng ST là hex** (firmware bỏ snprintf, không phép chia); P1 dùng `n=C/B/1/0/2/0` = 12/11/1/0/2/0, P8 dùng `tmax=3D` = 61 |
| P12 | ParseStatus | `tslow=177` / thiếu | Tslow = 375 / null | vòng chậm tách khỏi tmax (15/12) |
| B5–B11 | ParseBaudInput (ô Baud tự nhập, 15/12) | `0x500D`→0x500D; `117371`→0x500D; trống→null không lỗi; `abc`→lỗi; `0x9000`→0x9000 (cho thử E5); `100`→lỗi (div_int > 4095); `0x1FFFF`→lỗi | KB3 dung sai baud, KB10 E5 làm trên app, không cần juart |
| SG1 | ParseStatus (STM32, 15/12) | dòng có ` tspi=18 sum=83` | Sum = 0x83, Tspi = 0x18 | firmware STM32 in sum, tspi dạng hex |
| SG2 | ParseStatus | `sum=FFFFFFFF` | `(uint)Sum == 0xFFFFFFFF` | sum là uint32 mod 2^32, int? giữ cùng bit |
| SG3 | ParseStatus | dòng không có sum, tspi | không lỗi, Sum = Tspi = null | firmware Nios cũ vẫn dùng được |
| SG4 | StageReport | gửi 400 tổng 0x1234, nhận 400 tổng 0x1234, echo 400/400 | `IP→CPU: 400/400 (100 %) \| CPU→PC: 400/400` | không mất |
| SG5 | StageReport | gửi 400 tổng 0x1234, nhận 380 tổng 0x1000, echo 380/380 | `IP→CPU: 380/400 (mất 20) \| CPU→PC: 380/380` | mất ở chặng 1 |
| SG6 | StageReport | gửi 400, nhận 400 cùng tổng, echo 390/400 | `IP→CPU: 400/400 (100 %) \| CPU→PC: 390/400 (mất 10)` | mất ở chặng 2 (CPU→PC), chặng 1 đủ |
| SG7 | StageReport | gửi 400 tổng 0x1234, nhận 400 tổng 0x1000, echo 400/400 | `IP→CPU: 400/400 (sai nội dung) \| CPU→PC: 400/400` | cùng số byte nhưng khác tổng = sai nội dung |
| LGA1 | ParseLog | `LG 2C 48656C` | true, idx 0x2C, 3 byte, end = -1 | dòng dữ liệu LOG |
| LGA2 | ParseLog | `LG END 12C` | true, end 0x12C, data null | dòng kết thúc |
| LGA3 | ParseLog | hex sai / dòng ST | false | không nhận nhầm |
| LGA4 | LogCompare | gửi ABCD, mốc 10, nhận idx 10–13 = ABCD | `LOG: khớp 4/4` | payload đúng |
| LGA5 | LogCompare | idx 12 nhận 0x58 | `LOG: lệch tại byte 2: gửi 0x43 nhận 0x58` | chỉ byte lệch đầu tiên |
| LGA6 | LogCompare | thêm idx 9 và 14 | `LOG: khớp 4/4 (ngoài vùng đã gửi: 2)` | byte trước mốc Xoá / sau byte cuối đã gửi |
| LGA7 | LogCompare | không có byte | `LOG: không có byte để so` | |
