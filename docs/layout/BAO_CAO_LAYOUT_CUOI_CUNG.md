# Báo cáo layout cuối cùng — SPI–APB–UART

**Ngày 17/12/2026 · RTL v2.0 · Wrapper `tt_um_hust_apb_uart`: layout v4.0 · `apb_uart`: layout v4.1 · Sky130 HD · 25 MHz**

So với v1.0, wrapper Tiny Tapeout giảm **40,8% công suất** và **22,4% diện tích cell**. Số vi phạm slew giảm từ 179 xuống 0, số vi phạm fanout từ 1 xuống 0. Cả hai top đạt `make signoff` ở 25 MHz.

**Việc còn mở:** chưa chạy GLS có SDF cho hai layout này. Netlist `apb_uart` v4.0 đã trượt bước này do lỗi hold ở cổng APB. Bản v4.1 sửa lỗi theo STA nhưng chưa được GLS xác nhận (mục 4).

Báo cáo này gộp [v3.0](BAO_CAO_LAYOUT_v3.0.md) và [v4.0/v4.1](BAO_CAO_LAYOUT_v4.0.md). Hai file đó vẫn được giữ để tra số liệu từng corner và từng phép thử.

## 1. Số liệu cuối cùng so với v1.0 và v2.0

Cột v2.0 là layout v2.3, tức kết quả cuối của [báo cáo v2.0](BAO_CAO_LAYOUT_v2.0.md). Lượt v2.0 đầu tiên còn vi phạm slew và fanout, xem mục 3.

### 1.1. Wrapper `tt_um_hust_apb_uart` (thiết kế đưa lên Tiny Tapeout)

| Chỉ tiêu sau route | v1.0 | v2.0 | **Cuối (v4.0)** | So với v1.0 | So với v2.0 |
|---|---:|---:|---:|---:|---:|
| Fmax, SS/Max RC (MHz) | không đo được | 66,1 | **81,7** | — | **+23,7%** |
| Công suất TT/nom (µW) | 535,93 | 491,32 | **317,41** | **−40,8%** | **−35,4%** |
| Trong đó: clock (µW) | ≈ 284 | 280,37 | **118,61** | **−58%** | **−57,7%** |
| Diện tích standard cell (µm²) | 14 117,3 | 13 375,3 | **10 950,5** | **−22,4%** | **−18,1%** |
| Tỷ lệ sử dụng core | 85,6% | 81,1% | **66,4%** | −19,2 điểm | −14,7 điểm |
| Số standard cell | 1 384 | 1 348 | **1 173** | −15,2% | −13,0% |
| Số flip-flop | 181 | 165 | **165** | −16 | 0 |
| Diện tích clock buffer (µm²) | 1 158,6 | 1 151,1 | **375,4** | −67,6% | −67,4% |
| Số buffer sửa timing | 214 | 212 | **82** | −61,7% | −61,3% |
| Tổng chiều dài dây (µm) | 37 590 | 30 827 | **24 218** | −35,6% | −21,4% |
| Setup slack thấp nhất (ns) | +21,998 | +22,212 | **+21,945** | −0,053 | −0,267 |
| Hold slack thấp nhất (ns) | +0,112 | +0,109 | **+0,038** | −0,074 | −0,071 |
| Slew lớn nhất, giới hạn 0,75 ns | 1,05 | 0,711 | **0,736** | Đạt | Đạt |
| Vi phạm slew / fanout / cap | 179 / 1 / 0 | 0 / 0 / 0 | **0 / 0 / 0** | Hết lỗi | Giữ nguyên |

Tile Tiny Tapeout 1×1 cố định ở 161,00 × 111,52 µm. Diện tích cell nhỏ hơn giúp tile bớt chật, không làm chip nhỏ hơn.

### 1.2. `apb_uart` (dùng cho STA, LEC và GLS, không chế tạo)

