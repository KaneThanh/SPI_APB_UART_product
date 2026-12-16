# Kế hoạch demo APB-UART: firmware STM32F103 và app PC

> **Cho agent thực thi:** dùng `superpowers:executing-plans` hoặc `superpowers:subagent-driven-development`, làm theo từng task. Các bước dùng ô `- [ ]` để theo dõi.

**Mục tiêu:** truyền dữ liệu thật qua IP `tt_um_hust_apb_uart` trên FPGA theo hai chiều, cấu hình IP từ PC, và đo throughput, BER cùng các lỗi ở nhiều baud và nhiều khung.

**Kiến trúc:** STM32F103 là SPI master của IP và là cầu nối USB với PC. PC nối vào IP bằng hai đường độc lập: FT232RL (UART) và USB của STM32 (SPI). App gửi dữ liệu biết trước vào một đầu, nhận ở đầu kia rồi so sánh.

**Công nghệ:** STM32CubeIDE, C, driver LL, USB CDC. App: Python ≥ 3.10, PySide6, pyserial, pyqtgraph, pytest, PyInstaller.

**Spec của IP:** [APB_UART_Specification.md](../specs/APB_UART_Specification.md), chủ yếu mục 4 (thanh ghi), 11 (ngắt) và 13 (SPI).

Kịch bản trình bày do người làm demo tự thiết kế. Tài liệu này chỉ chốt phần cứng, giao thức, chức năng và tiêu chí nghiệm thu.

## Ràng buộc chung

- Không sửa RTL trong `src/`. Mọi thứ của demo nằm trong thư mục mới `demo/`.
- `pclk` = 25 MHz. SCLK ≤ 2,5 MHz. F103 chạy 72 MHz, SPI1 chia 32 nên **SCLK = 2,25 MHz**; mức kế tiếp 4,5 MHz vi phạm spec.
- SPI mode 0, MSB trước, khung luôn đủ 56 bit (7 byte) trong một lần CS = 0.
- Mọi tín hiệu giữa các board là 3,3 V. Chỉ nối tín hiệu và GND, không nối nguồn giữa các board.
- IP chỉ giữ 1 byte RX chưa đọc và không có bộ đệm TX.
- FT232RL chỉ hỗ trợ khung 7 và 8 bit dữ liệu (theo datasheet). Khung 5 và 6 bit nằm ngoài phạm vi đo với adapter này.
- Chỉ dùng UART TTL. Không có RS232.

## Các trường hợp dễ gây lỗi khi demo

| Tình huống | Hành vi mong muốn | Task kiểm tra |
|---|---|---|
| Rút USB của FT232RL hoặc STM32 giữa lúc đo | App dừng phép đo, báo mất kết nối, không treo; cắm lại rồi kết nối được | A3 |
| SW0 chặn `cts_n`, `tx_done` ở mức 0 mãi | App báo "IP đang chờ CTS, kiểm tra SW0", không chờ vô hạn | A5 |
| Soft reset hoặc nhấn KEY0: IP về 115200 5N1, còn PC vẫn 230400 8N1 | Badge "PC ≠ IP" màu đỏ, có nút áp dụng lại cấu hình | A5 |
| Dùng khung 7 bit nhưng người dùng nhập ký tự > 0x7F | App báo lỗi trước khi gửi, không tự cắt bit | A4 |
| Đo lâu: số thứ tự gói quay vòng, log phình to | Kết quả vẫn đúng, RAM không tăng liên tục | A1, A4 |

---

# Phần 1. Phần cứng

```
            ① gửi / ② nhận                                  ③ gửi / ④ nhận
PC app ─USB─ FT232RL ─ TX, RX, CTS ─ FPGA (IP) ─ SPI + 4 chân trạng thái ─ STM32F103 ─USB CDC─ PC app
```

### FT232RL và FPGA (DE2-115, JP5)

| FT232RL | Hướng | Tín hiệu IP | GPIO / chân FPGA |
|---|---|---|---|
| TX | → | `rx` (`ui_in[0]`) | GPIO[11] / PIN_AF16 |
| RX | ← | `tx` (`uo_out[0]`) | GPIO[12] / PIN_AD19 |
| CTS | ← | `rts_n` (`uo_out[1]`) | GPIO[13] / PIN_AF15 |
| GND | – | GND | JP5 chân 12 hoặc 30 |
| VCC, DTR | để hở | | |

Jumper của FT232RL đặt ở 3,3 V. Trước khi nối, đo chân TX lúc nghỉ: phải khoảng 3,3 V.

### STM32F103 và FPGA

| STM32 | Hướng | Tín hiệu IP | GPIO / chân FPGA |
|---|---|---|---|
| PA4 (GPIO) | → | `spi_cs_n` | GPIO[0] / PIN_AB22 |
| PA5 (SPI1_SCK) | → | `spi_sclk` | GPIO[1] / PIN_AC15 |
| PA7 (SPI1_MOSI) | → | `spi_mosi` | GPIO[2] / PIN_AB21 |
| PA6 (SPI1_MISO) | ← | `spi_miso` | GPIO[3] / PIN_Y17 |
| PB1 (EXTI1, cạnh lên) | ← | `tx_done` | GPIO[4] / PIN_AC21 |
| PB0 (EXTI0, cạnh lên) | ← | `rx_done` | GPIO[5] / PIN_Y16 |
| PB11 (input) | ← | `parity_err` | GPIO[6] / PIN_AD21 |
| PB10 (EXTI10, cạnh lên) | ← | `irq` | GPIO[7] / PIN_AE16 |
| GND | – | GND | JP5 chân 12 hoặc 30 |

PA11/PA12 dành cho USB, PA13/PA14 cho SWD. Tám dây SPI và trạng thái giữ đúng như [sơ đồ hai board](../diagrams/so_do_demo_2_board.png). JP6 đặt 3,3 V. **JP5 chân 11 là 5 V: không được nối.**

### Top FPGA: `demo/fpga/fpga1_top.v`

Dùng lại `fpga1` sẵn có nếu còn mã nguồn. Yêu cầu:

