# Testbench APB UART

Mỗi ID trong [TESTPLAN.md](../docs/Testplan/TESTPLAN.md) có một file `tb_<id>.sv` và một top mô phỏng tương ứng. Ví dụ, `T-2.10.3.2` dùng `tb_t_2_10_3_2.sv`. Với 26 dòng `covered by`, file của ca gọi trực tiếp kịch bản nguồn và báo kết quả dưới ID riêng.

## Cấu trúc thư mục

| Thư mục | Nội dung |
|---|---|
| `common/` | `apb_env.sv` (APB BFM, SVA, covergroup), `spi_env.sv` (SPI BFM mức chip), `uart_peer.svh`, `uart_coverage.svh` |
| `unit/` | Fixture mức unit: `baud_env.sv` (`baud_gen`), `regs_env.sv` (`uart_regs`), `spi_unit_env.sv` (`spi2apb`) |
| `cases/` | 89 file `tb_<id>.sv`, mỗi ID trong testplan một file |
| `reports/` | Số đo giới hạn lệch baud của C-16 |
| `run.py` | Runner QuestaSim |

`apb_env.sv` cung cấp APB BFM, kiểm handshake và so sánh readback. `spi_env.sv` cung cấp BFM SPI mode 0 cho mức chip. `uart_peer.svh` dựng khung kỳ vọng, phát kích thích RX và kiểm chuỗi TX theo chu kỳ 25 MHz. Các fixture `baud_env.sv`, `regs_env.sv` và `spi_unit_env.sv` kiểm riêng hành vi cần quan sát ở cổng unit.

## Chạy từ thư mục gốc của repo (`SPI_APB_UART_product/`)

```powershell
python -I -X utf8 tb/run.py --list
python -I -X utf8 tb/run.py --compile-only
$rtl = @(Get-ChildItem src -File -Filter '*.v' | ForEach-Object FullName)
python -I -X utf8 tb/run.py --rtl @rtl --case H-01 H-02 H-10
python -I -X utf8 tb/run.py --rtl @rtl
```

Truyền đúng các file RTL theo `TB_GUIDE.md`. Nếu thư mục chứa nhiều biến thể, truyền danh sách file cụ thể. Các top bắt buộc cho toàn bộ bộ ca là `apb_uart`, `apb_uart_core`, `tt_um_hust_apb_uart`, `baud_gen`, `uart_regs` và `spi2apb`, cùng các module phụ thuộc.

Trên máy hiện tại, dùng `--questa-bin C:/questasim64_10.7c/win64` để mô phỏng. Bản QuestaSim 2024.3 trong PATH đã biên dịch được nhưng báo lỗi license khi chạy `vsim`.

Runner tạo thư mục `run-*` chứa log và UCDB. Dùng `--out-dir` để chọn nơi lưu, `--questa-bin` nếu QuestaSim ngoài PATH, và `--seed` để lặp lại seed. Runner yêu cầu cả dòng PASS đúng ID lẫn UCDB của ca, rồi gộp các UCDB thành `regression.ucdb` và xuất `coverage.txt`. Lỗi compile, lỗi gắn DUT, timeout và lỗi checker đều cho mã thoát khác 0.

## Phạm vi đã xác minh

- `apb_sva.sv` chứa A-06…A-11, gắn bằng `bind` vào `uart_regs` và `apb_uart_core`, nên mọi ca có DUT RTL đều kiểm. `run.py` tự nạp top phụ `sva_bind` khi `--rtl` có `uart_regs.v`; với netlist thì bỏ qua.
- Có 89 file ca và 5 module fixture. Bước `--list` so ID file và liên kết `covered by` với testplan. Compile xác nhận mã SystemVerilog; bước gắn DUT và mô phỏng quyết định kết quả của ca.
- Các covergroup hiện có ghi nhận dạng khung, baud, APB, payload/parity, sai lệch tốc độ và lệnh SPI. Các bin và điểm đo Phần 5 còn thiếu được theo dõi trong [tiến độ triển khai](../docs/Testplan/FEATURE_testbenches.md).