| Chỉ tiêu sau route | v1.0 | v2.0 | **Cuối (v4.1)** | So với v1.0 | So với v2.0 |
|---|---:|---:|---:|---:|---:|
| Fmax, SS/Max RC (MHz) | 55,2 | 67,1 | **81,5** | **+47,6%** | **+21,4%** |
| Công suất TT/nom (µW) | 306,73 | 321,26 | **292,86** | **−4,5%** | **−8,8%** |
| Trong đó: clock (µW) | 104,17 | 111,53 | **81,20** | −22,1% | −27,2% |
| Diện tích standard cell (µm²) | 11 010,6 | 10 940,5 | **10 724,0** | −2,6% | −2,0% |
| Số standard cell | 1 253 | 1 268 | **1 258** | +0,4% | −0,8% |
| Số flip-flop | 126 | 126 | **126** | 0 | 0 |
| Diện tích clock buffer (µm²) | 357,8 | 350,3 | **237,7** | −33,6% | −32,1% |
| Số buffer sửa timing | 177 | 221 | **208** | +17,5% | −5,9% |
| Tổng chiều dài dây (µm) | 22 896 | 22 513 | **23 029** | +0,6% | +2,3% |
| Setup slack thấp nhất (ns) | +13,131 | +16,506 | **+16,638** | +3,507 | +0,132 |
| Hold slack thấp nhất (ns) | +0,107 | +0,112 | **+0,113** ¹ | +0,006 | +0,001 |
| Slew lớn nhất, giới hạn 0,75 ns | 0,982 | 0,653 | **0,642** | Đạt | Đạt |
| Vi phạm slew / fanout / cap | 88 / 1 / 0 | 0 / 0 / 0 | **0 / 0 / 0** | Hết lỗi | Giữ nguyên |

¹ v4.1 kiểm hold ở cổng APB với input delay tối thiểu 0,25 ns. Hai bản trước dùng 8 ns, nên điều kiện của v4.1 chặt hơn.

Diện tích của `apb_uart` giảm ít vì v4.1 thêm 93 buffer để sửa hold ở cổng APB. Bản v4.0 chỉ 9 788,1 µm² nhưng trượt GLS có SDF.

### 1.3. Cách đo

- **Công suất:** ước tính vectorless của OpenSTA ở TT 25 °C, 1,80 V, SPEF nominal. Đây không phải công suất đo khi chạy ứng dụng.
- **Fmax:** 1 / T_min. T_min là chu kỳ nhỏ nhất còn setup slack ≥ 0 ở SS 100 °C, 1,60 V, Max RC, khi I/O delay giữ ở 20% chu kỳ. Các số v1.0 và v2.0 được đo ngày 17/12/2026 trên layout còn lưu. Cùng cách đo cho đúng số v3.0, v4.0 và v4.1 đã công bố.
- **Fmax của wrapper v1.0** không đo được vì layout đó đã bị ghi đè.
- **Công suất clock của wrapper v1.0** tính từ tỷ lệ 53,0% trong [báo cáo v1.0](BAO_CAO_LAYOUT_v1.0.md).
- `pclk` theo đặc tả vẫn là 25 MHz. Fmax cao hơn là biên timing, không làm UART truyền nhanh hơn.

## 2. Tất cả các cách đã áp dụng cho layout

v3.0, v4.0 và v4.1 không sửa RTL. Chúng chỉ đổi cấu hình LibreLane và SDC.

| # | Cách áp dụng | Từ bản | Nhắm tới | Trong bản cuối |
|---|---|---|---|---|
| 1 | Sửa slew và timing sau global routing | v2.1 | Slew | Có |
| 2 | Chia gốc cây clock thành 2 nhánh | v2.2 | Fanout | Có, chỉ khi harden cục bộ |
| 3 | Tăng biên sửa slew | v2.2 | Slew | Có |
| 4 | Đổi 6 cell yếu theo tên (ECO) | v2.3 | Slew | Không, thay bằng cách 7 |
| 5 | Buffer gốc và lá clock nhỏ: `clkbuf_2` | v3.0 | Công suất | Có |
| 6 | Giảm biên hold của resizer | v3.0 | Diện tích | Wrapper: có. APB: không |
| 7 | Loại các cell lái yếu | v3.0 | Slew | Có |
| 8 | Buffer clock tầng giữa nhỏ: `clkbuf_4` | v4.0 | Công suất | Có |
| 9 | Tổng hợp bằng `AREA 2` | v4.0 | Diện tích, Fmax | Có |
| 10 | Ràng buộc hold ở cổng APB | v4.1 | Hold | Chỉ APB |