- [ ] Tạo instance `tt_um_hust_apb_uart` từ `src/`, giữ nguyên RTL. Clock 25 MHz từ PLL (`CLOCK_50` / 2). `rst_n` = KEY0 và PLL đã khóa, nhả reset đồng bộ với clock.
- [ ] `cts_n` = **SW0**. SW0 = 0 cho phép IP phát, SW0 = 1 chặn phát.
- [ ] Bật pull-up yếu cho `rx` và `spi_cs_n`, để rút dây không sinh dữ liệu rác.
- [ ] LED: LEDG0 = `tx_done`, LEDG1 = `rx_done`, LEDG2 = `irq`, LEDR0 = `parity_err`, LEDR1 = `rts_n`, LEDR2 = `cts_n`.
- [ ] Quartus báo không có vi phạm timing ở 25 MHz.

---

# Phần 2. Giao thức USB giữa app và STM32

Hai bên làm song song được vì cùng theo mục này.

### 2.1. Khung bản tin

```
A5 | TYPE (1) | SEQ (1) | LEN (1, ≤ 200) | PAYLOAD (LEN) | CRC16 (2, byte thấp trước)
```

CRC-16/CCITT-FALSE (poly 0x1021, khởi tạo 0xFFFF), tính từ TYPE đến hết PAYLOAD. `crc16("123456789") = 0x29B1`. Số nhiều byte là little-endian. Khi CRC sai hoặc LEN > 200: bỏ một byte `A5` rồi tìm `A5` kế tiếp.

### 2.2. Các bản tin

| TYPE | Chiều | Tên | Payload | Trả lời |
|---|---|---|---|---|
| 0x01 | PC → STM | HELLO | – | 0x81: `ver u8 = 1, sclk_khz u16 = 2250, txq_size u16` |
| 0x02 | PC → STM | MODE | `flags u8`: bit 0 `auto_rx`, bit 1 `pc_rts` | 0x82: `flags u8` |
| 0x03 | PC → STM | SPI_XFER | 7 byte MOSI | 0x83: `result u8, MOSI[7], MISO[7]` |
| 0x04 | PC → STM | TX_DATA | 1–200 byte | 0x84: `accepted u8, free u16` |
| 0x05 | PC → STM | TX_FLUSH | – | 0x85: – |
| 0x06 | PC → STM | STATS_RESET | – | 0x86: – |
| 0x90 | STM → PC | RX_DATA | `first_index u32`, rồi các byte đọc từ RXDATA | – |
| 0x91 | STM → PC | RX_ERROR | `index u32, stat u8` | – |
| 0x92 | STM → PC | STATS (100 ms/lần) | mục 2.4 | – |

- Bản tin trả lời dùng lại SEQ của lệnh. Bản tin STM tự gửi dùng SEQ tăng dần riêng.
- `result`: 0 = đã chạy khung SPI; 1 = từ chối. Từ chối khi đọc RXDATA lúc `auto_rx = 1`, hoặc ghi TXDATA/`start_tx` lúc hàng đợi TX chưa rỗng. Khi từ chối, MISO toàn 0.
- TX_DATA nhận cả gói hoặc không nhận gì (`accepted` = LEN hoặc 0). App dựa vào `free` để không gửi quá.
- `pc_rts = 1` khi cổng UART phía PC bật RTS/CTS. Cờ này đổi luật lập lịch ở mục 3.2.
- Sau khi cấp nguồn: `auto_rx = 1`, `pc_rts = 0`.

**SPI_XFER là lệnh duy nhất để đọc và ghi thanh ghi.** App tự dựng khung 7 byte nên màn hình ③ hiện đúng các byte đi trên dây SPI.

### 2.3. Khung SPI mẫu (đã mô phỏng trên RTL)

| Thao tác | MOSI | MISO mong đợi |
|---|---|---|
| Đọc STAT sau reset | `04 00 00 00 00 00 00` | `00 00 00 00 00 01 00` |
| Đọc BAUD sau reset | `05 00 00 00 00 00 00` | `00 00 00 00 90 0D 00` |
| CFG = 8N1 | `82 00 00 00 00 03 00` | `00 00 00 00 00 00 00` |
| BAUD = 230400 | `85 00 00 00 D0 06 00` | `00 00 00 00 00 00 00` |
| IER = `err_ie` | `86 00 00 00 00 04 00` | `00 00 00 00 00 00 00` |
| TXDATA = 0x41 | `80 00 00 00 00 41 00` | `00 00 00 00 00 00 00` |
| CTRL.start_tx | `83 00 00 00 00 01 00` | `00 00 00 00 00 00 00`, `tx_done` = 0 |
| CTRL.soft_rst | `83 00 00 00 01 00 00` | `00 00 00 00 00 00 00` |
| Ghi CFG khi đang phát (E4) | `82 00 00 00 00 03 00` | `00 00 00 00 00 00 01` |
| Ghi BAUD = 0 (E5) | `85 00 00 00 00 00 00` | `00 00 00 00 00 00 01` |
| Lệnh sai (`cmd[6:4]` ≠ 0) | `10 00 00 00 00 00 00` | `00 00 00 00 00 00 02` |

Byte cuối của MISO: bit 0 = `pslverr`, bit 1 = `cmd_err`.

Bản tin USB mẫu để kiểm CRC:

| Nội dung | Byte trên USB |
|---|---|
| HELLO, SEQ 0 | `A5 01 00 00 AC FB` |
| MODE = 0x03, SEQ 1 | `A5 02 01 01 03 CA 5D` |
| SPI_XFER BAUD = 230400, SEQ 2 | `A5 03 02 07 85 00 00 00 D0 06 00 E5 4C` |
| SPI_XFER đọc STAT, SEQ 2 | `A5 03 02 07 04 00 00 00 00 00 00 4F 90` |
| TX_DATA "Hi", SEQ 3 | `A5 04 03 02 48 69 5C 14` |

### 2.4. Payload STATS (62 byte)

