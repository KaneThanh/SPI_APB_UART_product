# Báo cáo layout v2.0 — Tối ưu PPA và xử lý vi phạm điện của SPI–APB–UART

**Kết quả cuối ngày 14/12/2026 · RTL v2.0 · Layout v2.3**

Cả hai top đạt `make signoff` ở 25 MHz và đã xuất GDS. Sau khi chia tải tại gốc cây clock và tăng khả năng lái của sáu cell, số vi phạm slew, fanout và điện dung đều về **0**. Setup và hold có slack dương trong cả chín tổ hợp PVT và RC.

Trên cùng tile Tiny Tapeout 1×1, wrapper cuối giảm **742,0 µm² diện tích standard cell (5,26%)** và **44,61 µW công suất ước tính (8,32%)** so với lượt chạy lại v1.0. Kích thước tile vẫn là 161,00 × 111,52 µm. Mức giảm diện tích cho biết phần tài nguyên được giải phóng bên trong tile.

| Chỉ tiêu sau route | Wrapper SPI | APB trực tiếp |
|---|---:|---:|
| Diện tích standard cell | 13 375,3 µm² | 10 940,5 µm² |
| Công suất ước tính tại TT/nom | 0,49132 mW | 0,32126 mW |
| Setup slack thấp nhất | +22,2115 ns | +16,5056 ns |
| Hold slack thấp nhất | +0,1095 ns | +0,1118 ns |
| Slew lớn nhất tại SS/max | 0,711224 ns | 0,653440 ns |
| Fanout lớn nhất tại SS/max | 10 | 10 |
| Kết quả Makefile | **PASS** | **PASS** |

## 1. Thiết kế, điều kiện đo và thay đổi RTL

Top `tt_um_hust_apb_uart` nhận lệnh SPI qua bridge `spi2apb` và là thiết kế trên tile Tiny Tapeout. Top `apb_uart` đưa giao diện APB trực tiếp ra ngoài và có floorplan riêng. Cả hai dùng chung `apb_uart_core`. Báo cáo dùng v2.0 cho phiên bản RTL và v2.0–v2.3 cho các lượt triển khai vật lý của cùng RTL.

Bản v2.0 áp dụng cả ba thay đổi trong [kế hoạch PPA 2](../../plans/optimization-plan-2.md) trên nền `v1.0` (`fc44791`). Các phép thử RTL và synthesis độc lập được thực hiện ngày 13/12/2026. Các lượt sửa layout kế tiếp dùng cùng mã RTL.

- [spi2apb](../../src/spi2apb.v) dùng chung 16 bit thấp và tách nửa cao của hai chiều. Bridge vẫn chuyển đủ 32 bit. Khi flatten wrapper, công cụ loại hai nửa cao vì UART đọc ra 0 và bỏ qua ghi ở các bit 31–16. Số flip-flop (FF) của wrapper giảm từ 181 xuống 165.
- [uart_regs](../../src/uart_regs.v) chọn cờ bằng 0 theo từng strobe cho hai phần nguyên của BAUD. E5 xét bit 11–0 sau khi ghép. Byte cao vẫn cập nhật cả phần lẻ.
- [baud_gen](../../src/baud_gen.v) chọn kết quả so sánh với `div_int` hoặc `div_int - 1` theo carry. Hai hướng giữ pha riêng, mỗi bit dài `16 × div_int + div_frac` chu kỳ. Phép so sánh bằng giữ hành vi cũ khi ghi BAUD lúc RX đang xác nhận start.

Môi trường `nix-shell ~/librelane/shell.nix` dùng LibreLane 3.0.14, Yosys 0.62 (`7326bb7`), OpenSTA 2.7.0, OpenROAD 2026-02-17, Sky130A `8afc8346a57fe1ab7934ba5a6056ea8b43078e71`, thư viện `sky130_fd_sc_hd`. Clock 25 MHz (40 ns), uncertainty 0,25 ns, input và output delay mỗi phía 8 ns. Giới hạn transition 0,75 ns, capacitance 0,2 pF, fanout 10. SS là 100 °C, 1,60 V. TT là 25 °C, 1,80 V. FF là −40 °C, 1,95 V.