### 2.1. Sửa lỗi điện (v2.1 đến v2.3)

**Cách 1. Sửa sau global routing.** `RUN_POST_GRT_DESIGN_REPAIR` và `RUN_POST_GRT_RESIZER_TIMING` cho OpenROAD sửa thêm một lần, khi đã có ước lượng dây tốt hơn.

**Cách 2. Chia gốc cây clock.** Buffer gốc lái trực tiếp 16 nhánh, vượt giới hạn fanout 10. [Plugin LibreLane](../../flow_sta_layout/librelane_plugin_clock_root_split.py) chèn hai buffer ngay sau CTS, mỗi buffer lái 8 nhánh. Fanout của gốc giảm từ 16 xuống 2.

**Cách 3. Tăng biên sửa slew.** `DESIGN_REPAIR_MAX_SLEW_PCT` là 30 ở wrapper và 45 ở APB. `GRT_DESIGN_REPAIR_MAX_SLEW_PCT` là 40 ở cả hai.

**Cách 4. Đổi 6 cell theo tên.** v2.3 thay sáu driver yếu bằng bản lái mạnh hơn. Cách này hỏng khi công cụ đặt lại tên cell, nên v3.0 thay nó bằng cách 7.

### 2.2. Giảm công suất và diện tích (v3.0)

**Cách 5. Buffer clock nhỏ ở gốc và lá.** Clock chiếm 57% công suất của wrapper v2.3. Cây clock có 35 buffer `clkbuf_16`, trong khi mỗi buffer lá chỉ lái 5–6 flip-flop. Đặt `CTS_ROOT_BUFFER` là `clkbuf_2` thay toàn bộ 35 buffer này. Ba mức đã thử trên wrapper:

| Root buffer | Công suất (µW) | Clock (µW) | Diện tích (µm²) |
|---|---:|---:|---:|
| `clkbuf_8` ² | 399,9 | 197,5 | 11 976,5 |
| `clkbuf_4` | 356,4 | 156,4 | 11 668,7 |
| **`clkbuf_2`** | **338,0** | **138,7** | **11 561,1** |

² Lượt này chưa loại `clkbuf_1`, nên chỉ so sánh trực tiếp được hai hàng dưới.

**Cách 6. Giảm biên hold của resizer.** SDC đã có 0,25 ns uncertainty cho hold. Biên 0,1/0,05 ns của resizer cộng thêm lên đó và làm công cụ chèn nhiều cell trễ. Giảm còn 0,03/0,02 ns đưa số cell trễ chèn sau CTS từ 132 xuống 22, tiết kiệm khoảng 1 080 µm² và 12 µW. Hold vẫn dương ở cả chín corner.

**Cách 7. Loại các cell lái yếu.** Mọi vi phạm slew còn lại đến từ `buf_1` và `a2111oi_1`. `EXTRA_EXCLUDED_CELLS` cấm hai cell này và `clkbuf_1`, vì resizer dùng `clkbuf_1` để thay `buf_1`. Kết quả là 0 vi phạm mà không cần sửa theo tên cell.

### 2.3. Tối ưu thêm (v4.0)

**Cách 8. Buffer clock tầng giữa nhỏ.** v3.0 vẫn còn 16 buffer `clkbuf_8` ở tầng giữa. Bỏ cell này khỏi `CTS_CLK_BUFFERS` khiến CTS dùng `clkbuf_4`. Công suất clock của wrapper giảm thêm từ 138,67 xuống 118,61 µW. Skew gần như không đổi.

**Cách 9. Tổng hợp bằng `AREA 2`.** So với `AREA 0`, ABC giữ nhiều cấu trúc logic tương đương hơn và ánh xạ sang cell thêm một lượt. Ở wrapper, diện tích logic tổ hợp giảm từ 6 018 xuống 5 572 µm². Fmax tăng từ 69,8 lên 81,7 MHz.

### 2.4. Sửa hold ở cổng APB (v4.1, chỉ `apb_uart`)

**Cách 10. Thêm input delay tối thiểu.** Testbench đổi tín hiệu APB đúng sườn `pclk`, nên dữ liệu tới flip-flop trước khi clock đi hết cây clock. SDC cũ dùng input delay 8 ns cho cả setup lẫn hold, vì vậy STA không thấy lỗi. v4.1 thêm `set_input_delay -min 0.25` và tăng biên hold lên 0,1/0,1 ns.