## C-16: đo giới hạn lệch baud bộ thu

C-16 dò độ lệch baud lớn nhất mà bộ thu còn nhận đúng, cho 24 dạng khung ở 115200, 230400, 460800 và 921600. Riêng phần mô phỏng mất khoảng 70 giây (Questa 10.7c, máy hiện tại):

```powershell
python -I -X utf8 tb/run.py --questa-bin C:/questasim64_10.7c/win64 --rtl @rtl --case C-16 --seed 7
```

Cách đo: mỗi điểm δ reset DUT, bên phát gửi 5 byte (`0x00`, `0xFF`, `0x55`, `0x01` và một byte ngẫu nhiên theo seed) với độ dài bit `bit_DUT/(1 + δ)`, nghỉ ít nhất 2 bit sau mỗi khung. Điểm đạt khi cả 5 byte nhận đúng và không có cờ lỗi parity, frame, overrun. Ca thử 8 %, nếu sai thì chia đôi đến bước 0,05 %. Phép dò chạy hai lần: khung rời như trên (`lim±`), và 6 khung phát liền nhau với bên đọc chạy song song (`lien±`, khung thứ 6 mang byte đảo của byte ngẫu nhiên và không được kiểm). Ca chỉ FAIL khi ±2 % (REQ-RX-11) không đạt ở 115200; giới hạn đo được là số đo, không phải yêu cầu.

Kết quả nằm trong `tb_c_16.log` của thư mục `run-*`, mỗi dạng khung một dòng:

```text
INFO C16 baud=<tốc độ> fmt=<5N1…8E2> n=<số bit của khung> lim+=<%> lim-=<%> ly_thuyet=<%> pm3=<PASS|FAIL> lien+=<%> lien-=<%>
```

- `lim+`: giới hạn khi bên phát nhanh hơn; `lim-`: khi bên phát chậm hơn. `8.00` là trần của phép dò: ở 8 % vẫn đạt.
- `ly_thuyet`: `(0,5 − 1/16)/(n − 0,5)` (spec 9.2).
- `pm3`: kết quả ở ±3 % (REQ-RX-12), đo với khung rời.
- `lien+`, `lien-`: như `lim+`, `lim-` nhưng khung phát liền nhau.

Giới hạn nhỏ nhất của **khung rời** (`lim+ / lim−`, %) qua 5 seed (1, 7, 2026, 134636190, 639149430) và mọi dạng khung cùng `n`, RTL commit `af339b0`:

| n | Dạng khung | 115200 | 230400 | 460800 | 921600 | Lý thuyết |
|---|---|---|---|---|---|---|
| 7 | 5N1 | 8,00 / 7,72 | 8,00 / 7,72 | 8,00 / 7,91 | 8,00 / 7,91 | 6,73 |
| 8 | 5N2, 5O1, 5E1, 6N1 | 7,63 / 6,69 | 7,58 / 6,69 | 7,39 / 6,88 | 7,39 / 6,88 | 5,83 |
| 9 | 5O2, 5E2, 6N2, 6O1, 6E1, 7N1 | 6,59 / 5,89 | 6,59 / 5,89 | 6,41 / 6,08 | 6,41 / 6,03 | 5,15 |
| 10 | 6O2, 6E2, 7N2, 7O1, 7E1, 8N1 | 5,84 / 5,28 | 5,80 / 5,28 | 5,66 / 5,42 | 5,66 / 5,42 | 4,61 |
| 11 | 7O2, 7E2, 8N2, 8O1, 8E1 | 5,23 / 4,77 | 5,19 / 4,77 | 5,05 / 4,91 | 5,05 / 4,91 | 4,17 |
| 12 | 8O2, 8E2 | 5,23 / 4,77 | 5,19 / 4,77 | 5,05 / 4,91 | 5,05 / 4,91 | 3,80 |

Giới hạn nhỏ nhất khi **các khung phát liền nhau** (`lien+ / lien−`, %), cùng 5 seed:

