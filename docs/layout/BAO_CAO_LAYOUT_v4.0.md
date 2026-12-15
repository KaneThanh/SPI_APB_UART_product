# Báo cáo layout v4.0 — Cây clock nhỏ hơn và tổng hợp `AREA 2`

**Kết quả ngày 16/12/2026 · RTL v2.0 (không đổi) · Layout v4.0**

Cả hai top đạt `make signoff` ở 25 MHz và đã xuất GDS. Layout v4.0 chỉ đổi hai khóa cấu hình LibreLane so với v3.0. LEC sau route chứng minh netlist tương đương RTL ở cả hai top. Wrapper đạt 19/19 mục precheck của Tiny Tapeout khi chạy cục bộ.

| Chỉ tiêu sau route | Wrapper v3.0 | **Wrapper v4.0** | APB v3.0 | **APB v4.0** |
|---|---:|---:|---:|---:|
| Fmax, SS/Max RC (MHz) | 69,8 | **81,7** (+17%) | 67,5 | **81,4** (+21%) |
| Công suất vectorless TT/nom (µW) | 338,04 | **317,41** (−6,1%) | 305,79 | **288,77** (−5,6%) |
| Trong đó: clock (µW) | 138,67 | **118,61** (−14,5%) | 98,40 | **81,15** (−17,5%) |
| Diện tích standard cell (µm²) | 11 561,1 | **10 950,5** (−5,3%) | 10 221,1 | **9 788,1** (−4,2%) |
| Setup slack thấp nhất (ns) | +21,9636 | +21,9450 | +15,2438 | +16,6277 |
| Setup slack reg→reg (ns) | +25,6849 | +27,7643 | +26,3925 | +28,1512 |
| Hold slack thấp nhất (ns) | +0,0300 | +0,0380 | +0,0374 | +0,0389 |
| Biên slew tại SS/Max RC (ps) | 101,1 | **14,2** | 148,5 | 115,7 |
| Vi phạm slew / fanout / cap | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 |
| `make signoff` | PASS | **PASS** | PASS | **PASS** |

**Hai điểm cần biết khi dùng kết quả này**

1. Biên slew của wrapper mỏng hơn v3.0 (mục 5.1).
2. GDS do GitHub Actions tạo không giống GDS cục bộ, vì workflow không nạp plugin chia gốc clock (mục 5.2).

## 1. Thay đổi

Áp dụng cho [src/config.json](../../src/config.json) và [librelane_apb_uart/config.json](../../flow_sta_layout/librelane_apb_uart/config.json):

| Khóa | v3.0 | v4.0 |
|---|---|---|
| `SYNTH_STRATEGY` | `AREA 0` | `AREA 2` |
| `CTS_CLK_BUFFERS` | Mặc định: `clkbuf_8`, `clkbuf_4`, `clkbuf_2` | `clkbuf_4`, `clkbuf_2` |

Giữ nguyên: RTL, SDC, plugin chia gốc clock, `CTS_ROOT_BUFFER = clkbuf_2`, biên hold 0,03/0,02 ns, danh sách cell loại trừ và các khóa cố định của Tiny Tapeout.

## 2. Vì sao chọn cấu hình này

### 2.1. Công suất nằm ở clock, không nằm ở logic

Công suất wrapper v3.0 được đo lại bằng VCD từ mô phỏng netlist sau route, SPEF nominal, TT:

| Trạng thái | Công suất (µW) |
|---|---:|
| Hoạt động: SPI 2,5 MHz và loopback 4 byte | 317,8 |
| Nhàn rỗi, chỉ có clock chạy | 304,0 |

Khoảng 96% công suất vẫn tiêu thụ khi chip không làm gì. Vì vậy muốn giảm công suất phải nhắm vào cây clock và FF. REQ-RTL-01 cấm clock gating, nên cây clock là phần còn chỉnh được mà không đụng RTL.

### 2.2. v3.0 còn sót 16 buffer lớn

v3.0 đã thu nhỏ root và lá của cây clock xuống `clkbuf_2`. Mười sáu buffer tầng giữa vẫn là `clkbuf_8`, vì danh sách mặc định của `CTS_CLK_BUFFERS` còn cell này.

### 2.3. Setup slack còn rất dư

Setup slack thấp nhất của v3.0 là 15–22 ns trong chu kỳ 40 ns. Có thể dùng cell nhỏ hơn mà không ảnh hưởng tốc độ 25 MHz.

## 3. Vì sao kết quả tốt hơn

### 3.1. `CTS_CLK_BUFFERS`: giảm công suất