| Hold ở cổng APB khi tín hiệu đổi tại sườn `pclk` (ps) | TT | SS | FF |
|---|---:|---:|---:|
| v3.0 | −60 | −93 | −57 |
| v4.0 | −81 | −60 | −74 |
| **v4.1** | **+458** | **+988** | **+301** |

So với v4.0, diện tích tăng 9,6% và công suất tăng 1,4%. Wrapper không có lỗi này vì bus APB nằm bên trong chip.

### 2.5. Đã thử nhưng không dùng

| Phương án | Lý do |
|---|---|
| Nhóm sink clock (`CTS_SINK_CLUSTERING_*`) | Tắt hay bật cho kết quả giống hệt. Khóa vẫn còn trong cấu hình |
| `CTS_BALANCE_LEVELS` | OpenROAD báo tùy chọn đã lỗi thời |
| `AREA 1` | Diện tích tăng |
| `AREA 3` | Diện tích và công suất đều tăng |
| Giảm biên sửa slew còn 10% | Phát sinh 43 vi phạm slew ở wrapper và 22 ở APB |
| Bỏ buffer đầu vào | Wrapper gần như không có lợi. Mạch ngoài phải lái trực tiếp cổng bên trong |
| Loại thêm `clkdlybuf` | Chênh lệch không đáng kể |
| RTL đếm chu kỳ bit thay cho `tick` | Trái đặc tả về oversampling 16×, và công suất còn tăng |
| Clock gating | Đặc tả cấm (REQ-RTL-01) |

## 3. Kết quả qua từng bản

| Top và bản | Diện tích (µm²) | Công suất (µW) | Fmax (MHz) | Setup (ns) | Hold (ns) | Vi phạm slew / fanout |
|---|---:|---:|---:|---:|---:|---:|
| Wrapper v1.0 | 14 117,3 | 535,93 | — | +21,998 | +0,112 | 179 / 1 |
| Wrapper v2.0, lượt đầu | 13 399,1 | 485,55 | — | +22,017 | +0,113 | 135 / 1 |
| Wrapper v2.3 | 13 375,3 | 491,32 | 66,1 | +22,212 | +0,109 | 0 / 0 |
| Wrapper v3.0 | 11 561,1 | 338,04 | 69,8 | +21,964 | +0,030 | 0 / 0 |
| **Wrapper v4.0 (cuối)** | **10 950,5** | **317,41** | **81,7** | **+21,945** | **+0,038** | **0 / 0** |
| APB v1.0 | 11 010,6 | 306,73 | 55,2 | +13,131 | +0,107 | 88 / 1 |
| APB v2.0, lượt đầu | 10 832,9 | 311,12 | 64,5 | +15,813 | +0,114 | 61 / 1 |
| APB v2.3 | 10 940,5 | 321,26 | 67,1 | +16,506 | +0,112 | 0 / 0 |
| APB v3.0 | 10 221,1 | 305,79 | 67,5 | +15,244 | +0,037 | 0 / 0 |
| APB v4.0 (trượt GLS có SDF) | 9 788,1 | 288,77 | 81,4 | +16,628 | +0,039 | 0 / 0 |
| **APB v4.1 (cuối)** | **10 724,0** | **292,86** | **81,5** | **+16,638** | **+0,113** | **0 / 0** |

Từ v1.0 lên v2.0 có cả thay đổi RTL: `spi2apb` bớt 16 flip-flop, `uart_regs` và `baud_gen` rút ngắn đường tổ hợp. Vì vậy mức cải thiện so với v1.0 gồm cả phần của RTL. Mức cải thiện so với v2.3 chỉ đến từ cấu hình layout.

## 4. Trạng thái kiểm tra

| Kiểm tra | Wrapper v4.0 | APB v4.1 |
|---|---|---|
| Setup và hold ở 9 corner | Đạt | Đạt |
| Slew, fanout, capacitance | 0 vi phạm | 0 vi phạm |
| Routing DRC, Magic DRC, LVS, antenna | Đạt | Đạt |
| KLayout DRC | Đạt qua precheck | 0 lỗi |
| LEC sau route (RTL ↔ netlist) | Đạt | Đạt |
| Precheck Tiny Tapeout, chạy cục bộ | 19/19 | Không áp dụng |
| GLS chức năng, không SDF | 1/1 | 20/20 |
| **GLS có SDF (G8)** | **Chưa chạy** | **Chưa chạy** |