## 2. Kiểm chứng RTL và tổng hợp

| Kiểm tra | Kết quả |
|---|---|
| Verilator `-Wall` và Yosys | Cả hai top đạt, 0 cảnh báo lint, 0 latch |
| Cocotb RTL, Icarus, seed 1 | APB 20/20 và SPI 1/1 |
| Mô phỏng RTL bổ sung | Loopback 8N1 với A5, 00, FF, 3C, hủy khung trước cạnh 48, lệnh lỗi, E1 và E5 đều đạt |
| Kiểm tra khoảng cách tick | Đạt với BAUD 0001, F001, 0FFF, FFFF, 900D, B001 (hex) |
| So sánh RTL APB với v1.0 | Yosys chứng minh 217/217 điểm tương đương |
| So sánh bridge SPI với v1.0 | SAT đạt trong 585 chu kỳ từ reset, một khung SCLK 2,5 MHz, MOSI và đáp ứng APB tùy ý, cho phép hủy sớm, `pready=1` |
| EQY sau tổng hợp | Wrapper đạt 70 partition, APB đạt 68 partition |

Diện tích cell theo `make synth` dùng thư viện TT. STA trước layout dùng clock lý tưởng và bỏ qua RC dây. Mỗi ô timing ghi setup / hold slack theo ns.

| Top | Cell | Số FF | Diện tích (µm²) | SS | TT | FF |
|---|---:|---:|---:|---:|---:|---:|
| Wrapper | 804 | 165 | 9 696,80 | 23,1299 / 0,4235 | 23,4313 / 0,0958 | 23,5396 / −0,0207 |
| APB | 717 | 126 | 8 421,83 | 18,7315 / 0,4235 | 21,3381 / 0,0958 | 22,2860 / −0,0207 |

Ở FF trước CTS, hold TNS của wrapper là −0,1528 ns và APB là −0,1053 ns. LibreLane tổng hợp lại bằng `AREA 0` trước khi đặt cell. Diện tích sau bước này là 10 085,92 µm² cho wrapper và 8 339,25 µm² cho APB.

## 3. Nguyên nhân và quá trình xử lý

### 3.1. Vì sao timing đạt nhưng G7 vẫn thất bại?

Ở lượt v2.0, đường dữ liệu vẫn đáp ứng thời điểm lấy mẫu của flip-flop. Tuy nhiên, STA sau route ghi nhận **135 chân vượt giới hạn slew trên wrapper và 61 chân trên APB**, cùng một lỗi fanout trên mỗi top. Setup và hold kiểm tra thời điểm dữ liệu đến. Slew kiểm tra thời gian chuyển mức tại từng chân. Fanout kiểm tra số tải mà một ngõ ra trực tiếp điều khiển. G7 yêu cầu đạt cả ba nhóm kiểm tra.

**Fanout tập trung tại gốc cây clock.** Hai chân `clkbuf_0_clk/X` và `clkbuf_0_pclk/X` đều điều khiển trực tiếp 16 buffer nhánh, vượt giới hạn 10. Tăng drive strength của buffer gốc vẫn để nguyên 16 kết nối. Phải thay đổi cách phân nhánh để giảm số tải trực tiếp.

**Slew phụ thuộc vào driver và tải sau route.** Ở SS 100 °C, 1,60 V, thời gian nạp và xả điện dung của dây và chân nhận tăng lên. Ví dụ, trong lượt v2.2, `fanout95/X` của APB lái 10 tải trên `net95`. OpenSTA ước tính khoảng 0,02 pF từ các chân và 0,03 pF từ dây. Dù số tải đạt giới hạn, slew lên tới 0,916 ns. Trên wrapper, `net15` chỉ có 7 tải nhưng slew vẫn đạt 0,814 ns. Các phép thử thay driver ở mục 3.4 xác nhận vai trò của khả năng lái trên các net này.

### 3.2. v2.1 — Bật sửa lỗi sau global routing