14 trường `u32` theo thứ tự: `now_us, rx_bytes, tx_bytes, parity_cnt, frame_cnt, overrun_cnt, spi_frames, spi_err, rx_drop, irq_edges, rx_first_us, rx_last_us, tx_first_us, tx_last_us`. Tiếp theo `rx_lat_max_us u16, tx_free u16, pins u8, flags u8`.

- `rx_drop`: số byte đã đọc từ IP nhưng mất vì ring buffer đầy. Phải luôn bằng 0.
- `spi_err`: số khung có MISO byte cuối ≠ 0.
- `rx_lat_max_us`: trễ lớn nhất từ cạnh lên `rx_done` đến lúc CS xuống cho khung đọc byte đó.
- `pins`: bit 0 `rx_done`, 1 `tx_done`, 2 `irq`, 3 `parity_err`. `flags` là giá trị MODE hiện tại.

---

# Phần 3. Firmware STM32

### 3.1. Cấu trúc

| File trong `demo/stm32/Core/` | Trách nhiệm |
|---|---|
| `Src/link.c`, `Inc/link.h` | Đóng gói và giải mã bản tin USB, CRC. C thuần, không phụ thuộc HAL |
| `Src/sched.c`, `Inc/sched.h` | Hàm chọn khung SPI kế tiếp. C thuần |
| `Src/engine.c`, `Inc/engine.h` | Chạy khung SPI bằng DMA, xử lý `rx_done`, `tx_done`, `irq`, bộ đếm |
| `Src/app.c` | Vòng lặp chính: nhận lệnh USB, gửi RX_DATA, RX_ERROR, STATS |
| `test/test_host.c` | Kiểm `link.c` và `sched.c` bằng gcc trên PC |

**Mô hình ngắt:**
- EXTI0 (`rx_done`), EXTI1 (`tx_done`), EXTI15_10 (`irq`) và DMA1 kênh 2 (SPI1_RX xong) có **cùng mức ưu tiên 0**. Chúng không cắt ngang nhau nên trạng thái engine không cần khóa.
- USB ở ưu tiên 2. Vòng lặp chính chỉ đọc/ghi ring buffer.
- Khi vòng lặp chính có việc mới, gọi `NVIC_SetPendingIRQ(EXTI0_IRQn)` để engine chạy trong ngữ cảnh ngắt. Không gọi engine trực tiếp từ vòng lặp chính.
- Ngắt chỉ đánh thức engine. Engine **luôn đọc mức của chân** để quyết định, nên không mất việc khi một cạnh đến lúc SPI đang bận.

### 3.2. Luật lập lịch (phần quan trọng nhất)

Mỗi lần SPI rảnh, chọn **đúng một** khung theo thứ tự sau, rồi xét lại từ đầu:

1. Vừa đọc STAT cho một byte có lỗi → đọc RXDATA của byte đó.
2. `auto_rx` và `rx_done` = 1 → đọc byte. Ngoại lệ: nếu `pc_rts = 1`, khung trước là khung RX và đang có việc khác chờ thì nhường một khung.
3. Đã ghi TXDATA mà chưa ghi CTRL → ghi `start_tx`.
4. Có SPI_XFER đang chờ → chạy nó.
5. Hàng đợi TX có dữ liệu, `tx_done` = 1 và `CFG.tx_dis` = 0 → ghi TXDATA.

Lý do, theo mô phỏng:
- Không có RTS thì RX phải được xét sau **từng** khung. Nếu gộp TXDATA, CTRL và một lần đọc RX thành chuỗi cố định, song công ở 230400 mất byte khi firmware trễ 3 µs mỗi khung. Với luật trên, trễ tới 13 µs vẫn không mất.
- Có RTS thì PC tự chờ, nên RX nhường được. Nếu không nhường, ở 460800 và 921600 chiều TX bị bỏ đói cho tới khi PC ngừng gửi.

### 3.3. Dùng `rx_done`, `tx_done`, `irq`

| Chân | Cách dùng |
|---|---|
| `rx_done` = 1 | Có byte chờ trong RXDATA. Đọc RXDATA làm chân này về 0 ở bit 8 của khung SPI |
| `tx_done` = 1 | IP rảnh, được ghi TXDATA rồi CTRL. Ghi khi bằng 0 sẽ bị E3 |
| `irq` | Firmware đặt `IER = 0x04` lúc khởi động, nên `irq` = 1 nghĩa là có lỗi `parity_err`, `frame_err` hoặc `overrun` |

**Xử lý lỗi khi IER = 0x04:**
- Trước khi đọc một byte, nếu `irq` = 1: đọc STAT trước, tăng bộ đếm theo bit 2 (parity), 6 (frame), 7 (overrun), gửi RX_ERROR, rồi mới đọc RXDATA. Đọc RXDATA sẽ xóa các cờ này.
- Overrun có thể xảy ra sau khi đã quyết định đọc RXDATA và bị chính lần đọc đó xóa. Vì vậy ISR của `irq` đặt cờ `irq_seen`. Sau khung RXDATA, nếu `irq_seen` = 1 mà chân `irq` = 0 thì tăng `overrun_cnt`. Xóa `irq_seen` mỗi khi chân `irq` đang bằng 0 sau khung RXDATA, và sau mỗi khung `OP_RX_STAT`.
- `overrun` là cờ dính: 9 byte bị bỏ liên tiếp vẫn chỉ là **một** lần overrun. Số byte mất do app tính, không lấy từ bộ đếm này.

**Khi app đổi IER sang giá trị khác** để demo ngắt: firmware chỉ đếm cạnh `irq_edges` và báo mức chân. Không dùng `irq` làm dấu hiệu lỗi, nếu không mỗi byte sẽ tốn thêm một khung STAT.

Firmware giữ bản sao của CFG và IER bằng cách theo dõi các khung SPI_XFER **không có lỗi**: cả ghi lẫn đọc CFG, IER. `soft_rst` đưa cả hai bản sao về 0 và xóa hàng đợi TX.

### Task S1: Clock và một khung SPI

**File:** `engine.c`, `engine.h`. **Cung cấp:** `void spi_frame_start(const uint8_t mosi[7])`; kết quả trả về trong ngắt DMA.