| n | 115200 | 230400 | 460800 | 921600 | Lý thuyết |
|---|---|---|---|---|---|
| 7 | 7,63 / 7,63 | 7,58 / 7,67 | 7,34 / 7,81 | 7,34 / 7,58 | 6,73 |
| 8 | 6,59 / 6,59 | 6,59 / 6,64 | 6,36 / 6,64 | 6,41 / 6,55 | 5,83 |
| 9 | 5,84 / 5,84 | 5,80 / 5,80 | 5,61 / 5,89 | 5,61 / 5,70 | 5,15 |
| 10 | 5,23 / 5,23 | 5,19 / 5,19 | 5,05 / 5,28 | 5,05 / 5,05 | 4,61 |
| 11 | 4,72 / 4,72 | 4,67 / 4,77 | 4,58 / 4,81 | 4,58 / 4,81 | 4,17 |
| 12 | 4,30 / 4,72 | 4,30 / 4,72 | 4,16 / 4,77 | 4,16 / 4,72 | 3,80 |

Đây là giới hạn nên dùng khi nói về nhận chuỗi ký tự liên tục; thấp nhất **4,16 %** (khung 12 bit, 460800 và 921600). Giới hạn khung rời cao hơn vì khi bên phát nhanh, mẫu của stop bit cuối rơi vào mức nghỉ (`1`) nên không bao giờ báo lỗi, còn khi bên phát chậm, mẫu stop 2 đọc vào stop 1.

Cả 480 dòng đạt ±3 % (khung rời), mọi `lien±` đều trên 3 %, không giới hạn nào thấp hơn lý thuyết. Giữa 5 seed, `lim±` và `lien+` không đổi; `lien−` đổi ở 34/96 cặp (dạng khung, tốc độ), nhiều nhất 0,33 %, do byte ngẫu nhiên khác nhau, nên `lien−` trong bảng chưa chắc là trường hợp xấu nhất. Giới hạn chỉ đúng cho dữ liệu đã thử, trên tín hiệu mô phỏng không nhiễu, không jitter. Số đầy đủ: `tb/reports/2026-11-30_c16_limits.csv`.

CG-10 được C-16 lấy mẫu ở ±2 % và ±3 %; bin 0 % do ca khác lấy mẫu.

## C-17: UART qua SPI ở 115200–921600 baud

C-17 chạy ở mức chip (`tt_um_hust_apb_uart`), khung 8N1, `f_SCLK` 2,5 MHz. Ca kiểm phát, nhận khung rời (lệch 0, ±2 %), nhận 16 byte khi bên phát tuân theo `rts_n`, rồi đo số byte mất khi bên phát gửi 64 khung liền nhau và bỏ qua `rts_n`. Host đọc ngay khi chân `rx_done=1`, mỗi lệnh SPI dài 22,8 µs.

```powershell
python -I -X utf8 tb/run.py --questa-bin C:/questasim64_10.7c/win64 --rtl @rtl --case C-17
```

Log ghi theo từng baud: 6 trường hợp, mỗi trường hợp có đầu vào (`Vao`), đầu ra (`Ra`) và kết quả; cuối log có bảng tổng hợp có/không RTS và cách host đọc. Chuỗi in không dấu vì QuestaSim 10.7c ghi hỏng tiếng Việt UTF-8 vào log.

Số byte nhận được trên 64 byte khi bỏ qua `rts_n` (QuestaSim 10.7c, seed 1, ngày 2026-12-16):

| Baud | Một khung | Chỉ đọc RXDATA (22,8 µs/byte) | Đọc STAT rồi RXDATA (45,6 µs/byte) | Số lần STAT báo overrun |
|---|---|---|---|---|
| 115200 | 86,8 µs | 64 | 64 | 0 |
| 230400 | 43,6 µs | 64 | 59 | 0 |
| 460800 | 21,6 µs | 61 | 31 | 3 |
| 921600 | 10,8 µs | 31 | 16 | 15 |

