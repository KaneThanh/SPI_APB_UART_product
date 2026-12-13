# Các tối ưu PPA trong commit `2fb7215`

Commit `2fb7215` (2026-11-29, "fix RTL follow the hidden test v1 and optimizing design") gộp hai loại thay đổi: tối ưu diện tích RTL và sửa hành vi theo hidden test v1. Tài liệu này ghi lại phần tối ưu, số đo trước/sau, và các ràng buộc cần giữ khi sửa tiếp. Kế hoạch tối ưu tiếp theo nằm ở `plans/rtl-ppa.md`.

## 1. Kết quả đo

Tổng hợp Yosys bằng `flow_sta_layout/synth/synth.tcl`, top `tt_um_hust_apb_uart`, `sky130_fd_sc_hd__tt_025C_1v80.lib`, cùng `dont_use.txt` với LibreLane. "Trước" là `2fb7215^`, "sau" là `2fb7215`. Đây là số trước layout, chỉ để so tương đối.

| Hạng mục | Trước | Sau | Thay đổi |
|---|---:|---:|---:|
| Diện tích cell (µm²) | 11 204.5 | 10 687.8 | **−516.7 (−4.6 %)** |
| Diện tích flip-flop (µm²) | 4 860.9 | 4 270.4 | −590.5 (−12.1 %) |
| Diện tích logic tổ hợp (µm²) | 6 343.6 | 6 417.4 | +73.8 (+1.2 %) |
| Số flip-flop | 185 | 181 | −4 |
| FF có reset bất đồng bộ (`dfrtp_2` / `dfstp_2`) | 168 / 17 | 68 / 16 | −101 |
| FF không reset (`dfxtp_2`) | 0 | 97 | +97 |

- `dfxtp_2` có diện tích 21.27 µm², nhỏ hơn `dfrtp_2` và `dfstp_2` (26.28 µm²) khoảng 19 %. Phần lớn diện tích tiết kiệm được đến từ đây.
- Logic tổ hợp tăng nhẹ, vì có thêm phần giải mã trạng thái (`tx_done`, `rx_busy`) và tín hiệu tổ hợp (`rx_valid`, `rx_perr`, `rx_ferr`) thay cho FF.
- Sau layout (run `runs/wokwi`, commit `5c1eef3`, cùng RTL), diện tích flip-flop là 4 270.35 µm² với 181 FF, khớp với số tổng hợp ở trên. Số PPA đầy đủ sau route nằm ở `docs/layout/BAO_CAO_LAYOUT.md`.
- Không có layout của bản trước `2fb7215`, nên chưa so được timing và công suất sau route giữa hai bản.

## 2. Các kỹ thuật đã dùng

### 2.1 Bỏ reset ở thanh ghi dữ liệu và datapath

Nguyên tắc: chỉ reset các thanh ghi điều khiển (FSM, cờ, chân ra). Thanh ghi được nạp lại trước mỗi lần dùng thì không cần reset. Mỗi FF bỏ reset tiết kiệm khoảng 5 µm², và bỏ luôn cổng AND trên chân D nếu trước đó có reset đồng bộ `srst`.

| Module | Thanh ghi bỏ reset | Vì sao an toàn |
|---|---|---|
| `baud_gen.v` | `cnt_q[11:0]`, `acc_q[3:0]` (×2 instance) | Mọi nơi dùng đều phát `clr` trước `en`: TX tại start bit, RX tại cạnh start. `tick = 0` khi `en = 0`. Bỏ luôn cổng `presetn`. |
| `uart_tx.v` | `par_q`, `stop_idx_q`, `bit_idx_q`, `tick_cnt_q` | Được nạp ở `S_WAIT_CTS` trước mỗi khung. `tick` và `bit_end` bằng 0 ngoài START..STOP. |
| `uart_rx.v` | `tick_cnt_q`, `bit_idx_q`, `data_q`, `par_q`, `stop_idx_q`, `ferr_q` | Được nạp tại `start` hoặc mẫu `S_START`. `uart_regs` chỉ đọc dữ liệu khung khi có `rx_valid`. |
| `spi2apb.v` | `sr_q[31:0]`, `rw_q`, `cerr_q`, `addr_q` | Mỗi frame dịch lệnh vào trước `rd_go`/`wr_go`. `psel_q` (có reset) chặn mọi truy cập APB. `miso` chỉ dùng các thanh ghi này từ bit 16. |

Thanh ghi vẫn giữ reset: `state_q` của TX và RX, `tx_q` (đặt 1, đường idle), pipeline đồng bộ và vote ở RX, các thanh ghi cấu hình và cờ trong `uart_regs`, `psel_q`/`penable_q`/`miso_q`/`cnt_q`/`perr_q` ở `spi2apb`.

### 2.2 Bỏ thanh ghi trạng thái trùng lặp, giải mã thẳng từ FSM

