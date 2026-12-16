# Kế hoạch tối ưu PPA cho SPI–APB–UART

**Ưu tiên thử hai phương án sau layout.** Nếu mục tiêu chính là giảm công suất, thử riêng thay đổi ở `spi2apb`. Nếu cần giảm diện tích cell để dành chỗ cho buffer và đi dây, thử kết hợp `spi2apb`, `uart_regs` và `baud_gen`. Cả hai phương án giữ chu kỳ 40 ns và kích thước tile Tiny Tapeout 1×1.

Các thay đổi nằm trong [bộ thử nghiệm PPA](../../flow_sta_layout/ppa/). Bản đối chứng là `v1.0` (`fc44791`). RTL trong `src/` tích hợp cả ba thay đổi. Xem [kết quả sau layout v2.0](../layout/BAO_CAO_LAYOUT_v2.0.md).

## 1. Cơ sở chọn phương án

Đối chứng là commit `30bc7f2`. Commit `4accd75` có cùng RTL, script tổng hợp và SDC. Dùng Yosys 0.62, OpenSTA 2.7.0 và Sky130 HD theo [cấu hình của dự án](../../flow_sta_layout/README.md). Bảng dưới đây là kết quả **trước layout** của `tt_um_hust_apb_uart`. Diện tích và công suất dùng TT 25 °C, 1,80 V. Setup dùng SS 100 °C, 1,60 V.

| Phương án | Diện tích cell (µm²) | Công suất ước tính (µW) | Số FF | Setup slack (ns) |
|---|---:|---:|---:|---:|
| Đối chứng | 10 687,75 | 191,21 | 181 | +23,1299 |
| Chỉ tách thanh ghi SPI | 10 054,64 | 174,74 | 165 | +23,1299 |
| Kết hợp cả ba thay đổi | 9 696,80 | 175,34 | 165 | +23,1299 |

Phương án kết hợp giảm **9,27% diện tích cell** và **8,30% công suất ước tính** so với đối chứng. So với phương án chỉ sửa SPI, bản kết hợp tiết kiệm thêm 357,84 µm² nhưng tiêu thụ thêm khoảng 0,60 µW. Chênh lệch công suất nhỏ này cần đo lại sau khi có cây clock và điện dung dây.

Đường setup chậm nhất của wrapper vẫn đi từ CS đến MISO. Với top `apb_uart`, bản kết hợp giảm diện tích từ 8 755,90 xuống 8 421,83 µm² và tăng setup slack từ +16,5485 lên +18,7315 ns. Không suy ra tần số tối đa từ các số liệu này.

## 2. Thay đổi RTL đề xuất

### 2.1. Tách nửa cao của thanh ghi dịch SPI

[Patch spi2apb](../../flow_sta_layout/ppa/spi2apb.patch) giữ một thanh ghi 16 bit dùng chung cho lệnh và nửa thấp của dữ liệu. Nửa cao dùng hai thanh ghi riêng cho chiều đọc và ghi. Khi đọc, MISO gửi nửa cao ở các cạnh xuống 16–31 rồi gửi nửa thấp ở các cạnh 32–47.

Bridge độc lập vẫn truyền đủ 32 bit. Trong wrapper, UART luôn trả 0 ở `prdata[31:16]` và bỏ qua `pwdata[31:16]`. Khi tổng hợp toàn bộ wrapper, Yosys loại được cả hai thanh ghi nửa cao. Do đó phần lưu dữ liệu SPI thực tế giảm từ 32 xuống 16 FF. Lợi ích này phụ thuộc vào bản đồ thanh ghi của UART.

Giữ nguyên khung 56 bit, hai tầng đồng bộ, thời điểm đọc sau cạnh lên thứ 8 và ghi sau cạnh lên thứ 48. Theo mục 13.3 của [đặc tả](../specs/APB_UART_Specification.md), hủy trước cạnh 48 phải chặn ghi. Nếu lệnh đọc RXDATA đã thực hiện, hủy khung vẫn phải giữ hiệu ứng xóa cờ.

### 2.2. Kiểm tra E5 theo từng byte của BAUD

[Patch uart_regs](../../flow_sta_layout/ppa/uart_regs.patch) kiểm tra riêng hai phần của `div_int`. Với mỗi phần, tính trước cờ bằng 0 cho dữ liệu cũ và dữ liệu mới rồi dùng strobe chọn cờ tương ứng.

| Strobe | Các bit kiểm tra E5 | Các bit cập nhật khi ghi hợp lệ |
|---|---|---|
| `pstrb[0]` | `[7:0]` | `[7:0]` |
| `pstrb[1]` | `[11:8]` | `[15:8]`, gồm cả phần lẻ |

