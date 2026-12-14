# Bàn giao tối ưu PPA và layout SPI–APB–UART

## Tóm tắt kết quả ngày 14/12/2026 — RTL v2.0, layout v2.3

**Cả hai top đã xuất GDS và đạt `make signoff` ở 25 MHz.** Setup và hold đạt ở cả 9 corner. Số vi phạm slew, fanout và điện dung đều bằng 0. GLS chưa chạy.

| Kết quả sau route | Wrapper SPI | APB trực tiếp |
|---|---:|---:|
| Chân vi phạm slew từ v2.2 đến v2.3 | 29 → 0 | 22 → 0 |
| Biên slew còn lại tại SS/Max RC | 38,8 ps | 96,6 ps |
| Setup / hold slack thấp nhất (ns) | +22,2115 / +0,1095 | +16,5056 / +0,1118 |
| Diện tích standard cell (µm²) | 13 375,3 | 10 940,5 |
| Công suất ước tính tại TT/nom (mW) | 0,49132 | 0,32126 |

Chia tải clock đưa fanout gốc từ 16 xuống 2. Tăng khả năng lái của 5 buffer và 1 cổng logic đã xử lý 51 chân vi phạm slew còn lại. So với lượt chạy lại v1.0 trên cùng tile, wrapper giảm **5,26% diện tích cell** và **8,32% công suất ước tính tại TT/nom**. [Báo cáo layout đầy đủ](BAO_CAO_LAYOUT_v2.0.md)

`tt_um_hust_apb_uart` là top đưa lên tile Tiny Tapeout 1×1 và nhận lệnh qua SPI. `apb_uart` là top APB trực tiếp với floorplan riêng. Cả hai dùng chung `apb_uart_core`. Baseline nằm trên nhánh `v1.0` tại commit `fc44791`. Lượt layout v2.3 dùng RTL và flow v2 từ cây làm việc tại thời điểm chạy.

## 1. Công việc đã thực hiện

### v2.0 — Tối ưu RTL theo kế hoạch PPA 2

| File | Thay đổi | Hành vi đã kiểm tra |
|---|---|---|
| [spi2apb.v](../../src/spi2apb.v) | Dùng chung 16 bit thấp của thanh ghi dịch. Tách 16 bit cao của chiều đọc và ghi để synthesis loại phần wrapper không dùng. | Bridge vẫn truyền đủ 32 bit. Số FF của wrapper giảm từ 181 xuống 165. Đã kiểm tra đọc, ghi, hủy khung và lệnh lỗi. |
| [uart_regs.v](../../src/uart_regs.v) | Chọn kết quả kiểm tra zero cho từng phần của `BAUD.DIV_INT` theo byte strobe. Mỗi byte có tín hiệu cho phép ghi riêng. | Lỗi E5 vẫn xét giá trị ghép sau khi áp dụng strobe. Byte cao cập nhật cả phần lẻ của BAUD. |
| [baud_gen.v](../../src/baud_gen.v) | So sánh bộ đếm song song với `div_int` và `div_int - 1`, sau đó chọn theo carry của bộ tích lũy phần lẻ. | TX và RX giữ pha riêng. Một bit vẫn dài `16 × div_int + div_frac` chu kỳ clock. |

Đã cập nhật [script so sánh PPA](../../flow_sta_layout/ppa/run.sh) để lấy baseline cố định từ `git archive fc44791` và dùng RTL hiện tại cho cả ba thay đổi hoặc một tập con. [Kế hoạch PPA 2](../../plans/optimization-plan-2.md) ghi giả thuyết và các phép thử trước layout.

Đã chạy `make all` cho cả hai top trong Nix, gồm lint, synthesis, STA trước layout và EQY sau synthesis. Verilator `-Wall` có 0 cảnh báo. Diện tích cell ở synthesis độc lập là **9 696,80 µm²** cho wrapper và **8 421,83 µm²** cho APB. Hold slack ở FF trước CTS là −0,0207 ns ở cả hai top. Sau route, CTS và timing repair đưa hold slack lên dương.

Kiểm chứng RTL v2.0 đạt 20/20 ca APB và 1/1 ca smoke SPI ở seed 1. Các phép thử bổ sung gồm loopback 8N1, sáu giá trị BAUD, hủy khung và lỗi APB. Yosys chứng minh 217/217 điểm tương đương cho APB. SAT của bridge SPI đạt trong cửa sổ 585 chu kỳ từ reset với `pready=1`, gồm khả năng hủy khung sớm. EQY sau synthesis đạt 70 partition cho wrapper và 68 cho APB.

### v2.1 — Thử các tùy chọn layout của LibreLane