- [ ] SYSCLK 72 MHz từ HSE, USB 48 MHz (PLL / 1,5), APB2 72 MHz. SPI1: master, mode 0, 8 bit, chia 32, NSS phần mềm.
- [ ] CS xuống trước cạnh SCLK đầu tiên ≥ 200 ns. Kết thúc theo ngắt **DMA RX** (kênh 2), không theo DMA TX, rồi mới kéo CS lên. Giữ CS = 1 ít nhất 300 ns giữa hai khung.
- [ ] Nạp thử vòng lặp đọc BAUD. **Đạt khi:** MISO = `00 00 00 00 90 0D 00` trong 100 000 khung liên tiếp, không sai khung nào.
- [ ] Đo bằng máy hiện sóng hoặc logic analyzer: SCLK = 2,25 MHz, khung ≈ 24,9 µs. MISO đổi sau cạnh xuống tối đa khoảng 120 ns (mô phỏng, chưa kể dây và pad) trong nửa chu kỳ 222 ns, nên giữ dây dưới 20 cm.
- [ ] Commit.

### Task S2: USB và SPI_XFER

**File:** `link.c`, `link.h`, `app.c`, `test/test_host.c`.
**Cung cấp:** `uint16_t crc16(const uint8_t *p, uint32_t n)`; `uint32_t link_encode(uint8_t *out, uint8_t type, uint8_t seq, const uint8_t *pl, uint8_t len)` trả về số byte; `bool link_feed(link_rx_t *rx, uint8_t byte, link_msg_t *msg)` trả về `true` khi có bản tin đúng CRC.

- [ ] Viết test chạy trên PC trước: `crc16("123456789") == 0x29B1`; `link_encode` cho ra đúng 5 bản tin mẫu ở mục 2.3; một bản tin hỏng CRC đứng trước ba bản tin đúng thì cả ba vẫn được nhận; LEN = 201 bị bỏ.
- [ ] Chạy `gcc -Wall -I Inc test/test_host.c Src/link.c Src/sched.c -o t && ./t`, thấy lỗi, rồi viết `link.c` cho tới khi đạt.
- [ ] Nối với USB CDC. Trả lời HELLO, MODE, SPI_XFER.
- [ ] Chỉ gửi khi PC đã mở cổng (DTR = 1). Bản tin có tổng độ dài chia hết cho 64 phải gửi kèm gói rỗng (ZLP), nếu không PC có thể chờ mãi.
- [ ] **Đạt khi:** gửi tất cả khung mẫu ở mục 2.3 và nhận đúng MISO.
- [ ] Commit.

### Task S3: Lập lịch, RX và TX tự động

**File:** `sched.c`, `sched.h`, `engine.c`.
**Cung cấp:**

```c
typedef enum { OP_NONE, OP_RX_STAT, OP_RX_DATA, OP_XFER, OP_TX_DATA, OP_TX_START } op_t;
typedef struct {
    bool rx_done, tx_done, irq;              /* mức chân */
    bool auto_rx, pc_rts, tx_dis, err_irq;   /* err_irq: bản sao IER == 0x04 */
    bool stat_read, last_rx, tx_half, xfer;  /* trạng thái engine */
    uint16_t txq;                            /* số byte chờ phát */
} sched_in_t;
op_t sched_next(const sched_in_t *s);
```

- [ ] Viết test trên PC trước. Trạng thái nền: `auto_rx = 1, tx_done = 1, err_irq = 1`, còn lại bằng 0.

| Thêm vào trạng thái nền | Kết quả |
|---|---|
| – | `OP_NONE` |
| `rx_done` | `OP_RX_DATA` |
| `rx_done, irq` | `OP_RX_STAT` |
| `rx_done, irq, stat_read` | `OP_RX_DATA` |
| `rx_done, irq, err_irq = 0` | `OP_RX_DATA` |
| `rx_done, tx_half, txq = 5` | `OP_RX_DATA` |
| `rx_done, tx_half, pc_rts, last_rx` | `OP_TX_START` |
| `rx_done, pc_rts, last_rx` (không có việc khác) | `OP_RX_DATA` |
| `rx_done, pc_rts, last_rx, txq = 5, tx_done = 0` | `OP_RX_DATA` |
| `rx_done, auto_rx = 0, txq = 5` | `OP_TX_DATA` |
| `tx_half, xfer` | `OP_TX_START` |
| `xfer, txq = 5` | `OP_XFER` |
| `txq = 5, tx_done = 0` | `OP_NONE` |
| `txq = 5, tx_dis` | `OP_NONE` |

- [ ] Viết `sched_next` cho tới khi test đạt. Sau đó nối vào engine: hàng đợi TX 1024 byte, ring RX 2048 byte, mỗi ring một bên ghi và một bên đọc.
- [ ] Vòng lặp chính gom RX_DATA, gửi khi đủ 48 byte hoặc sau 1 ms.
- [ ] **Đạt khi:** 10 000 byte mỗi chiều ở 115200 8N1 không sai, không mất.
- [ ] Commit.

### Task S4: Lỗi, ngắt, thống kê

**File:** `engine.c`, `app.c`.

- [ ] Làm đúng mục 3.3. Bộ đếm thời gian µs 32 bit không quay vòng sớm: DWT ở 72 MHz tràn sau 59,6 s nên phải mở rộng hoặc dùng timer 1 MHz.
- [ ] STATS gửi 100 ms/lần. STATS_RESET đưa mọi bộ đếm và `rx_lat_max_us` về 0, `first_index` của RX_DATA bắt đầu lại từ 0.
- [ ] TX_FLUSH xóa hàng đợi nhưng vẫn gửi CTRL nếu TXDATA đã được ghi.
- [ ] Kiểm theo bảng (kết quả lấy từ mô phỏng RTL):