Bỏ `clkbuf_8` khỏi danh sách khiến CTS dùng `clkbuf_4` cho tầng giữa. Cell nhỏ hơn có công suất nội thấp hơn và chiếm ít diện tích hơn.

| Cây clock | Wrapper v3.0 | Wrapper v4.0 | APB v3.0 | APB v4.0 |
|---|---:|---:|---:|---:|
| 16 buffer tầng giữa | `clkbuf_8` | `clkbuf_4` | `clkbuf_8` | `clkbuf_4` |
| Công suất internal (µW) | 73,07 | 54,01 | 51,62 | 36,17 |
| Công suất switching (µW) | 65,60 | 64,59 | 46,78 | 44,97 |
| Diện tích clock buffer (µm²) | 498,0 | 375,4 | 330,3 | 237,7 |
| Skew setup xấu nhất (ns) | 0,308 | 0,318 | 0,299 | 0,295 |

Phần giảm đến gần như hoàn toàn từ công suất internal của buffer. Skew hầu như không đổi.

### 3.2. `AREA 2`: giảm diện tích

`AREA 2` khác `AREA 0` ở kịch bản ABC:

- Lưu nhiều cấu trúc logic tương đương (`fraig_store`, `fraig_restore`) để bước ánh xạ chọn cấu trúc tốt hơn.
- Tối ưu lại và ánh xạ sang cell (`amap`) thêm một lượt để thu hồi diện tích.

| Nhóm cell | Wrapper v3.0 | Wrapper v4.0 | APB v3.0 | APB v4.0 |
|---|---:|---:|---:|---:|
| Tổ hợp nhiều đầu vào: số cell | 643 | 603 | 563 | 560 |
| Tổ hợp nhiều đầu vào: µm² | 6 018,3 | 5 571,6 | 5 272,6 | 5 154,9 |
| Buffer sửa timing và slew: µm² | 673,1 | 643,1 | 1 126,1 | 883,3 |
| Flip-flop: µm² | 3 930,0 | 3 930,0 | 3 015,4 | 3 015,4 |

Wrapper lợi chủ yếu ở logic. APB lợi chủ yếu ở buffer sửa timing và slew. Số FF không đổi: 165 và 126.

### 3.3. Fmax tăng

Fmax là `1 / T_min`, với T_min là chu kỳ nhỏ nhất còn setup slack ≥ 0 tại SS/Max RC khi I/O delay giữ ở 20% chu kỳ. T_min giảm từ 14,32 xuống 12,24 ns ở wrapper, và từ 14,81 xuống 12,29 ns ở APB.

Đây là lợi ích phụ của cấu trúc logic mới. `AREA 2` không nhắm tới tốc độ, nên phải đo lại nếu RTL thay đổi. `pclk` theo đặc tả vẫn là 25 MHz, vì vậy throughput UART không đổi. Fmax này chỉ xét setup; hold của layout chỉ được kiểm ở 40 ns.

Setup slack thấp nhất của wrapper giảm 0,019 ns. Đường này đi từ CS đến MISO và không phải đường giới hạn Fmax.

## 4. Các phương án đã thử

Mọi lượt dùng cùng RTL, SDC, plugin và chu kỳ 40 ns. Lượt đối chứng tái lập đúng số v3.0.

| Cấu hình | Wrapper: µm² / µW | APB: µm² / µW | Quyết định |
|---|---:|---:|---|
| v3.0 (đối chứng) | 11 561,1 / 338,0 | 10 221,1 / 305,8 | |
| `AREA 1` | 11 608,6 / 354,6 | 10 336,2 / 305,6 | Loại: diện tích tăng |
| `AREA 2` | 11 040,6 / 336,2 | 9 885,7 / 307,8 | Dùng kèm clock buffer nhỏ |
| `AREA 3` | 12 816,0 / 353,1 | 11 499,8 / 496,2 | Loại: lớn hơn và tốn điện |
| Biên sửa slew 10% | 11 508,5 / 337,8 | 10 203,5 / 306,3 | Loại: 43 và 22 vi phạm slew |
| Bỏ buffer đầu vào | 11 513,5 / 337,7 | 9 880,7 / 303,4 | Không chọn, xem dưới bảng |
| **`AREA 2` + `clkbuf_4`/`clkbuf_2`** | **10 950,5 / 317,4** | **9 788,1 / 288,8** | **v4.0** |
| v4.0 + loại `clkdlybuf` | 10 940,5 / 317,0 | 9 786,9 / 287,9 | Chênh lệch không đáng kể |
| v4.0 + bỏ buffer đầu vào | 10 900,5 / 318,1 | 9 452,8 / 283,7 | Không chọn |