Khi bên phát tuân theo `rts_n`, host nhận đủ 16/16 byte ở cả 4 tốc độ. Cột cuối nhỏ hơn số byte mất, vì overrun xảy ra giữa lệnh đọc `STAT` và lệnh đọc `RXDATA` bị chính lệnh đọc `RXDATA` xóa (REQ-RX-08). Vì vậy phần mềm không thể chỉ dựa vào `STAT` để phát hiện mất byte. Số byte mất là số đo theo cách đọc này, không phải yêu cầu của spec.

Cấy lỗi vào bản copy của `src/` (mỗi lỗi một lần), ca đều FAIL: ghi đè `RXDATA` khi overrun, không đặt cờ `overrun`, `rts_n` không theo `rx_done`, bỏ phần chia lẻ của `baud_gen`.

## C-18: phát UART từ dữ liệu ghi qua SPI ở 115200–921600 baud

C-18 chạy ở mức chip, khung 8N1, `f_SCLK` 2,5 MHz. Host ghi `TXDATA` rồi `CTRL=0x01` qua SPI cho mỗi byte; một bộ giải mã độc lập đọc khung trên `tx` và so với byte đã ghi. Có 4 trường hợp ở mỗi baud: host chờ chân `tx_done`, host đọc `STAT`, bên nhận bật/tắt `cts_n`, host không chờ `tx_done`.

```powershell
python -I -X utf8 tb/run.py --questa-bin C:/questasim64_10.7c/win64 --rtl @rtl --case C-18
```

Số đo (QuestaSim 10.7c, seed 1, ngày 2026-12-16):

| Baud | Chờ chân `tx_done` | Đọc `STAT` | Không chờ `tx_done`, 64 byte |
|---|---|---|---|
| 115200 | 7752 byte/s | 6266 byte/s | 63 byte không được phát, 95/128 lệnh bị từ chối |
| 230400 | 11655 byte/s | 8772 byte/s | 63 byte không được phát, 63/128 lệnh bị từ chối |
| 460800 | 15674 byte/s | 10965 byte/s | đủ 64 byte, 21930 byte/s |
| 921600 | 18868 byte/s | 10965 byte/s | đủ 64 byte, 21930 byte/s |

Khi host chờ `tx_done`, `tx` phát đủ và đúng thứ tự ở cả 4 tốc độ, kể cả khi `cts_n` bật/tắt. Khi host không chờ, lệnh ghi `TXDATA` tới giữa khung bị từ chối (E3, B6 = 0x01), còn `start_tx` tới sau khung vẫn được nhận nên `tx` phát lại byte cũ. Ở 460800 và 921600 khung ngắn hơn một lệnh SPI nên không xảy ra. Tốc độ là số đo theo cách host ghi, không phải yêu cầu của spec.

Cấy lỗi vào bản copy của `src/` (mỗi lỗi một lần), ca đều FAIL: bỏ E3 cho `TXDATA`, bỏ qua `cts_n`, bỏ phần chia lẻ của `baud_gen`, SPI không trả `pslverr`, `tx_done` lên sớm ở stop bit.

## Kết quả regression và lỗi RTL đã phát hiện

### Regression ngày 2026-12-14 (commit `c1b9976`, `src/` như commit `b9c2f01`)

- 87 ca (QuestaSim 10.7c, seed 1): **87/87 PASS**. Log: `tb/reports/2026-12-14_tb87_seed1_q107_run.log`.
- Bộ của thầy trong `pub_hid_tb/` (Questa FSE 25.1, `-nocvg`, seed 1): public **20/20**, hidden **108/108 PASS**.
- Độ phủ code gộp theo file (`vcover`, gồm cả testbench): 88,72 %; chưa tách riêng RTL.
- Chỉ mô phỏng RTL với một seed; không chạy GLS.

### Regression ngày 2026-12-13 (RTL như `af339b0`, `src/` không đổi)