| Thử | Cách làm | Kết quả phải có |
|---|---|---|
| Ngắt TX | IER = 0x01, IP rảnh | `irq` = 1. Ghi IER = 0 thì `irq` = 0 |
| Ngắt RX | `auto_rx = 0`, IER = 0x02, PC gửi 1 byte | `irq` = 1. Đọc RXDATA thì `irq` = 0 |
| Overrun | 115200 8N1, IER = 0x04, tắt RTS ở PC, `auto_rx = 0`, gửi `30`…`39`, rồi đọc STAT và RXDATA | STAT = 0x83, RXDATA = 0x30 (giữ byte đầu), 9 byte bị bỏ, `irq_edges` tăng 1 |
| Parity | IP 8E1, PC 8O1, baud ≤ 115200 | Mỗi byte một `parity_cnt`, dữ liệu vẫn đúng |
| Frame | PC gửi BREAK 10 ms | Đúng 1 byte 0x00, STAT = 0x43, `frame_cnt` tăng 1 |
| Chờ CTS | SW0 = 1, gửi 1 byte từ STM32 | `tx_done` = 0 mãi. SW0 = 0 thì phát, `tx_done` = 1 |
| TX tắt | CFG = 0x23, gửi dữ liệu | Không phát gì, hàng đợi giữ nguyên |

- [ ] Commit.

### Task S5: Đo độ trễ và chạy bền

- [ ] Ở 230400 8N1 song công, không RTS, chạy 10 phút. **Đạt khi:** không mất byte, `rx_drop` = 0, `overrun_cnt` = 0. Khoảng nghỉ giữa hai khung SPI liên tiếp (CS lên đến CS xuống) nên ≤ 3 µs. Trên 13 µs là chắc chắn phải sửa, vì mô phỏng bắt đầu mất byte ở 15 µs.
- [ ] Nếu khoảng nghỉ quá lớn: bỏ hàm HAL trong ngắt, dùng LL hoặc ghi thẳng thanh ghi, bật `-O2`, đặt ISR trong RAM.
- [ ] Commit.

---

# Phần 4. App PC

### 4.1. Bốn màn hình

Đúng là bốn màn hình. Nên xếp **mỗi hàng là một chiều truyền**, để người xem so sánh trái với phải:

```
┌ FT232RL: [COM5▼][Kết nối] ●    STM32: [COM7▼][Kết nối] ●    PC CTS ●    rx_done ● tx_done ● irq ● parity ● ┐
├ Cấu hình: Baud [230400▼] Data [8▼] Parity [None▼] Stop [1▼] RTS/CTS [x]  [Áp dụng cho PC + IP]   PC = IP ✔ ┤
├──── Chiều A: PC → IP → STM32 ────────────────────┬──────────────────────────────────────────────────────────┤
│ ① UART: PC gửi (vào rx của IP)                   │ ④ STM32: nhận về (đọc RXDATA, trả lời lệnh)              │
│ [ô nhập ........] (ASCII/HEX) [Gửi] [File] [Lặp] │ lọc: [x] dữ liệu  [x] trả lời lệnh  [x] lỗi              │
├──── Chiều B: STM32 → IP → PC ────────────────────┼──────────────────────────────────────────────────────────┤
│ ③ STM32: gửi đi (dữ liệu TX, lệnh thanh ghi)     │ ② UART: PC nhận (từ tx của IP)                           │
│ [ô nhập ........] (ASCII/HEX) [Gửi] [File] [Lặp] │                                                          │
├ Phím tắt: Đọc STAT | Đọc tất cả | Soft reset | Baud ▼ | Khung ▼ | IER ▼ | TX on/off | RX on/off | HOLD RX ───┤
├ Hiệu năng: [Chiều A] [Chiều B] [Song công] [Bắt đầu] [Dừng] [Reset số đo] [Lưu CSV]   bảng số + đồ thị ─────┤
└──────────────────────────────────────────────────────────────────────────────────────────────────────────────┘
```

- **Đèn PC CTS** đọc từ FT232RL (`serial.cts`), phản ánh `rts_n` của FPGA. Xanh: `rts_n` = 0, IP sẵn sàng nhận. Đỏ: `rts_n` = 1. Khi đang truyền nhanh, `rts_n` đổi theo từng byte nên đèn chỉ là mẫu lấy 20 lần/giây. Muốn kiểm chắc chắn: bấm **HOLD RX**, gửi 1 byte từ ①, đèn phải đỏ; bỏ HOLD, đèn phải xanh.
- Các đèn `rx_done`, `tx_done`, `irq`, `parity_err` lấy từ STATS.
- Không có đèn cho `cts_n` của IP vì STM32 và PC không đọc được chân này; nhìn LEDR2 trên FPGA.

### 4.2. Phím tắt và cách hiển thị

Mỗi lần bấm, ③ ghi một dòng gồm giờ, tên thao tác, **7 byte HEX đi trên SPI**. ④ ghi dòng trả lời tương ứng. Ví dụ:

```
③ 12:03:04.125  GHI BAUD = 0xD006 (230400)     SPI 85 00 00 00 D0 06 00
④ 12:03:04.127  OK                              SPI 00 00 00 00 00 00 00
③ 12:03:06.310  ĐỌC STAT                        SPI 04 00 00 00 00 00 00
④ 12:03:06.312  STAT = 0x03: tx_done, rx_done   SPI 00 00 00 00 00 03 00
③ 12:03:09.001  GHI CFG = 0x1B (8E1)            SPI 82 00 00 00 00 1B 00
④ 12:03:09.003  LỖI pslverr: IP đang bận (E4)   SPI 00 00 00 00 00 00 01
```

Tuỳ chọn "Hiện khung USB" in thêm toàn bộ bản tin `A5 …`. Có thêm ô "Khung SPI tự nhập" cho 7 byte HEX tuỳ ý, để demo E1, E2, E5 và `cmd_err`.

| Baud | BAUD | | Baud | BAUD |
|---:|---|---|---:|---|
| 2400 | 0x128B | | 57600 | 0x201B |
| 4800 | 0x8145 | | 115200 | 0x900D |
| 9600 | 0xC0A2 | | 230400 | 0xD006 |
| 19200 | 0x6051 | | 460800 | 0x6003 |
| 38400 | 0xB028 | | 921600 | 0xB001 |