Bỏ buffer đầu vào giúp APB nhỏ thêm 3,4%, nhưng mạch ngoài phải lái trực tiếp cổng bên trong. Wrapper, tức phần được chế tạo, gần như không có lợi. Phân tích chi tiết và công thức PPA nằm trong [báo cáo công thức PPA](../reports/2026-12-15_bao_cao_cong_thuc_ppa.md).

## 5. Giới hạn và rủi ro

### 5.1. Biên slew của wrapper còn 14,2 ps

Chân xấu nhất là `_0993_/A`, do `_0744_` (`a31oi_2`) lái 5 tải với tổng điện dung 0,034 pF.

| Corner | Slew (ns) | Giới hạn SDC (ns) |
|---|---:|---:|
| SS/Max RC | 0,736 | 0,75 |
| TT/nom | 0,45 | 0,75 |
| FF/min | 0,32 | 0,75 |

Mức này không đáng lo với chính layout này. Giới hạn mặc định của thư viện Sky130 là 1,5 ns, gấp đôi slew thực tế. Net này là net dữ liệu, và đường setup xấu nhất qua nó còn dư 28,2 ns. Rủi ro nằm ở lần harden sau: thay đổi RTL hoặc phiên bản công cụ có thể đẩy slew qua 0,75 ns và làm hỏng G7. Cần xem lại `drv.rpt` sau mỗi lần harden.

### 5.2. GDS trên GitHub Actions khác GDS cục bộ

`make harden` nạp [plugin chia gốc clock](../../flow_sta_layout/librelane_plugin_clock_root_split.py). Workflow `gds` của Tiny Tapeout chỉ đọc `src/config.json` nên không có bước này. Tiny Tapeout dùng GDS từ workflow. Để mô phỏng, wrapper được harden cục bộ không có plugin:

| Wrapper, không plugin | Diện tích (µm²) | Công suất (µW) | Vi phạm slew | Vi phạm fanout |
|---|---:|---:|---:|---:|
| v3.0 | 11 528,6 | 334,9 | 17 | 1 |
| **v4.0** | **10 930,5** | **315,0** | **0** | **1** |

- Vi phạm fanout còn lại là gốc clock lái 16 tải, vượt giới hạn 10 của SDC. Slew và điện dung đều đạt. LibreLane chỉ cảnh báo, không dừng.
- Setup thấp nhất +21,944 ns, hold thấp nhất +0,038 ns. DRC, LVS và antenna đạt.
- Bản này cũng đạt 19/19 mục precheck và test wrapper trên netlist.

Vì vậy kết luận "0 vi phạm" của v3.0 và v4.0 chỉ đúng với layout cục bộ. Báo cáo v3.0 chưa nêu điều này.

### 5.3. Chưa kiểm tra

- **GLS có SDF** trên Questa (G8). Máy harden không có Questa.
- **108 test ẩn** trên netlist v4.0. Kết quả 108/108 hiện có là của RTL.
- **Công suất** của APB chỉ có ước tính vectorless. VCD của wrapper dùng mô phỏng chức năng, chưa tính glitch.

## 6. Kết quả chi tiết

### 6.1. Timing với RC trích xuất

Mỗi ô ghi setup / hold slack (ns). TNS bằng 0 ở mọi corner.

| Corner | Wrapper | APB |
|---|---:|---:|
| max_ss_100C_1v60 | 21,9450 / 0,6172 | 16,6277 / 0,6726 |
| nom_ss_100C_1v60 | 21,9537 / 0,6122 | 16,7211 / 0,6677 |
| min_ss_100C_1v60 | 21,9687 / 0,6055 | 16,8098 / 0,6630 |
| max_tt_025C_1v80 | 22,7681 / 0,1921 | 20,2190 / 0,2111 |
| nom_tt_025C_1v80 | 22,7734 / 0,1893 | 20,2691 / 0,2083 |
| min_tt_025C_1v80 | 22,7823 / 0,1860 | 20,3176 / 0,2057 |
| max_ff_n40C_1v95 | 23,1051 / 0,0426 | 21,5781 / 0,0426 |
| nom_ff_n40C_1v95 | 23,1087 / 0,0404 | 21,6116 / 0,0406 |
| min_ff_n40C_1v95 | 23,1146 / 0,0380 | 21,6395 / 0,0389 |

### 6.2. Công suất TT/nom (µW)

| Nhóm | Wrapper v3.0 | Wrapper v4.0 | APB v3.0 | APB v4.0 |
|---|---:|---:|---:|---:|
| Clock | 138,67 | 118,61 | 98,40 | 81,15 |
| Sequential | 182,76 | 182,51 | 141,60 | 139,14 |
| Combinational | 16,61 | 16,29 | 65,79 | 68,48 |
| **Tổng, vectorless** | **338,04** | **317,41** | **305,79** | **288,77** |
| **Tổng, theo VCD** | 317,84 | **296,53** (−6,7%) | chưa đo | chưa đo |