- 87 ca (QuestaSim 10.7c, seed 1): **87/87 PASS**, 0 assertion fail.
- `baud_env.sv` đã bỏ cổng `presetn` mà `baud_gen` không còn; 6 ca FAIL của các lần chạy trước nay PASS.
- Cả A-01…A-15 đều được kích hoạt (cover `aNN_active`, số lần khác 0).
- Code coverage của `src/` (`vcover report -byfile`): statement và branch **100 %** ở mọi file có lệnh. Chưa đạt mục tiêu nhóm: expression của `spi2apb.v` 82,14 %, chuyển trạng thái FSM của `uart_rx.v`, `uart_tx.v` khoảng 79–81 %.
- Cấy lỗi vào bản copy của `src/` (mỗi lỗi một lần): A-06, A-07, A-08, A-09, A-11 tự báo fail. Với A-10, `check()` sẵn có trong H-16 báo trước; bỏ dòng đó ở bản copy thì A-10 báo fail.

### Regression ngày 2026-11-30 (RTL commit `af339b0`)

- 87 ca (QuestaSim 10.7c, seed 1): **81/87 PASS**. C-16 PASS. 6 ca FAIL là H-03, H-04, T-2.8.1.1, T-2.8.2.1, T-2.8.2.2, C-02, cùng lỗi fixture `baud_env.sv` như ngày 2026-11-29 (mục dưới).
- C-16 với seed 1, 7, 2026, 134636190, 639149430: 5/5 PASS.
- Bộ của thầy trong `pub_hid_tb/` (Questa FSE 25.1, `-nocvg`), cùng 5 seed: public 20/20, hidden 108/108 PASS ở mọi seed.
- Độ phủ code gộp theo file (`vcover`, gồm cả testbench): 88,93 %. Số này thiếu 6 ca trên và chưa tách riêng RTL nên không dùng để kết luận ngưỡng 90 %.

### Regression ngày 2026-11-29 (RTL commit `2fb7215`)

QuestaSim 10.7c, seed 1: **80/86 PASS**.

FAIL: H-03, H-04, T-2.8.1.1, T-2.8.2.1, T-2.8.2.2, C-02. Cả 6 ca dùng fixture `baud_env.sv` và dừng ở bước gắn DUT, chưa mô phỏng:

```text
(vopt-2912) Port 'presetn' not found in module 'baud_gen' (2nd connection).
```

RTL đã bỏ cổng `presetn` của `baud_gen` (`src/baud_gen.v`), còn `TB_GUIDE.md` và `baud_env.sv` vẫn khai báo cổng này. Chạy thử trên bản copy đã bỏ `.presetn(presetn)` trong `baud_env.sv`: 6/6 PASS. Fixture đã sửa ngày 2026-12-13 (xem trên).

### Regression trước đó (2026-11-17, 2026-11-21)

Regression ngày 2026-11-17 chạy 86 ca trên 9 file RTL trong `src/`, dùng QuestaSim 10.7c, seed 1. Kết quả: **85/86 PASS**. Ca FAIL duy nhất là **T-1.2.2**, do lỗi RTL. Testbench không sai và không cần sửa.

### T-1.2.2: `pslverr` không về 0 khi reset giữa pha access

**Yêu cầu.** REQ-IO-02 (Spec ID 1.2.2, 2.6.1): trong lúc `presetn = 0` và ngay sau reset, output phải là `tx = 1`, `rts_n = 1`, `irq = 0`, `pslverr = 0`, `pready = 1`. `presetn` là reset bất đồng bộ, nên output phải về giá trị reset ngay khi `presetn` xuống, không chờ sườn `pclk`.

**Kịch bản của ca** (`cases/tb_t_1_2_2.sv`):

| Bước | Kích thích | Kỳ vọng |
|---|---|---|
| 1 | Precondition: CFG = 0x1B, IER = 0x07, `rx_done = 1`, `irq = 1`, TX đang phát giữa khung | — |
| 2 | Ghi lỗi `W 020` (địa chỉ 0x020 ngoài bảng, lỗi E1), giữ `psel = penable = 1` ở pha access | `pslverr = 1` (đúng, dòng 19 của ca) |
| 3 | Vẫn giữ `psel = penable = 1`, hạ `presetn = 0`, chờ 2 ns | `{tx, rts_n, irq, pslverr, pready} = 5'b11001` (dòng 21 của ca) |
| 4 | Thả `psel/penable`, giữ reset 3 chu kỳ, nhả `presetn = 1` | `tx = 1` liên tục 2300 chu kỳ, khung TX cũ không phát tiếp |