| Thanh ghi bỏ đi | Thay bằng |
|---|---|
| `uart_tx.done_q` | `tx_done = (state_q == S_IDLE)` |
| `uart_rx.busy_q` | `rx_busy = state_q[2] \| state_q[1]` (DATA, PARITY, STOP; mã 5..7 không đạt tới) |
| `uart_rx.valid_q` | `rx_valid = sample & last_stop & ~rx_dis` |
| `uart_rx.perr_q` | `rx_perr = parity_en & (par_q ^ ~parity_type)`; `par_q` gộp luôn bit parity |

`ferr_q` vẫn giữ, nhưng `rx_ferr = ferr_q | ~rx_v` gộp thêm stop bit cuối, được lấy mẫu trong cùng chu kỳ. Nhờ vậy `rx_done` lên cùng cạnh với lúc `rx_busy` xuống, và STAT không có khoảng trống.

### 2.3 Bỏ đường `srst` thừa vào `baud_gen`

`clr` của TX và RX không còn OR với `srst`. Sau `srst` cả hai FSM về IDLE, nên `baud_en = 0` và `baud_gen` đứng yên tới lần `clr` kế tiếp.

### 2.4 Tách khối `always` theo loại reset

Mỗi module tách thanh ghi điều khiển (có reset) và datapath (không reset) thành hai khối `always`, để Yosys map đúng loại FF. Thanh ghi datapath được nạp ở trạng thái chuẩn bị (`S_WAIT_CTS`, `S_START`), không nạp ở nhánh reset.

### 2.5 Giữ FSM mã binary

`(* fsm_encoding = "none" *)` ở `state_q` của TX và RX:
- 3 FF thay vì 6 FF nếu Yosys đổi sang one-hot.
- eqy (LEC, gate G6) cần ghép tên thanh ghi giữa RTL và netlist. Đổi sang one-hot làm hỏng việc ghép tên này.
- `tx_done` và `rx_busy` giải mã trực tiếp từ các bit trạng thái.

## 3. Thay đổi đi kèm, không phải tối ưu PPA

Ba thay đổi sau sửa hành vi theo hidden test v1. Chúng làm logic thay đổi một chút, nhưng mục đích không phải là PPA:
- `uart_regs.v`: E3 khi ghi TXDATA chỉ xét `pstrb[0]` (spec 1.2, SI-04).
- `uart_regs.v`: `rts_n_q` đăng ký từ giá trị kế tiếp của `rx_dis` và `rx_done`, nên đổi cùng cạnh với STAT (spec 6.4, `ap_rts_eq`).
- `uart_rx.v`: `rx_valid` lấy thẳng từ mẫu stop bit cuối (mục 2.2).

## 4. Ràng buộc khi sửa tiếp

1. **X trong GLS:** FF không reset là X cho tới lần nạp đầu. RTL và LEC không phát hiện được nếu một thanh ghi bị dùng trước khi nạp. Mọi thay đổi ở khối không reset phải chạy GLS bốn trạng thái từ hard reset. Biến thể C trong `plans/rtl-ppa.md` đã gặp lỗi này: `bit_idx_q[0]` còn X ở khung đầu.
2. **Giữ thứ tự `clr` trước `en`** ở `baud_gen`. Đây là điều kiện để bỏ reset (comment ở đầu `src/baud_gen.v`).
3. **`tx_done` là tín hiệu giải mã tổ hợp:** các chuyển `001 → 010` và `011 → 100` có thể tạo xung `000` thoáng qua trên `uo_out[3]`. Comment "glitch-free" ở `src/uart_tx.v:33` mạnh hơn điều RTL bảo đảm. Trong chip, mọi chỗ dùng đều đồng bộ nên không ảnh hưởng. Chân ra chỉ đúng khi lấy mẫu đồng bộ theo `clk`. Nếu cần chân sạch glitch, phải thêm 1 FF (khoảng 21–26 µm²) rồi harden lại.
4. **Không đổi mã hoá FSM** khi chưa có cách giải quyết việc eqy ghép tên.

## 5. Cách tái lập số đo

```bash
S=/tmp/ppa; mkdir -p $S/before $S/after
git archive 2fb7215^ rtl | tar -x -C $S/before
git archive 2fb7215  rtl | tar -x -C $S/after
LIB=$PDK_ROOT/ciel/sky130/versions/8afc8346a57fe1ab7934ba5a6056ea8b43078e71/sky130A/libs.ref/sky130_fd_sc_hd/lib/sky130_fd_sc_hd__tt_025C_1v80.lib
cd flow_sta_layout/synth
for n in before after; do
  R=$S/$n/rtl
  TOP=tt_um_hust_apb_uart LIB=$LIB DONT_USE=../out/dont_use.txt OUT_V=$S/$n/net.v \
  SRCS="$R/sync_2ff.v $R/baud_gen.v $R/uart_tx.v $R/uart_rx.v $R/uart_regs.v $R/apb_uart_core.v $R/spi2apb.v $R/tt_um_hust_apb_uart.v" \
  yosys -q -c synth.tcl
  grep "Chip area" $S/$n/net.stat.txt
done
```
