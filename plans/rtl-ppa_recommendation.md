# Kế hoạch tối ưu PPA và kiểm chứng APB-UART

**Ưu tiên triển khai phương án A** nếu cần giữ nguyên hành vi theo từng chu kỳ. Thử B trên một nhánh độc lập khi đã chốt thời điểm BAUD mới có hiệu lực. Các số dưới đây là mốc đối chứng cho lần chạy lại.

## Mốc đo sau route

Top `tt_um_hust_apb_uart`, tile 1×1, Sky130 HD, LibreLane 3.0.14, clock 40 ns. Layout gốc nằm ở `runs/wokwi`, commit `5c1eef3`. Mỗi dòng chỉ thay đổi một khối so với bản gốc.

| Phương án | Diện tích cell (µm²) | Power TT (mW) | Setup thấp nhất (ns) | Hold thấp nhất (ns) | Vi phạm slew / fanout |
|---|---:|---:|---:|---:|---:|
| Gốc | 14.117,3 | 0,4848 | +21,998 | +0,112 | 179 / 1 |
| A · Dùng lại bộ tăng counter | 13.845,8 | 0,4757 | +22,216 | +0,110 | 176 / 1 |
| B · Phát tick khi đạt hoặc vượt ngưỡng | 13.624,3 | 0,4734 | +22,249 | +0,109 | 167 / 1 |
| C · Enable ghi RX theo bit | 13.958,4 | — | +22,108 | +0,105 | 97 / 1 |

Slack là giá trị thấp nhất trong chín tổ hợp process/RC. Số vi phạm là giá trị lớn nhất tại một corner. Power dùng OpenSTA, SPEF nominal và VCD từ netlist chức năng với cùng bốn lượt TX/RX 8N1 qua wrapper SPI. Mô hình power này chưa tính glitch do trễ SDF. Cả ba biến thể đã qua 20/20 test APB ở seed 1 và LEC giữa RTL của từng biến thể với netlist sau route của chính nó.

## A. Tái sử dụng phép cộng trong `src/baud_gen.v`

Giữ nguyên ưu tiên `clr`, enable, accumulator và thời điểm phát tick. Thay phép tính `target = div_int + carry - 1` bằng đoạn sau, rồi dùng `next_cnt` cho nhánh tăng `cnt_q`.

```verilog
wire [11:0] next_cnt = cnt_q + 12'd1;
assign tick = en & (carry ? (cnt_q == div_int)
                          : ((next_cnt == div_int) && (div_int != 12'd0)));
```

Điều kiện khác 0 giữ nguyên kết quả của phép so sánh 13 bit cũ khi counter quay vòng. Ở lần thử, Yosys chứng minh tương đương 23/23 điểm của module. Khi làm lại, so RTL cũ và mới trên cùng đầu vào, kể cả lúc đổi divisor, dừng `en` và khi `clr` trùng tick. Giữ hai instance TX/RX vì mỗi hướng khởi động lại pha tại start bit riêng.

## B. Xử lý ghi BAUD trong lúc RX xác nhận start

Trong `S_START`, RX đã chạy counter nhưng `rx_busy = 0` cho đến mẫu thứ tám. Khi TX idle, E4 cho phép ghi BAUD ở cửa sổ này. Để tái hiện, bắt đầu nhận với BAUD mặc định, rồi ghi `0x0002` vào địa chỉ `0x14` với `pstrb = 0011` khi counter RX đang bằng 8. Kiểm tra `pslverr = 0`. RTL gốc bỏ lỡ target mới bằng 1 và trong ca đã đo phải chờ 4.088 chu kỳ mới thấy tick.

Nếu BAUD mới được áp dụng ngay, thử đổi riêng `== target` thành `>= target` trên bản gốc. Ca trên cho tick ngay sau giao dịch. Với divisor cố định từ `clr`, đã chứng minh bằng quy nạp rằng hai bản phát tick giống nhau cho mọi `div_int` từ 1 đến 4095 và mọi `div_frac`. Khi divisor đổi trong start bit, đối chiếu hành vi với quy ước đã chọn, kiểm cả khung đang xác nhận và khung kế tiếp. Giữ nguyên điều kiện E4 trên giao diện APB.

## C. Khoanh vùng X trước khi dùng enable ghi RX theo bit

Trong `src/uart_rx.v`, biến thể thử dùng tám enable riêng. Tại `sample && S_START`, mỗi bit về 0. Tại `sample && S_DATA`, chỉ bit khớp `bit_idx_q` nhận `rx_v`. Việc xóa đầu khung bảo đảm các bit cao của frame 5–7 bit bằng 0.

LEC và test RTL đều đạt, nhưng ở GLS bốn trạng thái, `bit_idx_q[0]` còn X tại mẫu start của khung đầu. X lan tới FSM, `rx_done` và `rts_n`. Tái hiện từ hard reset, so waveform với baseline từ mẫu start tới mẫu data đầu tiên và truy ngược chân D/enable của FF. Chỉ đánh giá power sau khi output wrapper khớp với RTL và đã giải thích được nguồn X.

## Kiểm chứng và quyết định tích hợp

1. Chạy từng biến thể từ cùng baseline. Dùng `(cd test/apb_uart && make RANDOM_SEED=1)` và `(cd test && make -B)` để kiểm cả APB lẫn wrapper. Giữ quy tắc TXDATA đã chốt: khi TX bận, chỉ ghi với `pstrb[0] = 1` mới gây E3. Với thay đổi baud, bổ sung ca biên divisor 1, 4095 và fraction 0, 15.
2. Chạy `make -C flow_sta_layout all` cho lint, synth, STA trước layout và LEC. Lưu baseline riêng trước khi harden từng bản. Chạy `make -C flow_sta_layout harden` rồi `make -C flow_sta_layout signoff`. Đọc cả summary chín corner của LibreLane và báo cáo STA sau route với SPEF.
3. So diện tích, power trên cùng stimulus, setup/hold, max slew, capacitance và fanout. Kiểm tra waveform đầu ra trước khi dùng VCD để so power. Ghi rõ commit, PDK, SDC, seed và corner. Giữ điều kiện đạt setup/hold ở mọi corner và báo riêng mọi vi phạm điện còn lại.
4. Trên baseline, buffer `fanout9` ở nhánh counter baud TX có slew 1,05 ns so với giới hạn 0,75 ns. Gốc CTS `clkbuf_0_clk/X` có fanout 16 so với giới hạn 10. Tên instance có thể đổi sau remap. Truy driver/load trong netlist mới, thử sửa tải hoặc kích thước buffer cho đường dữ liệu và phân nhánh CTS cho clock. Chạy lại hold ở FF/min sau từng thay đổi.

**Phạm vi `tx_done`.** Hai chuyển trạng thái `001 → 010` và `011 → 100` có thể tạo xung cao thoáng qua tại chân quan sát `uo_out[3]`. Spec hiện tại dùng chân này làm trạng thái. Giữ RTL và comment theo quyết định hiện tại. Nếu sau này cần bảo đảm chân sạch glitch cho bộ thu bất đồng bộ, đánh giá riêng phương án xuất trạng thái từ một FF và kiểm độ trễ báo hoàn tất tại stop bit cuối.