- Bật `RUN_POST_GRT_DESIGN_REPAIR` và `RUN_POST_GRT_RESIZER_TIMING` ở cả hai top. OpenROAD sửa electrical rules và timing sau global routing, khi đã có ước lượng parasitic theo đường dây.
- Bật sink clustering, đặt tối đa 8 clock sink mỗi nhóm và thử `CTS_BALANCE_LEVELS`. OpenROAD báo tùy chọn `-balance_levels` đã lỗi thời. Clustering tác động đến nhóm sink ở tầng dưới. Fanout buffer gốc vẫn là 16.
- Sau route, số chân vi phạm slew giảm từ 135 xuống 105 ở wrapper và từ 61 xuống 50 ở APB. Slew lớn nhất tăng lần lượt từ 1,07 lên 1,19 ns và từ 0,88 lên 1,04 ns. Hai top vẫn còn lỗi G7.

### v2.2 — Sửa fanout ở gốc cây clock và tăng slew margin

- Thêm [split_clock_root.tcl](../../flow_sta_layout/split_clock_root.tcl) và [plugin LibreLane](../../flow_sta_layout/librelane_plugin_clock_root_split.py). [Makefile](../../flow_sta_layout/Makefile) nạp plugin cho `harden` và `harden_apb`. Bước `OpenROAD.SplitClockRoot` chạy ngay sau CTS, trước timing repair sau CTS và trước global routing.
- Script tìm buffer gốc trong OpenDB, sắp xếp các tải theo trục phân bố dài hơn và chia thành hai nhóm 8 tải. Script chèn hai clock buffer Sky130 cùng loại với root, giữ quy tắc routing của net gốc cho net nhánh, nối nguồn và chạy detailed placement để hợp thức hóa vị trí. Netlist cuối của cả hai top xác nhận fanout **2 ở root, 8 ở mỗi nhánh**.
- Giữ hai bước repair sau global routing và clustering 8. Gỡ `CTS_BALANCE_LEVELS` khỏi hai cấu hình. Cấu hình cuối dùng margin **30% / 40%** ở [wrapper](../../src/config.json) và **45% / 40%** ở [APB](../../flow_sta_layout/librelane_apb_uart/config.json), theo thứ tự sau placement / sau global routing.
- Đã thử 45% sau placement cho wrapper. Log của `repair_design` dừng ở cùng một dòng hơn ba phút trong khi tiến trình vẫn dùng gần 100% một lõi CPU. Đã dừng tiến trình đó và chạy lại wrapper thành công với 30%. APB hoàn tất với 45%.

### v2.3 — Tăng khả năng lái trên sáu net

Thử nghiệm OpenSTA với SPEF v2.2 cho thấy có thể xử lý 29 chân vi phạm của wrapper và 22 chân của APB bằng cách tăng drive strength ở sáu driver. Sau đó đã tích hợp [selective_upsizing.tcl](../../flow_sta_layout/selective_upsizing.tcl) vào plugin LibreLane ngay sau bước sửa timing post-GRT.

| Top | Instance | Thay đổi |
|---|---|---|
| Wrapper | `fanout15`, `fanout20`, `fanout38` | `buf_1` → `buf_2` |
| Wrapper | `_0977_` | `a2111oi_1` → `a2111oi_2` |
| APB | `fanout95`, `fanout118` | `buf_1` → `buf_2` |

Script đối chiếu instance, loại cell và net đầu ra trước khi đổi master trong OpenDB. Sau đó OpenROAD chạy lại detailed placement và global routing, rồi tiếp tục detailed routing. Signoff dùng SPEF trích xuất mới. Netlist cuối xác nhận cả sáu cell đã được thay. Các tên này phụ thuộc vào netlist. Nếu bước này báo sai đối tượng, cần kiểm tra STA của bản mới trước khi cập nhật danh sách.

## 2. Kết quả sau route và trạng thái signoff

Môi trường đo dùng `nix-shell ~/librelane/shell.nix`, LibreLane 3.0.14, OpenROAD 2026-02-17, Yosys 0.62, OpenSTA 2.7.0 và Sky130A ở bản `8afc8346a57fe1ab7934ba5a6056ea8b43078e71`. SDC dùng chu kỳ **40 ns (25 MHz)**, max transition **0,75 ns**, max fanout **10** và max capacitance **0,2 pF**.

Diện tích là tổng diện tích standard cell không gồm filler. Công suất ước lượng vectorless lấy từ SPEF nominal và `power.rpt` tại TT, 25 °C, 1,80 V. Setup và hold là slack thấp nhất trong chín tổ hợp PVT và RC. Slew lớn nhất trong bảng đọc ở SS, 100 °C, 1,60 V, Max RC. Số vi phạm slew đếm theo chân nên một net có thể tạo nhiều dòng.