Ở v2.0, flow sửa thiết kế sau global placement, khi tải dây còn dựa trên vị trí cell. Lượt v2.1 bật `RUN_POST_GRT_DESIGN_REPAIR` và `RUN_POST_GRT_RESIZER_TIMING` để OpenROAD có thêm một lần sửa theo ước lượng dây sau global routing. Đồng thời, nhóm đặt `CTS_SINK_CLUSTERING_SIZE=8` và thử `CTS_BALANCE_LEVELS`.

Số chân vi phạm giảm xuống **105 và 50**, nhưng slew xấu nhất tăng lên **1,19 và 1,04 ns**. Nhóm tối đa 8 sink chỉ tác động đến phần dưới của cây clock. Gốc vẫn lái 16 nhánh ở cả hai top. OpenROAD báo `-balance_levels` đã lỗi thời nên lượt sau bỏ tùy chọn này.

### 3.3. v2.2 — Chia tải clock và tăng biên sửa slew

[Plugin LibreLane](../../flow_sta_layout/librelane_plugin_clock_root_split.py) gọi [split_clock_root.tcl](../../flow_sta_layout/split_clock_root.tcl) ngay sau CTS. Script đọc vị trí 16 buffer nhánh trong OpenDB, sắp xếp theo trục có độ phân tán lớn hơn, chia đôi và chèn hai `clkbuf_16`. Sau khi nối lại net, OpenROAD hợp thức hóa vị trí cell rồi tiếp tục sửa timing và routing.

```text
Trước    Root ────────────── 16 buffer nhánh

Sau      Root ─┬─ clkbuf_16 ─ 8 buffer nhánh
               └─ clkbuf_16 ─ 8 buffer nhánh
```

Netlist sau route xác nhận fanout gốc bằng 2 và mỗi nhánh mới bằng 8. Từ v2.2, cả hai top hết lỗi fanout. Fanout lớn nhất trên toàn thiết kế vẫn là 10 ở các net khác.

| Tham số OpenROAD qua LibreLane | v2.1 | Wrapper v2.2–v2.3 | APB v2.2–v2.3 |
|---|---:|---:|---:|
| `DESIGN_REPAIR_MAX_SLEW_PCT` sau placement | 20% | 30% | 45% |
| `GRT_DESIGN_REPAIR_MAX_SLEW_PCT` sau global routing | 10% | 40% | 40% |

Khi thử 45% ở wrapper, log `repair_design` dừng tại cùng một dòng hơn ba phút trong khi CPU vẫn bận. Nhóm dừng lượt đó và chạy lại thành công với 30%. APB hoàn tất với 45%. Các margin này thay đổi cách công cụ sửa thiết kế. Giới hạn signoff xuyên suốt là 0,75 ns.

Sau hai thay đổi, wrapper còn 29 chân và APB còn 22 chân vi phạm slew. Vì cùng lượt chạy thay đổi cả CTS lẫn margin, số liệu v2.2 phản ánh tác động tổng hợp.

### 3.4. v2.3 — Tăng khả năng lái tại sáu vị trí

Đối chiếu từng chân trong `drv.rpt` với netlist cho thấy **51 chân vi phạm chỉ thuộc 6 net**. Năm trong số 50 buffer `buf_1` của hai top liên quan đến lỗi. Hai chân còn lại trên wrapper thuộc một cổng logic phức hợp. Vì vậy, nhóm chọn tăng kích thước của sáu driver, tránh thay hàng loạt các buffer đã đạt yêu cầu.

| Top | Driver và net ở v2.2 | Chân vi phạm | Slew xấp xỉ (ns) | Cell cũ → mới |
|---|---|---:|---:|---|
| SPI | `fanout15/X` · `net15` | 8 | 0,81 | `buf_1` → `buf_2` |
| SPI | `fanout20/X` · `net20` | 8 | 0,80 | `buf_1` → `buf_2` |
| SPI | `fanout38/X` · `net38` | 11 | 0,78 | `buf_1` → `buf_2` |
| SPI | `_0977_/Y` · `_0437_` | 2 | 0,79 | `a2111oi_1` → `a2111oi_2` |
| APB | `fanout95/X` · `net95` | 11 | 0,92 | `buf_1` → `buf_2` |
| APB | `fanout118/X` · `net118` | 11 | 0,84 | `buf_1` → `buf_2` |