E5 chỉ xảy ra khi ghi BAUD và cả hai phần nguyên sau khi ghép đều bằng 0. Ví dụ, với BAUD hiện tại là `0x900D`, ghi byte thấp bằng 0 phải báo E5 và giữ nguyên BAUD. Phần lẻ 9 không làm phép chia này hợp lệ. Giữ điều kiện E4 khi bận, hành vi khi strobe bằng 0 và thời điểm trả `pslverr` trong pha access.

### 2.3. So sánh song song trong bộ tạo tick

[Patch baud_gen](../../flow_sta_layout/ppa/baud_gen.patch) tính đồng thời hai kết quả so sánh rồi chọn theo bit nhớ của phép cộng phần lẻ.

| Điều kiện | Điều kiện phát tick khi `en = 1` |
|---|---|
| `carry = 0` | `div_int != 0` và `cnt_q == div_int - 1` |
| `carry = 1` | `cnt_q == div_int` |

Điều kiện khác 0 giữ hành vi của biểu thức 13 bit cũ khi trừ 1. Duy trì ưu tiên `clr`, hai bộ đếm độc lập cho TX và RX, 16 tick mỗi bit và thời lượng chính xác `16 × div_int + div_frac` chu kỳ.

Trong lúc RX xác nhận start bit, bộ đếm đã chạy nhưng `rx_busy` vẫn bằng 0. Khi TX rảnh, phần mềm có thể ghi BAUD nhỏ hơn giá trị đang đếm. Đổi phép so sánh sang `>=` có thể làm tick đến sớm hơn RTL gốc trong trường hợp này. Đề xuất giữ phép so sánh bằng. Khi thử riêng, patch này làm diện tích wrapper tăng lên 10 740,30 µm². Cần đánh giá từng tổ hợp sau tổng hợp thay vì cộng mức tiết kiệm của từng module.

## 3. Tái lập và kiểm chứng

Chạy từ thư mục gốc trong môi trường của flow với Icarus và GNU patch. Mỗi lệnh tạo hai bản sao tạm, in đường dẫn chứa log, netlist và VCD. Lệnh đầu thử riêng SPI, lệnh sau thử cả ba thay đổi.

```bash
bash flow_sta_layout/ppa/run.sh spi2apb
bash flow_sta_layout/ppa/run.sh
```

[Testbench đo công suất](../../flow_sta_layout/ppa/workload.sv) chạy SPI 2,5 MHz, kiểm tra hủy khung và các lỗi, sau đó nối TX về RX để truyền bốn byte 8N1 ở BAUD mặc định. OpenSTA đọc VCD dài 855,2 µs của từng netlist. Kết quả chưa tính cây clock, điện dung sau route hay glitch do trễ SDF.

| Kiểm tra đã chạy cho bản kết hợp | Kết quả |
|---|---|
| Verilator trên hai top | 0 cảnh báo |
| Tương đương RTL cũ và mới của APB | 217/217 điểm |
| So sánh hai bridge SPI với dữ liệu tùy ý và khả năng hủy sớm | Đạt trong 585 chu kỳ, một khung từ reset, `pready = 1` |
| Mô phỏng netlist với bốn byte loopback | Đạt |
| EQY giữa RTL và netlist tổng hợp, chạy riêng cho từng top | Cả hai đạt |
| Cocotb chạy riêng, seed 1 | APB 20/20, SPI 1/1 |

## 4. Điều kiện trước khi đưa vào RTL chính

1. **Bổ sung ca biên.** Chạy nhiều khung SPI liên tiếp, hủy trước và sau cạnh 48, đọc RXDATA rồi hủy khung. Kiểm tra mọi tổ hợp strobe của BAUD, `div_int` bằng 1 và 4095, `div_frac` bằng 0 và 15, ghi BAUD trong lúc xác nhận start và truyền nhận đồng thời. Kiểm tra giá trị X ở khung đầu sau hard reset.
2. **So sánh sau route.** Harden riêng bản đối chứng, bản chỉ sửa SPI và bản kết hợp với cùng PDK, SDC, cấu hình và kích thích. Đo diện tích cell, công suất TT với SPEF nominal và VCD riêng cho từng netlist. Kiểm tra setup, hold và các giới hạn điện ở cả chín tổ hợp PVT/RC.
3. **Đóng timing.** Trước layout, cả hai top vẫn có hold slack thấp nhất −0,0207 ns ở FF −40 °C, 1,95 V. Trên wrapper tại SS, số vi phạm slew/capacitance/fanout giảm từ 173/1/25 xuống 108/1/18. Kiểm tra lại sau CTS và route, giữ nguyên hai tầng đồng bộ và các ràng buộc gốc.
4. **Chốt phương án.** Yêu cầu setup và hold slack không âm, không còn vi phạm điện, LEC sau route và GLS có SDF đạt. Chạy toàn bộ Priority 1, yêu cầu 0 lỗi SVA và coverage statement lẫn branch từ 90% trở lên. Chọn bản kết hợp nếu vẫn tiết kiệm diện tích và đạt ngân sách công suất. Nếu ưu tiên công suất, chọn theo kết quả đo sau route.