**Kết quả đo.** Sau khi `presetn` xuống: `tx = 1`, `rts_n = 1`, `irq = 0`, `pready = 1` đều đúng. Riêng **`pslverr = 1`**, sai so với kỳ vọng 0.

**Nguyên nhân.** Trong `src/uart_regs.v`, `pslverr` là tổ hợp thuần của các tín hiệu APB đầu vào và không phụ thuộc `presetn`:

```verilog
// src/uart_regs.v
26:  wire       access     = psel & penable;
28:  wire       addr_ok    = (paddr[11:5] == 7'd0) & (paddr[1:0] == 2'd0) & (idx != 3'd7);
43:  wire e1 = ~addr_ok;
58:  assign pslverr     = access & (e1 | e2 | e3 | e4 | e5);
```

- `access` chỉ phụ thuộc `psel` và `penable`, là input do master lái. Master không bắt buộc phải thả `psel/penable` khi reset.
- `e1` chỉ phụ thuộc `paddr`. Địa chỉ 0x020 có `idx = 3'd0` nhưng `paddr[11:5] = 7'd1`, nên `addr_ok = 0` và `e1 = 1`.
- Các flip-flop trong khối về reset đúng. `pslverr` không qua flip-flop nào, nên `presetn = 0` không tác động lên nó. Kết quả: `pslverr = access & e1 = 1` trong suốt thời gian reset.
- `apb_uart.v` và `apb_uart_core.v` nối thẳng `pslverr` của `uart_regs` ra cổng top, không chặn thêm.

**Cách sửa** (trong thiết kế, dòng 58 của `src/uart_regs.v`). Thêm điều kiện `presetn` để `pslverr` bằng 0 khi reset:

```verilog
assign pslverr     = access & presetn & (e1 | e2 | e3 | e4 | e5);
```

- Chỉ đổi đúng dòng này. Logic `e1`–`e5` giữ nguyên.
- `wr = access & pwrite & ~pslverr` (dòng 49) không đổi hành vi. Trong reset, `pslverr = 0` làm `wr` có thể bằng 1, nhưng mọi thanh ghi đang bị reset bất đồng bộ nên lệnh ghi không có tác dụng. Khi `presetn = 1`, biểu thức mới bằng biểu thức cũ.
- Phần cứng chỉ thêm một cổng AND, đường `presetn` vốn đã có trong khối.

**Mức ảnh hưởng.** Assertion `ap_pslverr_zero_in_reset` (`!presetn |-> !pslverr`, không dùng `disable iff`) trong khung chấm của thầy (`public-tests/tb/checker.sv` trong gói `apb-uart-sinh-vien`, không nằm trong repo này) kiểm đúng điều này. Nếu một test ẩn H reset giữa pha access của lệnh lỗi, test đó FAIL với RTL hiện tại. Bộ 20 test P công khai không gặp lỗi này, vì cả 20 ca PASS với seed 1, 7 và 2026 ngày 2026-11-21.

**Kiểm lại sau khi sửa.** Chạy lại riêng ca này, rồi chạy cả 86 ca để chắc không hỏng ca khác:

```powershell
python -I -X utf8 tb/run.py --questa-bin C:/questasim64_10.7c/win64 --rtl @rtl --case T-1.2.2
python -I -X utf8 tb/run.py --questa-bin C:/questasim64_10.7c/win64 --rtl @rtl
```

Kỳ vọng: 86/86 PASS. Sau đó cập nhật kết quả vào `docs/Testplan/FEATURE_testbenches.md` và bản gốc trong workspace testplan.

Trạng thái ngày 2026-11-21: người phụ trách RTL đã sửa dòng 58 thành `assign pslverr = access & presetn & (e1 | e2 | e3 | e4 | e5);`. Chạy lại cùng ngày (QuestaSim 10.7c, seed 1): T-1.2.2 PASS, cả bộ **86/86 PASS**; 20 test P của thầy vẫn PASS với seed 1, 7, 2026.