Thử trước trong OpenSTA với SPEF v2.2, việc tăng drive của năm buffer đưa số lỗi ở SS/max từ 29 xuống 2 trên wrapper và từ 22 xuống 0 trên APB. Thay thêm cổng `_0977_` xử lý hai chân còn lại. Phép thử này giữ nguyên RC cũ để đánh giá tác động của từng thay đổi.

Để xác nhận trên layout thực, [selective_upsizing.tcl](../../flow_sta_layout/selective_upsizing.tcl) chạy sau `OpenROAD.ResizerTimingPostGRT`. Script đối chiếu tên instance, loại cell và net đầu ra trước khi đổi master trong OpenDB. OpenROAD chạy lại detailed placement, global routing, detailed routing và trích xuất RC. Netlist cuối có đủ sáu cell mới. STA trên SPEF mới cho kết quả **0 vi phạm slew, fanout và điện dung**.

## 4. PPA qua từng lượt sau route

Diện tích lấy từ `design__instance__area__stdcell`, loại filler. Công suất là dòng Total trong `*-openroad-stapostpnr/nom_tt_025C_1v80/power.rpt`, với SPEF nominal và activity mặc định của OpenSTA. Đây là ước tính vectorless. Các tỷ lệ so sánh dùng cùng top và cùng điều kiện đo. Số liệu các lượt trước lấy từ báo cáo và log lịch sử. Một số layout cũ đã được dọn khỏi máy. Dấu gạch ngang biểu thị số liệu chưa ghi nhận.

| Top và lượt chạy | Cell (µm²) | Power TT (mW) | Setup (ns) | Hold (ns) | Chân vi phạm slew | Slew lớn nhất (ns) | Chân vi phạm fanout |
|---|---:|---:|---:|---:|---:|---:|---:|
| Wrapper v1.0 chạy lại | 14 117,3 | 0,53593 | 21,9981 | 0,1115 | 179 | — | 1 |
| Wrapper chỉ sửa SPI | 12 966,2 | 0,48772 | 22,1305 | 0,1109 | 104 | — | 1 |
| Wrapper v2.0 | 13 399,1 | 0,48555 | 22,0174 | 0,1128 | 135 | 1,07 | 1 |
| Wrapper v2.1 | 13 380,3 | 0,48069 | 22,0642 | 0,1127 | 105 | 1,19 | 1 |
| Wrapper v2.2 | 13 366,6 | 0,49148 | 22,2098 | 0,1085 | 29 | 0,81 | 0 |
| **Wrapper v2.3** | **13 375,3** | **0,49132** | **22,2115** | **0,1095** | **0** | 0,711 | **0** |
| APB v2.0 | 10 832,9 | 0,31112 | 15,8131 | 0,1137 | 61 | 0,88 | 1 |
| APB v2.1 | 10 821,6 | 0,31100 | 15,8315 | 0,1137 | 50 | 1,04 | 1 |
| APB v2.2 | 10 938,0 | 0,32120 | 16,5079 | 0,1116 | 22 | 0,92 | 0 |
| **APB v2.3** | **10 940,5** | **0,32126** | **16,5056** | **0,1118** | **0** | 0,653 | **0** |

So với v2.2, diện tích cell tăng 8,7 µm² ở wrapper và 2,5 µm² ở APB. Công suất TT ước tính thay đổi dưới 0,04% ở cả hai top.

Bản chỉ sửa SPI có diện tích thấp nhất trong các lượt wrapper, nhưng còn 104 chân vi phạm slew và một lỗi fanout. So với lần triển khai đầu tiên của RTL v2.0, wrapper cuối giảm 23,8 µm² và tăng khoảng 5,77 µW. APB tăng 107,6 µm² và khoảng 10,14 µW. Đây là chi phí tổng hợp của các lượt sửa vật lý để đạt yêu cầu điện.

| Thống kê vật lý v2.3 | Wrapper | APB |
|---|---:|---:|
| Diện tích core (µm²) | 16 493,3 | 20 756,2 |
| Tỷ lệ sử dụng core | 81,10% | 52,71% |
| Số standard cell | 1 348 | 1 268 |
| Tổng chiều dài dây (µm) | 30 827 | 22 513 |
| Số via | 8 452 | 6 584 |