`CFG = (N − 5) | stop2 << 2 | parity_en << 3 | even << 4 | tx_dis << 5 | rx_dis << 6`

| Khung | N1 | E1 | O1 | N2 | E2 | O2 |
|---|---|---|---|---|---|---|
| 8 bit | 0x03 | 0x1B | 0x0B | 0x07 | 0x1F | 0x0F |
| 7 bit | 0x02 | 0x1A | 0x0A | 0x06 | 0x1E | 0x0E |

### 4.3. Trình tự "Áp dụng cho PC + IP"

1. Ngừng gửi ở cả hai phía. TX_FLUSH. Chờ `tx_done` = 1, tối đa 1 s. Quá hạn: báo "IP đang chờ CTS, kiểm tra SW0", cho chọn Soft reset.
2. Đọc STAT, yêu cầu `rx_busy` = 0. Ghi CFG, rồi BAUD, rồi IER = 0x04. MISO byte cuối phải bằng 0 ở cả ba.
3. Đọc lại CFG, BAUD, IER và so sánh.
4. Đổi cấu hình FT232RL, xóa bộ đệm hai chiều của cổng COM.
5. Gửi MODE với `pc_rts` đúng theo ô RTS/CTS. Badge chuyển thành "PC = IP".

Badge thành "PC ≠ IP" khi: soft reset, ghi CFG/BAUD riêng lẻ, hoặc giá trị đọc lại khác cấu hình PC. App đọc lại CFG và BAUD mỗi 2 s khi không đo, để phát hiện người dùng nhấn KEY0. Sau reset, IP ở **115200 5N1**, khung mà FT232RL không hỗ trợ.

**RTS/CTS:** app tự bật và không cho bắt đầu đo chiều A hay song công nếu RTS tắt mà thời gian một ký tự dưới 35 µs, tức 460800 và 921600. Có nút "Vẫn chạy" để cố ý demo overrun.

### 4.4. Cách đo

App tạo gói 64 ký tự: 4 ký tự đồng bộ, 4 ký tự số thứ tự, 56 ký tự giả ngẫu nhiên sinh từ số thứ tự. Bên nhận tự sinh lại nội dung đúng nên đếm được từng bit sai mà không cần bên gửi. Gói hợp lệ với mọi khung từ 5 đến 8 bit. Mã tham chiếu ở phụ lục.

**Phải tách lỗi bit khỏi mất byte.** Mất một byte làm mọi bit phía sau lệch. Nếu so từng vị trí, BER sẽ nhảy lên gần 50% dù đường truyền không sai bit nào.

| Thông số | Công thức |
|---|---|
| Throughput trung bình (byte/s) | (số byte nhận − 1) / (thời điểm byte cuối − byte đầu). Chiều A dùng thời gian của STM32, chiều B dùng thời gian PC |
| Throughput tức thời | Số byte nhận trong 1 s gần nhất, vẽ đồ thị |
| Trần lý thuyết | baud / (1 + N + parity + số stop) |
| Hiệu suất đường truyền | throughput / trần lý thuyết |
| BER | `bit_err / bits`. Khi `bit_err` = 0, hiện **"< 3/bits"** (tin cậy 95%), không hiện 0 |
| Tỷ lệ gói lỗi (PER) | (gói sai bit + gói mất) / gói đã gửi |
| Byte mất | byte gửi − byte nhận, chốt 500 ms sau khi ngừng gửi |
| Lỗi do IP báo | `parity_cnt`, `frame_cnt`, `overrun_cnt` |
| Trễ một byte | Gửi từng byte, đo min, trung bình, p95. Ghi rõ "gồm cả USB", vì USB chiếm phần lớn |
| Trễ phục vụ RX | `rx_lat_max_us`, là độ trễ của firmware, không gồm USB |

**Chỉ ra byte mất ở đâu (chiều A):**
- PC gửi − `rx_bytes` của STM32 = mất tại UART hoặc IP.
- `rx_bytes` − byte app nhận qua USB = mất trên USB. Phải bằng 0, nếu không thì phép đo không hợp lệ.

**Reset số đo** xóa bộ đếm ở app, gửi STATS_RESET, xóa bộ đệm cổng COM, tăng `run` để gói của lần đo cũ không lẫn vào lần mới. Kết quả lần cũ vẫn nằm trong bảng lịch sử.

### 4.5. Bổ sung đề xuất

| Chức năng | Vì sao đáng làm |
|---|---|
| **Quét tự động** (nên có) | Chạy danh sách baud × khung × chiều, mỗi cấu hình một thời gian đặt trước, ra một bảng và file CSV. Bấm tay 10 baud × 12 khung × 2 chiều thì không kịp demo |
| **Bảng lịch sử các lần đo** (nên có) | So sánh các cấu hình ngay trên màn hình |
| **Cố ý gây lỗi** (nên có) | Nút parity lệch, BREAK, HOLD RX không RTS. Chứng minh số 0 lỗi là đo thật, không phải app không biết đếm |
| **Chế độ giả lập `--sim`** (nên có) | Viết và kiểm app khi chưa có phần cứng; dự phòng khi board hỏng |

Chưa cần: ghi dạng sóng, điều khiển FPGA từ app, hỗ trợ RS232.

### 4.6. Cấu trúc

| File trong `demo/app/` | Trách nhiệm |
|---|---|
| `link.py` | Mục 2.1: `crc16`, `encode(typ, seq, payload) -> bytes`, `Decoder.feed(data) -> list[tuple[int, int, bytes]]` |
| `regs.py` | Dựng và diễn giải khung SPI, bảng baud và khung |
| `bert.py` | Tạo gói, đếm lỗi (phụ lục) |
| `ports.py` | Luồng đọc/ghi cho hai cổng, có bản giả lập |
| `runner.py` | Chạy phép đo, tính chỉ số, quét tự động, CSV |
| `ui.py`, `main.py` | Giao diện |
| `tests/` | pytest cho mọi file trừ `ui.py` |

Luồng giao diện không đọc/ghi cổng COM. Mỗi cổng có luồng riêng, đẩy dữ liệu qua `queue.Queue`; giao diện lấy ra 10 lần/giây.