### 6.3. Thống kê vật lý

| Chỉ tiêu | Wrapper v3.0 | Wrapper v4.0 | APB v3.0 | APB v4.0 |
|---|---:|---:|---:|---:|
| Diện tích core (µm²) | 16 493,3 | 16 493,3 | 20 756,2 | 20 299,5 |
| Tỷ lệ sử dụng core | 70,10% | 66,39% | 49,24% | 48,22% |
| Số standard cell | 1 224 | 1 173 | 1 189 | 1 163 |
| Tổng chiều dài dây (µm) | 24 994 | 24 218 | 21 802 | 21 738 |
| Số via | 7 534 | 7 115 | 6 301 | 6 217 |

Tile Tiny Tapeout 1×1 giữ nguyên 161,00 × 111,52 µm. Core của APB nhỏ lại vì floorplan APB tính theo diện tích cell.

### 6.4. Kiểm tra đã chạy

| Kiểm tra v4.0 | Wrapper | APB |
|---|---|---|
| Lint | 0 lỗi, 0 cảnh báo | 0 lỗi, 0 cảnh báo |
| Setup, hold ở 9 corner | Đạt | Đạt |
| Slew, fanout, capacitance | 0 vi phạm | 0 vi phạm |
| LEC sau route (RTL ↔ netlist) | Đạt | Đạt |
| Routing DRC, Magic DRC, LVS, antenna | Đạt | Đạt |
| KLayout DRC | Đạt qua precheck | 0 lỗi |
| Precheck Tiny Tapeout, chạy cục bộ | 19/19 | Không áp dụng |
| GLS chức năng, không SDF, cocotb và Icarus | 1/1 | 20/20 test công khai, seed 1 |

## 7. Tái lập

```bash
nix-shell ~/librelane/shell.nix
export PDK_ROOT="$HOME/.ciel"

make -C flow_sta_layout harden
make -C flow_sta_layout harden_apb
make -C flow_sta_layout -k signoff TOP=tt_um_hust_apb_uart
make -C flow_sta_layout -k signoff TOP=apb_uart
```

Để mô phỏng GitHub Actions, thêm `CLOCK_ROOT_SPLIT=0` vào lệnh `harden`. Để quay lại v3.0, đặt `SYNTH_STRATEGY` về `AREA 0` và xóa khóa `CTS_CLK_BUFFERS`.

Môi trường: LibreLane 3.0.14, Sky130A `8afc8346a57fe1ab7934ba5a6056ea8b43078e71`, thư viện `sky130_fd_sc_hd`. SDC: chu kỳ 40 ns, uncertainty 0,25 ns, I/O delay 8 ns, max transition 0,75 ns, max capacitance 0,2 pF, max fanout 10.

### File kết quả v4.0

| Nội dung | Wrapper | APB |
|---|---|---|
| GDS | [tt_um_hust_apb_uart.gds](../../runs/wokwi/final/gds/tt_um_hust_apb_uart.gds) | [apb_uart.gds](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-16_00-01-23/final/gds/apb_uart.gds) |
| LibreLane metrics | [metrics.json](../../runs/wokwi/final/metrics.json) | [metrics.json](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-16_00-01-23/final/metrics.json) |
| Bảng signoff | [metrics.md](../../flow_sta_layout/out/tt_um_hust_apb_uart/metrics.md) | [metrics.md](../../flow_sta_layout/out/apb_uart/metrics.md) |
| Log v4.0 | [Layout](../../runs/v4.0-logs/tt_um_hust_apb_uart-layout.log) · [Signoff](../../runs/v4.0-logs/tt_um_hust_apb_uart-signoff.log) | [Layout](../../runs/v4.0-logs/apb_uart-layout.log) · [Signoff](../../runs/v4.0-logs/apb_uart-signoff.log) |

Các link trỏ tới file cục bộ do flow tạo và Git bỏ qua. Layout wrapper v3.0 được giữ ở `runs/wokwi_v3.0`, kết quả signoff v3.0 ở `runs/v3.0-signoff`. Hai SHA-256 sau nhận diện GDS của lượt v4.0:

```text
29f6ae80b7ab0d470031f3930f0a64fabfea5dfd4b81f52c10591fab470faf18  tt_um_hust_apb_uart.gds
ec8e6d5edd82b9306566c2403f05ca279d6717b9f82673d11a47ed5a3e08a529  apb_uart.gds
```