**Rủi ro cần xử lý**

1. **GLS có SDF.** Cần chạy 20 test công khai trên Questa ở TT, SS và FF cho `apb_uart` v4.1. Wrapper v4.0 cũng chưa chạy bước này.
2. **GDS của GitHub Actions khác GDS cục bộ.** Tiny Tapeout lấy GDS từ workflow `gds`, và workflow này không nạp plugin ở cách 2. Khi mô phỏng cục bộ không có plugin, wrapper có diện tích 10 930,5 µm², công suất 315,0 µW, 0 vi phạm slew và **1 vi phạm fanout**. Các kiểm tra timing, DRC, LVS và antenna vẫn đạt.
3. **Biên slew của wrapper chỉ còn 14,2 ps** so với giới hạn 0,75 ns của SDC. Giới hạn của thư viện là 1,5 ns, nên layout này an toàn. Cần xem lại `drv.rpt` sau mỗi lần harden.
4. **Biên hold của wrapper là +0,038 ns**, đã tính 0,25 ns uncertainty.

## 5. Cấu hình cuối và cách tái lập

Các khóa tối ưu trong [src/config.json](../../src/config.json) và [librelane_apb_uart/config.json](../../flow_sta_layout/librelane_apb_uart/config.json):

| Khóa | Wrapper | APB |
|---|---|---|
| `SYNTH_STRATEGY` | `AREA 2` | `AREA 2` |
| `CTS_ROOT_BUFFER` | `clkbuf_2` | `clkbuf_2` |
| `CTS_CLK_BUFFERS` | `clkbuf_4`, `clkbuf_2` | `clkbuf_4`, `clkbuf_2` |
| `EXTRA_EXCLUDED_CELLS` | `buf_1`, `clkbuf_1`, `a2111oi_1` | `buf_1`, `clkbuf_1`, `a2111oi_1` |
| `PL_RESIZER_HOLD_SLACK_MARGIN` | 0,03 | 0,1 |
| `GRT_RESIZER_HOLD_SLACK_MARGIN` | 0,02 | 0,1 |
| `DESIGN_REPAIR_MAX_SLEW_PCT` | 30 | 45 |
| `GRT_DESIGN_REPAIR_MAX_SLEW_PCT` | 40 | 40 |
| `RUN_POST_GRT_DESIGN_REPAIR` | `true` | `true` |
| `RUN_POST_GRT_RESIZER_TIMING` | `true` | `true` |
| `PNR_SDC_FILE`, `SIGNOFF_SDC_FILE` | Mặc định | [apb_uart.sdc](../../flow_sta_layout/librelane_apb_uart/apb_uart.sdc) |

Tên cell trong bảng bỏ tiền tố `sky130_fd_sc_hd__`.

```bash
nix-shell ~/librelane/shell.nix
export PDK_ROOT="$HOME/.ciel"

make -C flow_sta_layout harden
make -C flow_sta_layout harden_apb
make -C flow_sta_layout -k signoff TOP=tt_um_hust_apb_uart
make -C flow_sta_layout -k signoff TOP=apb_uart
```

Môi trường: LibreLane 3.0.14, Sky130A `8afc8346a57fe1ab7934ba5a6056ea8b43078e71`. SDC: chu kỳ 40 ns, uncertainty 0,25 ns, I/O delay 8 ns, max transition 0,75 ns, max capacitance 0,2 pF, max fanout 10.

GDS nằm trong các thư mục run cục bộ mà Git bỏ qua: `runs/wokwi/final/gds/` (wrapper) và `flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-17_11-25-23/final/gds/` (APB).

```text
29f6ae80b7ab0d470031f3930f0a64fabfea5dfd4b81f52c10591fab470faf18  tt_um_hust_apb_uart.gds (v4.0)
11234f41035af13796f9e56df80d70601992c4c368e1027e419aa29c86b0764f  apb_uart.gds (v4.1)
```