### Task A1: `link.py` và `bert.py`

- [ ] Test `link.py`: CRC và 5 bản tin mẫu ở mục 2; nạp từng byte một vẫn giải mã đúng; bản tin hỏng không làm mất các bản tin sau.
- [ ] Chép `bert.py` từ phụ lục. Test với `run = 7`, nạp theo mẩu 37 byte, cuối cùng gọi `feed(b"", end=True)`:

| Dữ liệu | Kết quả |
|---|---|
| 200 gói sạch, N = 5, 6, 7, 8 | `ok = 200`, `bit_err = 0`, `bits = 200·64·N` |
| 100 gói, lật 1 bit ở gói 10 và 1 bit ở gói 20 | `ok = 98, bad = 2, bit_err = 2, lost = 0` |
| 100 gói, xóa 1 byte ở gói 10 | `ok = 99, lost = 1, bit_err = 0, slips = 1` |
| 1000 gói, xóa 50 byte ngẫu nhiên | `bit_err = 0`, `lost` = số gói bị đụng |
| Gói 65530 đến 65544 (đặt `next = 65530`) | `ok = 15, lost = 0` |
| 50 gói của `run = 6` | `ok = 0, bits = 0` |

- [ ] Chạy `pytest demo/app/tests -q`, đạt hết. Commit.

### Task A2: `regs.py`

**Cung cấp:** `write(idx: int, value: int) -> bytes`, `read(idx: int) -> bytes`, `cfg(data: int, parity: str, stop: int, tx_dis=False, rx_dis=False) -> int`, `describe(mosi: bytes, miso: bytes | None) -> str`, `BAUD: dict[int, int]`.

- [ ] Test: `write(5, 0xD006)` và `read(4)` đúng mục 2.3; `cfg(8, "E", 1) == 0x1B`; `cfg(7, "O", 2) == 0x0E`; `describe` cho STAT 0x83 phải có `tx_done`, `rx_done`, `overrun`; MISO cuối = 1 phải có `pslverr`.
- [ ] Viết, chạy test, commit.

### Task A3: `ports.py` và bản giả lập

**Cung cấp:** `UartPort` và `StmPort`, cùng có `open(...)`, `close()`, `send(data)`, `events: queue.Queue`. `UartPort.cts -> bool`. `SimUart`, `SimStm` có cùng giao diện, tham số `drop` và `flip` là xác suất mất byte và lật bit.

- [ ] Test giả lập: `drop = flip = 0` thì hai chiều không lỗi; `flip = 1e-3` thì `bit_err` của Checker bằng số bit đã lật; ghi CFG khi đang phát trả MISO cuối = 1.
- [ ] Test ngắt kết nối: cổng giả ném `SerialException` khi đọc thì `events` có sự kiện `disconnected`, luồng kết thúc trong 1 s, gọi `open` lại được.
- [ ] Đặt `write_timeout`. Khi bật RTS/CTS mà IP giữ `rts_n` = 1, lệnh ghi sẽ chờ; việc chờ này không được làm treo giao diện hay nút Dừng.
- [ ] Commit.

### Task A4: Giao diện và bốn màn hình

- [ ] Bố cục mục 4.1. Mỗi màn hình có ASCII/HEX, giờ, Xóa, Lưu log, và giữ tối đa 5000 dòng.
- [ ] Khi đang đo, màn hình chỉ hiện khoảng 10 dòng/giây kèm ghi chú "đang đo, hiển thị rút gọn". Bộ đo vẫn nhận đủ dữ liệu.
- [ ] Ô nhập HEX báo lỗi khi chuỗi sai. Khi khung 7 bit mà dữ liệu có byte > 0x7F: báo lỗi, không gửi. Hàm kiểm tra nằm ngoài `ui.py` và có test.
- [ ] **Đạt khi** chạy `python main.py --sim`: gửi "Hello" ở ① thấy ở ④, gửi ở ③ thấy ở ②.
- [ ] Commit.

### Task A5: Phím tắt và áp dụng cấu hình

- [ ] Đủ phím tắt ở mục 4.1, hiển thị theo mục 4.2.
- [ ] Trình tự mục 4.3 viết trong hàm riêng, có test bằng giả lập: thành công; `tx_done` kẹt 0 thì báo lỗi SW0 sau 1 s; sau soft reset badge là "PC ≠ IP".
- [ ] Mỗi phần tử đổi được khi bấm nút phải bị khóa trong lúc đo, trừ Dừng.
- [ ] Commit.

### Task A6: Đo hiệu năng

**Cung cấp:** `Runner.start(direction: str, seconds: float)`, `stop()`, `reset()`, `result() -> dict`; `sweep(configs) -> Iterator[dict]`. `direction` là `"A"`, `"B"` hoặc `"AB"`.

- [ ] Đủ chỉ số mục 4.4. Test bằng giả lập: mất 10 byte trên 100 000 thì `byte mất = 10` và BER không tăng; 0 lỗi thì chuỗi hiển thị bắt đầu bằng "<"; `reset()` đưa mọi số về 0.
- [ ] Chiều B giữ hàng đợi TX của STM32 trên 512 byte, theo `free` trong trả lời TX_DATA.
- [ ] Quét tự động, bảng lịch sử, CSV với các cột: thời gian, chiều, baud, khung, RTS, SCLK, thời lượng, byte gửi, byte nhận, throughput, hiệu suất, bits, bit_err, BER, gói mất, parity, frame, overrun, `rx_lat_max_us`.
- [ ] Ba nút cố ý gây lỗi ở mục 4.5.
- [ ] Đóng gói bằng PyInstaller và chạy thử trên máy sẽ dùng để demo. Commit.

---

# Phần 5. Nghiệm thu trên phần cứng

### 5.1. Làm đầu tiên: FT232RL có dừng kịp theo CTS không?