## 5. Kiểm chứng layout cuối

### Timing với RC trích xuất

Mỗi ô timing ghi setup / hold slack theo ns từ LibreLane. Cột cuối ghi số chân vi phạm slew theo thứ tự wrapper / APB.

| Corner | Wrapper | APB | Vi phạm slew |
|---|---:|---:|---:|
| max_ss_100C_1v60 | 22,2115 / 0,8942 | 16,5056 / 0,8793 | 0 / 0 |
| nom_ss_100C_1v60 | 22,2323 / 0,8920 | 16,5662 / 0,8729 | 0 / 0 |
| min_ss_100C_1v60 | 22,2537 / 0,8863 | 16,6303 / 0,8665 | 0 / 0 |
| max_tt_025C_1v80 | 22,9644 / 0,3308 | 20,4030 / 0,3435 | 0 / 0 |
| nom_tt_025C_1v80 | 22,9745 / 0,3254 | 20,4351 / 0,3370 | 0 / 0 |
| min_tt_025C_1v80 | 22,9853 / 0,3203 | 20,4698 / 0,3302 | 0 / 0 |
| max_ff_n40C_1v95 | 23,2398 / 0,1151 | 21,7604 / 0,1146 | 0 / 0 |
| nom_ff_n40C_1v95 | 23,2472 / 0,1124 | 21,7825 / 0,1132 | 0 / 0 |
| min_ff_n40C_1v95 | 23,2549 / 0,1095 | 21,8055 / 0,1118 | 0 / 0 |

Đường setup xấu nhất ở SS/max đi từ CS `ui_in[2]` đến MISO `uo_out[2]` trên wrapper và từ `pstrb[0]` đến `pslverr` trên APB. Hold thấp nhất ở FF/min. Setup TNS và hold TNS đều bằng 0.

OpenSTA đọc lại netlist, SPEF max và SDC với clock propagated. Lệnh `report_check_types -max_slew -digits 6` cho thấy chân sát giới hạn nhất trên wrapper là `_1001_/A`, dư **38,776 ps**. Trên APB, chân `_0709_/A2` dư **96,560 ps**. Sáu file `drv.rpt` của hai top ở SS/max, TT/nom và FF/min đều rỗng.

| Kiểm tra v2.3 | Wrapper | APB |
|---|---|---|
| Lint và layout | Đạt, đã xuất GDS | Đạt, đã xuất GDS |
| Setup, hold và TNS | Slack dương ở 9 corner, TNS = 0 | Slack dương ở 9 corner, TNS = 0 |
| Clock skew tại SS/Max RC | 0,144 ns | 0,129 ns |
| EQY sau route | Đạt, 70 partition | Đạt, 52 partition |
| Routing DRC, Magic DRC, LVS, antenna | Đạt | Đạt |
| KLayout DRC | Tắt theo cấu hình Tiny Tapeout | 0 lỗi |
| Max fanout và max capacitance | 0 vi phạm | 0 vi phạm |
| `make signoff` | **PASS** | **PASS** |

GLS được bỏ qua theo phạm vi yêu cầu. Kết quả RTL và formal ở trên chưa xác nhận toàn bộ ca Priority 1, mục tiêu 0 lỗi SVA và coverage statement/branch ≥ 90%.

## 6. Tái lập và tra cứu

Dùng mã nguồn kèm báo cáo, [hướng dẫn môi trường](../../flow_sta_layout/README.md) và hai cấu hình đầu vào [wrapper](../../src/config.json), [APB](../../flow_sta_layout/librelane_apb_uart/config.json). Chạy từ thư mục gốc dự án.

```bash
nix-shell ~/librelane/shell.nix
export PDK_ROOT="$HOME/.ciel" JOBS=6

make -C flow_sta_layout all TOP=tt_um_hust_apb_uart
make -C flow_sta_layout all TOP=apb_uart

make -C flow_sta_layout harden
make -C flow_sta_layout harden_apb

make -C flow_sta_layout -k signoff TOP=tt_um_hust_apb_uart
make -C flow_sta_layout -k signoff TOP=apb_uart
```