| Top và lượt chạy | Cell (µm²) | Power TT (mW) | Setup (ns) | Hold (ns) | Chân vi phạm slew | Slew lớn nhất (ns) | Chân vi phạm fanout |
|---|---:|---:|---:|---:|---:|---:|---:|
| Wrapper v1.0 chạy lại | 14 117,3 | 0,53593 | 21,9981 | 0,1115 | 179 | — | 1 |
| Wrapper v2.0 | 13 399,1 | 0,48555 | 22,0174 | 0,1128 | 135 | 1,07 | 1 |
| Wrapper v2.1 | 13 380,3 | 0,48069 | 22,0642 | 0,1127 | 105 | 1,19 | 1 |
| **Wrapper v2.2** | **13 366,6** | **0,49148** | **22,2098** | **0,1085** | **29** | **0,81** | **0** |
| **Wrapper v2.3** | **13 375,3** | **0,49132** | **22,2115** | **0,1095** | **0** | 0,711224 | **0** |
| APB v2.0 | 10 832,9 | 0,31112 | 15,8131 | 0,1137 | 61 | 0,88 | 1 |
| APB v2.1 | 10 821,6 | 0,31100 | 15,8315 | 0,1137 | 50 | 1,04 | 1 |
| **APB v2.2** | **10 938,0** | **0,32120** | **16,5079** | **0,1116** | **22** | **0,92** | **0** |
| **APB v2.3** | **10 940,5** | **0,32126** | **16,5056** | **0,1118** | **0** | 0,653440 | **0** |

So với v2.2, diện tích cell tăng 8,7 µm² ở wrapper và 2,5 µm² ở APB. Công suất TT ước tính thay đổi dưới 0,04% ở cả hai top.

Wrapper v2.2 giảm **5,32% diện tích cell** và **8,29% công suất ước lượng** so với wrapper v1.0 chạy lại. So với v2.1, wrapper v2.2 giảm 0,10% diện tích và tăng 2,24% công suất. APB tăng 1,08% diện tích và 3,28% công suất. Phép so sánh v2.1–v2.2 đo tác động tổng hợp của clock repair và slew margin.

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

GLS được bỏ qua theo phạm vi yêu cầu. Kết quả RTL và formal ở trên chưa xác nhận toàn bộ ca Priority 1, zero SVA failure và coverage statement/branch ≥ 90%.

## 3. Cách tái lập v2.3

Từ thư mục gốc của dự án, chuẩn bị `tt/`, `.venv-tt` và PDK như trong [hướng dẫn flow](../../flow_sta_layout/README.md). Sau khi đổi tên thư mục dự án, đã sửa đường dẫn cũ trong `.venv-tt/bin/activate` và shebang của `yowasp-yosys` ở môi trường cục bộ. Nix shell cung cấp toolchain để chạy các lệnh sau.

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

## 4. File bàn giao

| Nội dung | Wrapper | APB |
|---|---|---|
| GDS v2.3 | [tt_um_hust_apb_uart.gds](../../runs/wokwi_v2.3/final/gds/tt_um_hust_apb_uart.gds) | [apb_uart.gds](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-14_07-18-51/final/gds/apb_uart.gds) |
| LibreLane metrics | [metrics.json](../../runs/wokwi_v2.3/final/metrics.json) | [metrics.json](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-14_07-18-51/final/metrics.json) |
| Bảng signoff | [metrics.md](../../runs/v2.3-signoff/tt_um_hust_apb_uart/metrics.md) | [metrics.md](../../runs/v2.3-signoff/apb_uart/metrics.md) |
| Vi phạm SS/Max RC | [drv.rpt](../../runs/v2.3-signoff/tt_um_hust_apb_uart/sta/post_ss_max/drv.rpt) | [drv.rpt](../../runs/v2.3-signoff/apb_uart/sta/post_ss_max/drv.rpt) |
| Log v2.3 | [Layout](../../runs/v2.3-logs/tt_um_hust_apb_uart-layout.log) · [Signoff](../../runs/v2.3-logs/tt_um_hust_apb_uart-signoff.log) | [Layout](../../runs/v2.3-logs/apb_uart-layout.log) · [Signoff](../../runs/v2.3-logs/apb_uart-signoff.log) |

Các link kết quả trỏ tới file cục bộ do flow tạo và Git bỏ qua. `make harden` tái tạo `runs/wokwi`. `make harden_apb` tạo một run có timestamp và signoff mặc định chọn thư mục mới nhất. Có thể truyền `RUN=<thư mục run>` để kiểm tra một bản cụ thể. Bản sao layout v2.0 dùng để đối chiếu đã được xóa theo yêu cầu. Số đo cũ được lưu trong báo cáo và log còn lại.

Tiny Tapeout ghi Git HEAD `fc44791` trong `final/commit_id.json` vì lượt v2.3 chạy trước khi các thay đổi v2 được commit. Hai SHA-256 sau nhận diện GDS của đúng lượt v2.3.

```text
3ee58f056ddce9ecaacf48dc4afe0a428f44d6988d62c6b8364cc3de310bde38  tt_um_hust_apb_uart.gds
d97f2c470076c4815d37a6464d468a3929876760ede1190242a4f94243b8ed92  apb_uart.gds
```
