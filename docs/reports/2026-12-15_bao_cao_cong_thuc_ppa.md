# Báo cáo: công thức tính PPA, cách lấy thông số và hướng tối ưu

**Ngày 15/12/2026 · RTL v2.0 · Đối chứng: layout v3.0 · Sky130 HD · `pclk` 25 MHz (40 ns)**

## 1. Kết luận

Đổi hai khóa cấu hình LibreLane, không sửa RTL, cải thiện cả ba chỉ số PPA ở cả hai top:

```json
"SYNTH_STRATEGY": "AREA 2",
"CTS_CLK_BUFFERS": ["sky130_fd_sc_hd__clkbuf_4", "sky130_fd_sc_hd__clkbuf_2"]
```

| Chỉ số | Wrapper v3.0 | Wrapper đề xuất | APB v3.0 | APB đề xuất |
|---|---:|---:|---:|---:|
| Fmax, SS/Max RC (MHz) | 69,8 | **81,7** (+17%) | 67,5 | **81,4** (+21%) |
| Công suất TT/nom, 25 MHz (µW) | 338,0 | **317,4** (−6,1%) | 305,8 | **288,8** (−5,5%) |
| Diện tích standard cell (µm²) | 11 561,1 | **10 950,5** (−5,3%) | 10 221,1 | **9 788,1** (−4,2%) |
| FoM = P × T_min × A (tương đối, nhỏ hơn là tốt) | 1,000 | **0,760** | 1,000 | **0,751** |

**Cập nhật 16/12/2026:** cấu hình này đã được áp dụng thành [layout v4.0](../layout/BAO_CAO_LAYOUT_v4.0.md) và đạt `make signoff` ở cả hai top. Chưa chạy GLS có SDF. Số liệu dưới đây là của layout cục bộ, có plugin chia gốc clock. GitHub Actions không nạp plugin này (báo cáo v4.0, mục 5.2). Điểm yếu cần cân nhắc: biên slew nhỏ nhất của wrapper giảm từ 0,10 xuống 0,01 ns (mục 6.3).

## 2. Các file chứa thông số

`<RUN>` là `runs/wokwi` với wrapper, hoặc `flow_sta_layout/librelane_apb_uart/runs/<tag>` với APB. `<STA>` là `<RUN>/58-openroad-stapostpnr`; số bước có thể đổi theo phiên bản LibreLane.

| Ký hiệu | Ý nghĩa | Lấy ở đâu |
|---|---|---|
| T_clk | Chu kỳ ràng buộc | `CLOCK_PERIOD` trong `src/config.json` |
| WS_setup, WS_hold | Slack xấu nhất mọi corner | `<RUN>/final/metrics.json`: `timing__setup__ws`, `timing__hold__ws` |
| WS_r2r | Slack setup xấu nhất reg→reg | `metrics.json`: `timing__setup_r2r__ws` |
| Đường tới hạn | Điểm đầu, điểm cuối, từng cell | `<STA>/max_ss_100C_1v60/max.rpt` |
| P theo nhóm | Clock, Sequential, Combinational, Leakage | `<STA>/nom_tt_025C_1v80/power.rpt` |
| A_cell | Diện tích standard cell, không gồm filler | `metrics.json`: `design__instance__area__stdcell` |
| A_core, A_die | Diện tích core và die | `metrics.json`: `design__core__area`, `design__die__area` |
| Diện tích theo loại | FF, tổ hợp, clock buffer, timing repair | `metrics.json`: `design__instance__area__class:*` |
| N_FF | Số flip-flop | `metrics.json`: `design__instance__count__class:sequential_cell` |
| Vi phạm điện | Slew, cap, fanout | `metrics.json`: `design__max_{slew,cap,fanout}_violation__count` |

`power__total` trong `metrics.json` **không** dùng để báo cáo công suất điển hình: nó là giá trị lớn nhất trong các corner (397,8 µW với wrapper), không phải TT/nom (338,0 µW).

Lệnh lấy nhanh, chạy từ thư mục gốc:

```bash
RUN=runs/wokwi
python3 - "$RUN" <<'PY'
import glob, json, sys
run = sys.argv[1]
m = json.load(open(f"{run}/final/metrics.json"))
for k in ("timing__setup__ws", "timing__setup_r2r__ws", "timing__hold__ws",
          "design__instance__area__stdcell", "design__core__area",
          "design__instance__count__class:sequential_cell"):
    print(f"{k:50s} {m[k]}")
print(open(glob.glob(f"{run}/*stapostpnr/nom_tt_025C_1v80/power.rpt")[0]).read())
PY
```

## 3. Performance

### 3.1. Fmax

Điều kiện setup của một đường là `T_clk ≥ T_trễ`. Vì vậy:

