# Báo cáo: công thức tính PPA, cách lấy thông số và hướng tối ưu

**Cập nhật 17/12/2026 · RTL v2.0 · Layout v4.0 sau route · Đối chứng v3.0 · Sky130 HD · `pclk` 25 MHz (40 ns)**

## 1. Kết luận

Đổi hai khóa cấu hình LibreLane, không sửa RTL, cải thiện cả ba chỉ số PPA ở cả hai top:

```json
"SYNTH_STRATEGY": "AREA 2",
"CTS_CLK_BUFFERS": ["sky130_fd_sc_hd__clkbuf_4", "sky130_fd_sc_hd__clkbuf_2"]
```

| Chỉ số | Wrapper v3.0 | Wrapper v4.0 | APB v3.0 | APB v4.0 |
|---|---:|---:|---:|---:|
| Fmax, SS/Max RC (MHz) | 69,8 | **81,7** (+17%) | 67,5 | **81,4** (+21%) |
| Công suất TT/nom, 25 MHz (µW) | 338,04 | **317,41** (−6,1%) | 305,79 | **288,77** (−5,6%) |
| Diện tích standard cell (µm²) | 11 561,1 | **10 950,5** (−5,3%) | 10 221,1 | **9 788,1** (−4,2%) |
| FoM = P × T_min × A (tương đối, nhỏ hơn là tốt) | 1,000 | **0,760** | 1,000 | **0,750** |

Cả hai top của [layout v4.0](../layout/BAO_CAO_LAYOUT_v4.0.md) đã đạt `make signoff` ở 25 MHz. Bảng dùng công suất vectorless và kết quả chạy cục bộ có plugin chia gốc clock. GitHub Actions không nạp plugin này (báo cáo v4.0, mục 5.2). Biên slew nhỏ nhất của wrapper giảm từ 101,1 xuống 14,2 ps (mục 6.3).

## 2. Các file chứa thông số

`<RUN>` là `runs/wokwi` với wrapper, hoặc `flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-16_00-01-23` với APB. `<STA>` là `<RUN>/58-openroad-stapostpnr`; số bước có thể đổi theo phiên bản LibreLane.

| Ký hiệu | Ý nghĩa | Lấy ở đâu |
|---|---|---|
| T_clk | Chu kỳ ràng buộc | `CLOCK_PERIOD` trong `src/config.json` (wrapper) hoặc `flow_sta_layout/librelane_apb_uart/config.json` (APB) |
| WS_setup, WS_hold | Slack xấu nhất mọi corner | `<RUN>/final/metrics.json`: `timing__setup__ws`, `timing__hold__ws` |
| WS_r2r | Slack setup xấu nhất reg→reg | `metrics.json`: `timing__setup_r2r__ws` |
| Đường setup theo nhóm | Điểm đầu, điểm cuối, từng cell | `<STA>/max_ss_100C_1v60/max.rpt` |
| P theo nhóm | Clock, Sequential, Combinational, Leakage | `<STA>/nom_tt_025C_1v80/power.rpt` |
| A_cell | Diện tích standard cell, không gồm filler | `metrics.json`: `design__instance__area__stdcell` |
| A_core, A_die | Diện tích core và die | `metrics.json`: `design__core__area`, `design__die__area` |
| Diện tích theo loại | FF, tổ hợp, clock buffer, timing repair | `metrics.json`: `design__instance__area__class:*` |
| N_FF | Số flip-flop | `metrics.json`: `design__instance__count__class:sequential_cell` |
| Vi phạm điện | Slew, cap, fanout | `metrics.json`: `design__max_{slew,cap,fanout}_violation__count` |

`power__total` trong `metrics.json` lấy mức lớn nhất qua các corner, lần lượt là 373,79 và 339,73 µW cho wrapper và APB v4.0. Để so sánh ở TT/nom, lấy dòng `Total` trong `power.rpt` của corner này và nhân với 10⁶ để đổi W sang µW.

Lệnh lấy nhanh, chạy từ thư mục gốc:

```bash
RUN=runs/wokwi
# RUN=flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-16_00-01-23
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

Giữ nguyên netlist, SPEF và uncertainty. Với mỗi nhóm đường, tìm chu kỳ làm setup slack nhỏ nhất của nhóm bằng 0.

```
T_min = max(T_reg→reg, T_input→reg, T_reg→output, T_input→output)
Fmax (MHz) = 1000 / T_min (ns)
```

T_min là giá trị lớn nhất trong các loại đường sau. Flow đặt I/O delay bằng 20% chu kỳ, nên 8 ns ở 40 ns sẽ co lại khi giảm chu kỳ. Mỗi loại đường có công thức riêng:

| Loại đường | T_min | Lý do |
|---|---|---|
| reg→reg | T_clk − WS | Không có I/O delay |
| input→reg, reg→output | T_clk − WS / 0,8 | Một phía I/O chiếm 0,2·T |
| input→output | T_clk − WS / 0,6 | Hai phía I/O chiếm 0,4·T |

WS là slack của đúng loại đường đó ở corner chậm nhất, `max_ss_100C_1v60`.

**Kết quả v4.0 sau route ở T_clk = 40 ns**

Bảng dùng slack nhỏ nhất của từng nhóm trong `max.rpt`. Các phép tính dùng số liệu gốc trước khi làm tròn.

| Nhóm đường | Wrapper WS (ns) | Wrapper T_min (ns) | APB WS (ns) | APB T_min (ns) |
|---|---:|---:|---:|---:|
| reg→reg | 27,764297 | **12,2357** | 28,151199 | 11,8488 |
| input→reg | 26,548851 | 6,8139 | 22,908953 | 11,3638 |
| reg→output | 27,645079 | 5,4437 | 28,716240 | 4,1047 |
| input→output | 21,945045 | 3,4249 | 16,627676 | **12,2872** |

**Wrapper.** Ở 40 ns, đường `ui_in[2]` → `uo_out[2]` có slack nhỏ nhất. Khi giảm chu kỳ 1 ns, slack của đường này chỉ giảm 0,6 ns vì hai phía I/O cùng giảm delay. Slack reg→reg giảm đủ 1 ns và về 0 trước trên đường `_1290_` → `_1229_`. Do đó T_min = 40 − 27,764297 ≈ **12,24 ns**, tương ứng **81,7 MHz**.

**APB.** Top này đưa bus APB trực tiếp ra các cổng, còn wrapper nối bus với `spi2apb` bên trong. Đường đọc tổ hợp `paddr[6]` → `prdata[3]` chỉ có 60% chu kỳ và cần T_min = 40 − 16,627676 / 0,6 ≈ **12,29 ns**, tương ứng **81,4 MHz**. Giá trị này lớn hơn mức 11,85 ns của reg→reg. Ở APB v3.0, nhóm giới hạn là input→reg với T_min 14,81 ns.

Nếu mạch ngoài cần **8 ns cố định mỗi phía**, mọi nhóm đều dùng T_min = T_clk − WS. Khi đó wrapper v4.0 cần 18,05 ns (55,4 MHz) và APB v4.0 cần 23,37 ns (42,8 MHz).

### 3.2. Hai mức Fmax cần phân biệt

1. **Fmax của một layout có sẵn:** giữ netlist và SPEF, giảm chu kỳ trong SDC, chạy lại STA đến khi WS = 0.
2. **Fmax của thiết kế:** giảm `CLOCK_PERIOD`, chạy lại toàn bộ flow để công cụ tối ưu cho tốc độ, rồi áp dụng cách 1 cho layout mới.

Kết quả quét với cấu hình v4.0, đo ngày 17/12/2026 (công suất vectorless TT/nom tại chính tần số đặt). Lượt 40 ns tái lập đúng số của layout v4.0.

| Top | `CLOCK_PERIOD` (ns) | WS setup (ns) | Diện tích (µm²) | Công suất (µW) | Fmax của layout đó |
|---|---:|---:|---:|---:|---:|
| Wrapper | 40 | +21,945 | 10 950,5 | 317,4 | 81,7 MHz |
| Wrapper | 20 | +7,779 | 10 950,5 | 636,2 | 81,8 MHz |
| Wrapper | 14 | +1,550 | 10 956,8 | 907,0 | 80,3 MHz |
| Wrapper | 10 | −0,355 | 10 985,5 | 1 270,2 | **96,6 MHz** |
| APB | 40 | +16,628 | 9 788,1 | 288,8 | 81,4 MHz |
| APB | 20 | +4,628 | 9 788,1 | 577,5 | 81,4 MHz |
| APB | 14 | +1,028 | 9 788,1 | 825,0 | 81,4 MHz |
| APB | 10 | −0,271 | 9 841,9 | 1 154,4 | **95,7 MHz** |

Cả hai top đạt setup và hold ở 14 ns (71,4 MHz). Ở 10 ns, cả hai đều trượt setup. Layout 10 ns có Fmax khoảng 96 MHz với diện tích tăng dưới 1% so với 40 ns. Với cấu hình v3.0, layout 10 ns đạt 98,2 MHz (wrapper) và 96,5 MHz (APB). Vì vậy v4.0 có Fmax cao hơn v3.0 ở layout 40 ns, nhưng thấp hơn một chút khi ép flow chạy ở 10 ns.

Đặc tả cố định `pclk` ở 25 MHz và ghi pad Tiny Tapeout chỉ cho khoảng 66 MHz. Bảng BAUD cũng phải tính lại nếu đổi tần số.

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

Công suất vectorless v4.0 tại TT/nom, 25 MHz. Cột tổng đã bao gồm leakage (wrapper 0,0089 µW, APB 0,0126 µW).

| Top | Nhóm | Internal (µW) | Switching (µW) | Tổng (µW) | Tỷ lệ |
|---|---|---:|---:|---:|---:|
| Wrapper | Sequential (165 FF) | 173,04 | 9,47 | 182,51 | 57,5% |
| Wrapper | Clock | 54,01 | 64,59 | 118,61 | 37,4% |
| Wrapper | Combinational | 10,55 | 5,74 | 16,29 | 5,1% |
| Wrapper | **Tổng** | 237,60 | 79,80 | **317,41** | 100% |
| APB | Sequential (126 FF) | 132,50 | 6,64 | 139,14 | 48,2% |
| APB | Clock | 36,17 | 44,97 | 81,15 | 28,1% |
| APB | Combinational | 34,43 | 34,04 | 68,48 | 23,7% |
| APB | **Tổng** | 203,10 | 85,65 | **288,77** | 100% |

Với wrapper, C_clk ≈ 64,59 µW / (1,8² × 25 MHz) ≈ 0,80 pF. Năng lượng mỗi chu kỳ là 317,41 µW / 25 MHz ≈ 12,70 pJ với wrapper và 11,55 pJ với APB.

### 4.2. Vectorless và VCD

Activity mặc định chỉ là giả định. Để có số gần thực tế hơn, mô phỏng netlist sau route, ghi VCD rồi nạp vào OpenSTA:

| Wrapper ở TT/nom, 25 MHz | v3.0 (µW) | v4.0 (µW) |
|---|---:|---:|
| Vectorless | 338,04 | 317,41 |
| VCD của `flow_sta_layout/ppa/workload.sv` (SPI và loopback 4 byte) | 317,84 | **296,53** |
| VCD khi nhàn rỗi, chỉ có clock chạy | 304,02 | **283,96** |

Ở v4.0, 95,8% công suất vẫn tiêu thụ khi chip không làm gì. Phần này là cây clock và FF. Hoạt động UART và SPI chỉ thêm 12,6 µW.

Cùng workload, công suất wrapper giảm 6,7%. Với 8N1 ở 115 200 baud, năng lượng ước tính trong một khung UART là 296,53 µW × 86,8 µs ≈ **25,74 nJ** (v3.0 khoảng 27,59 nJ). Phép tính này chưa tính thời gian truyền lệnh SPI. APB chưa có kết quả VCD.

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

| Chỉ số v4.0 | Wrapper | APB |
|---|---:|---:|
| A_cell (µm²) | 10 950,5 | 9 788,1 |
| A_core (µm²) | 16 493,3 | 20 299,5 |
| Utilization | 66,39% | 48,22% |
| Gate count (GE) | 2 917 | 2 608 |
| Diện tích trung bình mỗi FF (µm²) | 23,8 | 23,9 |

| Thành phần | Wrapper (µm²) | APB (µm²) |
|---|---:|---:|
| Tổ hợp nhiều đầu vào | 5 571,6 | 5 154,9 |
| Flip-flop | 3 930,0 | 3 015,4 |
| Buffer sửa timing và slew | 643,1 | 883,3 |
| Clock buffer | 375,4 | 237,7 |
| Tap, inverter, buffer, antenna | 430,4 | 496,7 |

Die của wrapper cố định là một tile 1×1 (161,00 × 111,52 µm). Giảm A_cell không giảm kích thước chip, chỉ tạo thêm chỗ cho đi dây hoặc tính năng.

## 6. Tối ưu PPA

### 6.1. Chỉ số gộp

```
FoM = (P / P₀) × (T_min / T_min₀) × (A / A₀)
```

Mỗi top dùng v3.0 của chính nó làm mốc. Với công suất vectorless TT/nom ở 25 MHz, ta có

- Wrapper ≈ (317,41 / 338,04) × (12,2357 / 14,3151) × (10 950,5 / 11 561,1) ≈ **0,760**.
- APB ≈ (288,77 / 305,79) × (12,2872 / 14,81) × (9 788,1 / 10 221,1) ≈ **0,750**.

Chỉ số này coi ba yếu tố quan trọng như nhau. Nếu môn học có trọng số riêng, dùng `(P/P₀)^a × (T/T₀)^b × (A/A₀)^c`. Chỉ xét phương án có WS ≥ 0 ở mọi corner, không vi phạm điện, DRC và LVS sạch, LEC đạt.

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
| **`AREA 2` + clock buffer 4/2** | **10 950,5 / 317,4** | **9 788,1 / 288,8** | **v4.0** |
| Như trên + bỏ buffer đầu vào | 10 900,5 / 318,1 | 9 452,8 / 283,7 | Phương án mạnh hơn cho APB |

Clock buffer nhỏ hơn giảm công suất clock của wrapper từ 138,7 xuống 118,6 µW, và của APB từ 98,4 xuống 81,2 µW. `AREA 2` giảm diện tích logic và tình cờ rút ngắn đường tới hạn.

Phương án bỏ buffer đầu vào để mạch ngoài lái trực tiếp các cổng bên trong. Vì vậy báo cáo không chọn nó làm mặc định. Phương án này chưa chạy `make signoff`.

### 6.3. Rủi ro của layout v4.0

- **Biên slew wrapper rất mỏng:** chân `_0993_/A` còn 14,2 ps so với giới hạn 0,75 ns ở SS/Max RC. Vẫn đạt, nhưng một thay đổi RTL nhỏ có thể gây vi phạm. APB còn 115,7 ps.
- **Biên hold:** +0,0380 ns (wrapper) và +0,0389 ns (APB), tốt hơn v3.0 một chút.
- **Chưa kiểm tra:** GLS có SDF và 108 test ẩn trên netlist mới. Precheck Tiny Tapeout cục bộ, 20 test công khai (không SDF) và workload loopback đã đạt.
- **Fmax** được quét setup ở corner SS/Max RC. Hold của layout v4.0 chỉ được kiểm ở 40 ns.

### 6.4. Thứ tự nên làm

1. Chạy GLS có SDF cho layout v4.0. Hai khóa ở mục 1 đã nằm trong hai file cấu hình.
2. Với wrapper v4.0, cây clock và nhóm sequential chiếm tổng cộng 94,9% công suất vectorless. Ưu tiên đánh giá hai nhóm này. Mỗi FF chiếm trung bình 23,8 µm². Cần đo lại công suất sau khi thay đổi số FF vì tải và cấu trúc cây clock cũng thay đổi.
3. Không dùng clock gating: REQ-RTL-01 cấm clock sinh từ logic.
4. Không tăng `pclk` chỉ để có Fmax đẹp. Công suất tăng tỷ lệ với f, còn throughput UART không đổi ở cùng baud.
5. Muốn tăng throughput hệ thống, giảm số lệnh SPI mỗi ký tự hoặc thêm FIFO. Cả hai thay đổi giao diện hoặc đặc tả và làm tăng số FF, nên phải đánh đổi với P và A.

## 7. Điều kiện đo

LibreLane 3.0.14 trong `nix-shell ~/librelane/shell.nix`, OpenSTA, Sky130A `8afc8346a57fe1ab7934ba5a6056ea8b43078e71`. Fmax ở SS 100 °C 1,60 V, Max RC, uncertainty 0,25 ns, derate ±5%. Công suất ở TT 25 °C 1,80 V, nominal RC. Báo cáo nền: [layout v3.0](../layout/BAO_CAO_LAYOUT_v3.0.md).