`make all` tái lập kiểm tra trước layout. Các lượt v2.1 đến v2.3 chạy lại `harden` và `signoff`, với synthesis riêng bên trong LibreLane. `signoff` chạy OpenSTA trên netlist và SPEF ở SS/max, TT/nom và FF/min, chạy EQY rồi đọc metrics của chín corner từ LibreLane. `-k` giữ các kết quả chẩn đoán nếu một target thất bại. Ở v2.3, cả hai lệnh layout và hai lệnh signoff đều trả mã 0.

Đổi tùy chọn trong hai file cấu hình đầu vào. LibreLane tự sinh `resolved.json` theo từng run. Thêm `SELECTIVE_UPSIZING=0` vào `make harden` hoặc `make harden_apb` để tái lập v2.2. Đặt `CLOCK_ROOT_SPLIT=0` để tắt cả hai bước tùy chỉnh. GitHub Actions gọi action Tiny Tapeout trực tiếp. Plugin chia root hiện được nạp qua Makefile chạy cục bộ.

### File kết quả v2.3

| Nội dung | Wrapper | APB |
|---|---|---|
| GDS v2.3 | [tt_um_hust_apb_uart.gds](../../runs/wokwi_v2.3/final/gds/tt_um_hust_apb_uart.gds) | [apb_uart.gds](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-14_07-18-51/final/gds/apb_uart.gds) |
| LibreLane metrics | [metrics.json](../../runs/wokwi_v2.3/final/metrics.json) | [metrics.json](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-14_07-18-51/final/metrics.json) |
| Bảng signoff | [metrics.md](../../runs/v2.3-signoff/tt_um_hust_apb_uart/metrics.md) | [metrics.md](../../runs/v2.3-signoff/apb_uart/metrics.md) |
| Vi phạm SS/Max RC | [drv.rpt](../../runs/v2.3-signoff/tt_um_hust_apb_uart/sta/post_ss_max/drv.rpt) | [drv.rpt](../../runs/v2.3-signoff/apb_uart/sta/post_ss_max/drv.rpt) |
| Log v2.3 | [Layout](../../runs/v2.3-logs/tt_um_hust_apb_uart-layout.log) · [Signoff](../../runs/v2.3-logs/tt_um_hust_apb_uart-signoff.log) | [Layout](../../runs/v2.3-logs/apb_uart-layout.log) · [Signoff](../../runs/v2.3-logs/apb_uart-signoff.log) |

Các link kết quả trỏ tới file cục bộ do flow tạo và Git bỏ qua. `make harden` tái tạo `runs/wokwi`. `make harden_apb` tạo một run có timestamp và signoff mặc định chọn thư mục mới nhất. Có thể truyền `RUN=<thư mục run>` để kiểm tra một bản cụ thể. Số đo cũ được lưu trong báo cáo và log còn lại. Khi chạy layout v3.0, layout wrapper v2.3 được chuyển sang `runs/wokwi_v2.3` và kết quả signoff sang `runs/v2.3-signoff`. Các link ở trên đã trỏ tới hai thư mục này.

Tiny Tapeout ghi Git HEAD `fc44791` trong `final/commit_id.json` vì lượt v2.3 chạy trước khi các thay đổi v2 được commit. Hai SHA-256 sau nhận diện GDS của đúng lượt v2.3.

```text
3ee58f056ddce9ecaacf48dc4afe0a428f44d6988d62c6b8364cc3de310bde38  tt_um_hust_apb_uart.gds
d97f2c470076c4815d37a6464d468a3929876760ede1190242a4f94243b8ed92  apb_uart.gds
```

Khi thay RTL, synthesis có thể đổi tên instance hoặc ánh xạ lại cell. Nếu kiểm tra đối tượng trong script thất bại, chạy với `SELECTIVE_UPSIZING=0` để xác định lại các driver từ báo cáo STA của netlist mới. Xem thêm [tài liệu bàn giao](BAN_GIAO_PPA_LAYOUT.md) để tra cứu các bước vận hành và trạng thái nguồn.