```
Fmax = 1 / T_min
```

T_min là giá trị lớn nhất trong các loại đường sau. Flow đặt I/O delay bằng 20% chu kỳ, nên 8 ns ở 40 ns sẽ co lại khi giảm chu kỳ. Mỗi loại đường có công thức riêng:

| Loại đường | T_min | Lý do |
|---|---|---|
| reg→reg | T_clk − WS | Không có I/O delay |
| input→reg, reg→output | T_clk − WS / 0,8 | Một phía I/O chiếm 0,2·T |
| input→output | T_clk − WS / 0,6 | Hai phía I/O chiếm 0,4·T |

WS là slack của đúng loại đường đó ở corner chậm nhất, `max_ss_100C_1v60`.

**Ví dụ, wrapper v3.0**

- reg→reg: 40 − 25,685 = 14,32 ns.
- input→output (`ui_in[2]`→`uo_out[2]`): 40 − 21,964/0,6 = 3,39 ns.
- T_min = 14,32 ns, Fmax = **69,8 MHz**. Đường có slack nhỏ nhất ở 40 ns không phải là đường giới hạn Fmax.

**Ví dụ, APB v3.0**

- input→output (`paddr[8]`→`prdata[12]`): 40 − 15,244/0,6 = 14,59 ns.
- input→reg (`pstrb[0]`→`_1123_`): slack 0,153 ns ở T = 15 ns, nên T_min = 15 − 0,153/0,8 = 14,81 ns.
- T_min = 14,81 ns, Fmax = **67,5 MHz**.

Nếu mạch ngoài thật sự cần 8 ns cố định mỗi phía thì không được co I/O delay. Khi đó T_min = T_clk − WS cho mọi đường: 18,04 ns (55 MHz) với wrapper và 24,76 ns (40 MHz) với APB.

### 3.2. Hai mức Fmax cần phân biệt

1. **Fmax của một layout có sẵn:** giữ netlist và SPEF, giảm chu kỳ trong SDC, chạy lại STA đến khi WS = 0.
2. **Fmax của thiết kế:** giảm `CLOCK_PERIOD`, chạy lại toàn bộ flow để công cụ tối ưu cho tốc độ, rồi áp dụng cách 1 cho layout mới.

Kết quả quét với cấu hình v3.0 (công suất TT/nom tại chính tần số đặt):

| Top | `CLOCK_PERIOD` (ns) | WS setup (ns) | Diện tích (µm²) | Công suất (µW) | Fmax của layout đó |
|---|---:|---:|---:|---:|---:|
| Wrapper | 40 | +21,964 | 11 561,1 | 338,0 | 69,8 MHz |
| Wrapper | 14 | +0,427 | 11 571,1 | 966,4 | — |
| Wrapper | 10 | −0,177 | 11 710,0 | 1 352,9 | **98,2 MHz** |
| APB | 40 | +15,244 | 10 221,1 | 305,8 | 67,5 MHz |
| APB | 20 | +3,244 | 10 221,1 | 611,6 | 67,5 MHz |
| APB | 14 | −0,125 | 10 234,8 | 874,4 | — |
| APB | 10 | −0,215 | 10 400,0 | 1 230,7 | **96,5 MHz** |

Thiết kế có thể đạt gần 100 MHz với diện tích tăng dưới 2%. Tuy nhiên đặc tả cố định `pclk` ở 25 MHz, và đặc tả ghi pad Tiny Tapeout chỉ cho khoảng 66 MHz. Bảng BAUD cũng phải tính lại nếu đổi tần số.

### 3.3. Throughput và latency

```
chu_kỳ_bit       = 16 × div_int + div_frac
T_UART           = chu_kỳ_bit × (1 + data + parity + stop) / f_pclk
Throughput_UART  = 1 / T_UART                        (ký tự/s)
T_SPI            = 56 / f_SCLK,  f_SCLK ≤ f_pclk / 10
T_ký_tự (TX/SPI) ≈ T_UART + (56 + 48) / f_SCLK
Băng thông APB   = 32 bit × f_pclk / 2 chu kỳ
```

TX cần hai lệnh SPI cho mỗi ký tự (TXDATA và CTRL). CTRL có hiệu lực sau bit thứ 48. Thiết kế không có FIFO, nên phần SPI không chồng lên phần UART.

| Đại lượng (25 MHz, 8N1) | 115 200 baud | 921 600 baud |
|---|---:|---:|
| chu_kỳ_bit | 217 | 27 |
| T_UART | 86,8 µs | 10,8 µs |
| T_ký_tự qua SPI 2,5 MHz | 128,4 µs | 52,4 µs |
| Ký tự/s (cận trên) | ≈ 7 790 | ≈ 19 080 |
| Hiệu suất đường truyền | 68% | 21% |