Đây là rủi ro lớn nhất. Khi `rts_n` lên 1, bên gửi phải dừng trước ký tự kế tiếp, tức khoảng 0,54 µs ở 921600. Datasheet FT232R không nói chip gửi thêm bao nhiêu ký tự, và có người dùng báo adapter FTDI gửi thêm một hoặc vài ký tự. Nếu đúng vậy, 460800 và 921600 sẽ mất byte ở chiều A dù firmware đúng.

- [ ] Ngay sau task S3, gửi 10 000 byte ở 921600 8N1, bật RTS/CTS.
- [ ] Không mất byte: dùng FT232RL cho cả dải.
- [ ] Có mất byte và `overrun_cnt` > 0: thử PC 8N2 trong khi IP vẫn 8N1, vì stop bit thứ hai cho thêm 1 bit để dừng. Vẫn mất thì thay FT232RL bằng một STM32F103 thứ hai làm cầu USB–UART, USART bật CTS phần cứng.

### 5.2. Số mong đợi

Mô phỏng RTL với SCLK 2,25 MHz, khung 8N1, PC gửi liên tục. Khoảng cho sẵn ứng với firmware nghỉ 3 µs đến 1 µs giữa hai khung SPI. Đây không phải số đo phần cứng.

| Baud | RTS/CTS | A: PC → STM32 (B/s) | B: STM32 → PC (B/s) | Song công A / B (B/s) |
|---:|---|---:|---:|---:|
| 115200 | Tắt | 11 520 | 7 310–7 420 | 11 520 / 6 770–6 920 |
| 230400 | Tắt | 23 040 | 10 690–10 920 | 23 020 / 8 910–9 450 |
| 460800 | **Bật** | 35 290–37 980 | 13 970–14 380 | 17 650–19 000 / 8 820–9 490 |
| 921600 | **Bật** | 35 290–37 980 | 16 460–17 020 | 17 650–18 990 / 8 820–9 490 |

Với baud ≤ 230400 nên để RTS/CTS tắt khi đo. Nếu bật, luật nhường của firmware làm chiều A song công ở 230400 còn khoảng 17 000 B/s, dù vẫn không mất byte.

Hai điều nên giải thích khi demo:
- 460800 và 921600 cho chiều A bằng nhau, vì SPI là điểm nghẽn.
- Chiều B luôn dưới trần lý thuyết, vì mỗi byte cần hai khung SPI và IP không có bộ đệm TX.

### 5.3. Danh sách đạt/không đạt

- [ ] Mọi baud từ 2400 đến 921600, 8N1, hai chiều: `bit_err` = 0, byte mất = 0 (RTS bật từ 460800).
- [ ] 12 khung 7 và 8 bit ở 115200, hai chiều: như trên.
- [ ] Throughput ở mọi baud trong bảng 5.2 đạt ít nhất 90% số thấp trong bảng.
- [ ] Một lần chạy dài ở 230400: 3·10⁷ bit không lỗi để ghi BER < 10⁻⁷. Chiều A cần khoảng 2,7 phút, chiều B khoảng 6 phút.
- [ ] Bảy phép thử trong task S4 đúng kết quả, xem được trên app.
- [ ] Đèn PC CTS đổi đúng theo phép thử HOLD RX. SW0 chặn và nhả được chiều B mà không mất byte.
- [ ] Rút rồi cắm lại từng USB: app không treo, kết nối lại được.

### 5.4. Thứ tự làm

S1 → S2 → S3 → **5.1** → S4 → S5. App A1 → A6 làm song song nhờ `--sim`, ghép với phần cứng sau S3 và A4. Nếu thiếu thời gian, bỏ quét tự động trước; không bỏ phần cố ý gây lỗi.

---

# Phụ lục: `bert.py`

Đã chạy qua các ca ở task A1 với Python 3.10.

```python
import random

PKT = 64                                        # symbol trong một gói
SYNC = bytes([0x15, 0x0A, 0x1F, 0x00])          # hợp lệ với cả khung 5 bit

def make_packet(seq: int, run: int, nbits: int) -> bytes:
    seq &= 0xFFFF
    head = SYNC + bytes(0x10 | (seq >> s) & 0xF for s in (12, 8, 4, 0))
    mask = (1 << nbits) - 1
    body = random.Random(run << 16 | seq).randbytes(PKT - 8)
    return head + bytes(b & mask for b in body)

def dist(a: bytes, b: bytes) -> int:
    return bin(int.from_bytes(a, "big") ^ int.from_bytes(b, "big")).count("1")

class Checker:
    def __init__(self, run: int, nbits: int):
        self.run, self.nbits = run, nbits
        self.buf, self.next, self.locked = bytearray(), 0, False
        self.rx_bytes = self.ok = self.bad = self.lost = self.slips = self.bits = self.bit_err = 0

    def feed(self, data: bytes, end: bool = False) -> None:      # end=True: hết luồng, xử lý nốt gói cuối
        self.rx_bytes += len(data)
        self.buf += data
        limit = PKT * self.nbits // 10          # sai quá 10% số bit: coi là lệch byte, không phải lỗi bit
        while len(self.buf) >= PKT:
            raw = bytes(self.buf[:PKT])
            if self.locked:
                full = self.next
            elif raw[:4] == SYNC and all(b & 0xF0 == 0x10 for b in raw[4:8]):
                seq = 0
                for b in raw[4:8]:
                    seq = seq << 4 | b & 0xF
                full = self.next + (seq - self.next) % 0x10000
            else:
                del self.buf[0]
                continue
            err = dist(raw, make_packet(full, self.run, self.nbits))
            after = self.buf[PKT:PKT + 4]
            if err and len(after) < 4 and not end:
                return                          # gói có lỗi: chờ đầu gói sau để biết lỗi bit hay mất byte
            if err > limit or (err and len(after) == 4 and dist(after, SYNC) > 4):
                self.slips += self.locked
                self.locked = False
                del self.buf[0]
                continue
            self.lost += full - self.next       # gồm cả gói bị hỏng do mất byte
            self.next, self.locked = full + 1, True
            self.bits += PKT * self.nbits
            self.bit_err += err
            self.ok += err == 0
            self.bad += err > 0
            del self.buf[:PKT]
```