Các giá trị này tính từ RTL. Chúng chưa gồm khoảng nghỉ CS và trễ firmware. Tăng Fmax không tăng throughput khi `pclk` vẫn là 25 MHz.

## 4. Power

### 4.1. Công thức

```
P_tổng      = P_internal + P_switching + P_leakage
P_switching = Σ ½ · TR · C · V²        TR: số lần chuyển mức mỗi giây của net
            = C_clk · V² · f           với net clock (2 lần chuyển mức mỗi chu kỳ)
P_internal  = Σ E_internal(cell) · tần suất chuyển mức     E lấy từ file .lib
P_leakage   = Σ I_leak · V

E_chu_kỳ    = P / f
E_ký_tự     = P × T_UART
```

Wrapper v3.0, TT/nom, activity mặc định:

| Nhóm | Internal (µW) | Switching (µW) | Tổng (µW) | Tỷ lệ |
|---|---:|---:|---:|---:|
| Sequential (165 FF) | 172,98 | 9,78 | 182,76 | 54,1% |
| Clock | 73,07 | 65,60 | 138,67 | 41,0% |
| Combinational | 10,56 | 6,05 | 16,61 | 4,9% |
| Leakage (đã gồm ở trên) | | | 0,009 | 0,003% |
| **Tổng** | 256,61 | 81,42 | **338,04** | 100% |

Kiểm tra ngược: C_clk = 65,60 µW / (1,8² × 25 MHz) ≈ 0,81 pF. E_chu_kỳ = 338,04 µW / 25 MHz = 13,5 pJ.

### 4.2. Vectorless và VCD

Activity mặc định chỉ là giả định. Để có số gần thực tế hơn, mô phỏng netlist sau route, ghi VCD rồi nạp vào OpenSTA:

| Wrapper v3.0, TT/nom | Công suất (µW) |
|---|---:|
| Vectorless, từ LibreLane | 338,0 |
| VCD của `ppa/workload.sv` (SPI và loopback 4 byte) | **317,8** |
| VCD khi nhàn rỗi, chỉ có clock chạy | **304,0** |

**95,7% công suất vẫn tiêu thụ khi chip không làm gì.** Phần này là cây clock và chân CLK của FF. Trung bình mỗi FF tốn 304,0 / 165 ≈ 1,84 µW, gồm cả phần cây clock chia đều. Hoạt động UART và SPI chỉ thêm 13,8 µW.

Với VCD hoạt động, E_ký_tự = 317,8 µW × 86,8 µs ≈ **27,6 nJ** ở 115 200 baud. Cấu hình đề xuất đo cùng cách được 296,5 µW (−6,7%) và 25,7 nJ.

Cách chạy:

1. Biên dịch `flow_sta_layout/ppa/workload.sv` với netlist `<RUN>/final/nl/<top>.nl.v` và model Sky130 HD. Netlist sau route xếp cổng theo thứ tự khác RTL, nên phải đổi dòng khởi tạo `dut(...)` sang nối theo tên cổng. Nếu giữ nối theo vị trí, Icarus báo lỗi.
2. Trong OpenSTA: đọc `.lib` TT, netlist, SPEF `nom`, SDC, rồi `set_propagated_clock [all_clocks]`.
3. Chạy `read_vcd -scope workload/dut activity.vcd` và `report_power -digits 6`.

Mô phỏng này dùng model chức năng không có SDF, nên chưa tính glitch. Khi so hai phương án, phải dùng cùng corner, SPEF, tần số và kích thích.

## 5. Area

```
A_cell        = Σ diện tích cell (không gồm filler)
Utilization   = A_cell / A_core
Gate count    = A_cell / A_NAND2        A_NAND2 = 3,7536 µm² (nand2_1)
A_FF / FF     = A_sequential / N_FF
```

Wrapper v3.0: Utilization = 11 561,1 / 16 493,3 = 70,1%. Gate count ≈ 3 080 GE. Mỗi FF trung bình 23,8 µm².

| Thành phần | Diện tích (µm²) | Tỷ lệ |
|---|---:|---:|
| Tổ hợp nhiều đầu vào | 6 018,3 | 52,1% |
| Flip-flop | 3 930,0 | 34,0% |
| Buffer sửa timing và slew | 673,1 | 5,8% |
| Clock buffer | 498,0 | 4,3% |
| Tap, inverter, buffer, antenna | 441,7 | 3,8% |

Die của wrapper cố định là một tile 1×1 (161,00 × 111,52 µm). Giảm A_cell không giảm kích thước chip, chỉ tạo thêm chỗ cho đi dây hoặc tính năng.

## 6. Tối ưu PPA

### 6.1. Chỉ số gộp

```
FoM = (P / P₀) × (T_min / T_min₀) × (A / A₀)
```

P đo ở cùng 25 MHz. Chỉ số này coi ba yếu tố quan trọng như nhau. Nếu môn học có trọng số riêng, dùng `(P/P₀)^a × (T/T₀)^b × (A/A₀)^c`. Chỉ xét phương án có WS ≥ 0 ở mọi corner, không vi phạm điện, DRC và LVS sạch, LEC đạt.

### 6.2. Kết quả thử cấu hình

Mọi lượt dùng cùng RTL, SDC và chu kỳ 40 ns. Lượt đối chứng tái lập đúng số của v3.0.

| Thay đổi so với v3.0 | Wrapper: A (µm²) / P (µW) | APB: A (µm²) / P (µW) | Nhận xét |
|---|---:|---:|---|
| Đối chứng | 11 561,1 / 338,0 | 10 221,1 / 305,8 | |
| `AREA 1` | 11 608,6 / 354,6 | 10 336,2 / 305,6 | Loại |
| `AREA 2` | 11 040,6 / 336,2 | 9 885,7 / 307,8 | Giảm diện tích |
| `AREA 3` | 12 816,0 / 353,1 | 11 499,8 / 496,2 | Nhanh hơn nhưng lớn, tốn điện |
| Biên slew repair 10% | 11 508,5 / 337,8 | 10 203,5 / 306,3 | Loại: 43 và 22 vi phạm slew |
| Bỏ buffer đầu vào | 11 513,5 / 337,7 | 9 880,7 / 303,4 | Lợi chủ yếu ở APB |
| **`AREA 2` + clock buffer 4/2** | **10 950,5 / 317,4** | **9 788,1 / 288,8** | **Đề xuất** |
| Như trên + bỏ buffer đầu vào | 10 900,5 / 318,1 | 9 452,8 / 283,7 | Phương án mạnh hơn cho APB |

Clock buffer nhỏ hơn giảm công suất clock của wrapper từ 138,7 xuống 118,6 µW, và của APB từ 98,4 xuống 81,2 µW. `AREA 2` giảm diện tích logic và tình cờ rút ngắn đường tới hạn.

Phương án bỏ buffer đầu vào để mạch ngoài lái trực tiếp các cổng bên trong. Vì vậy báo cáo không chọn nó làm mặc định. Phương án này chưa chạy `make signoff`.

### 6.3. Rủi ro của cấu hình đề xuất

- **Biên slew wrapper rất mỏng:** chân `_0993_/A` còn 0,01 ns so với giới hạn 0,75 ns ở SS/Max RC. Vẫn đạt, nhưng một thay đổi RTL nhỏ có thể gây vi phạm. APB còn 0,12 ns.
- **Biên hold:** +0,038 ns (wrapper) và +0,039 ns (APB), tốt hơn v3.0 một chút.
- **Chưa kiểm tra:** GLS có SDF và 108 test ẩn trên netlist mới. Precheck Tiny Tapeout cục bộ, 20 test công khai (không SDF) và workload loopback đã đạt.
- **Fmax** được quét setup ở corner SS/Max RC. Hold của layout đề xuất chỉ được kiểm ở 40 ns.

### 6.4. Thứ tự nên làm

1. Chạy GLS có SDF cho layout v4.0. Hai khóa ở mục 1 đã nằm trong hai file cấu hình.
2. Muốn giảm công suất thêm, nhắm vào cây clock và số FF. Logic tổ hợp chỉ chiếm 4,9%. Mỗi FF bỏ được tiết kiệm khoảng 24 µm². Mức 1,84 µW/FF là cận trên, vì cây clock không co đều theo số FF: báo cáo v3.0 mục 4.1 cho thấy bỏ 8 FF mà công suất vẫn tăng.
3. Không dùng clock gating: REQ-RTL-01 cấm clock sinh từ logic.
4. Không tăng `pclk` chỉ để có Fmax đẹp. Công suất tăng tỷ lệ với f, còn throughput UART không đổi ở cùng baud.
5. Muốn tăng throughput hệ thống, giảm số lệnh SPI mỗi ký tự hoặc thêm FIFO. Cả hai thay đổi giao diện hoặc đặc tả và làm tăng số FF, nên phải đánh đổi với P và A.

## 7. Điều kiện đo

LibreLane 3.0.14 trong `nix-shell ~/librelane/shell.nix`, OpenSTA, Sky130A `8afc8346a57fe1ab7934ba5a6056ea8b43078e71`. Fmax ở SS 100 °C 1,60 V, Max RC, uncertainty 0,25 ns, derate ±5%. Công suất ở TT 25 °C 1,80 V, nominal RC. Báo cáo nền: [layout v3.0](../layout/BAO_CAO_LAYOUT_v3.0.md).
