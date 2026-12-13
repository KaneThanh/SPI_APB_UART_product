# Báo cáo kết quả sau layout: `tt_um_hust_apb_uart`

Ngày chạy: 2026-11-29 (harden lần đầu), 2026-11-30 (sign-off), 2026-12-03 (harden lại trên commit `5c1eef3`; mọi số liệu trong báo cáo khớp với lần chạy này). Người lập: Lương Xuân Thanh. Tài liệu để trao đổi với thầy và các anh chị khoá trên.

**Kết luận.** LibreLane chạy hết flow trên template Tiny Tapeout, tile 1×1. Các tiêu chí bắt buộc về layout đều đạt:

- setup WS +21.998 ns ở corner xấu nhất (ss),
- hold WS +0.112 ns (ff),
- Magic DRC = 0,
- LVS khớp,
- antenna = 0,
- LEC giữa RTL và netlist sau layout tương đương.

Còn ba việc mở: 179 vi phạm max slew và 1 vi phạm max fanout, chỉ ở corner ss; số liệu KLayout DRC chưa có; GLS và GitHub Actions chưa chạy. Mục 6 liệt kê các câu hỏi cần thầy và các anh chị góp ý. **Chưa sửa gì** trong báo cáo này.

## 1. Đối chiếu checklist G7–G9

| Cổng | Tiêu chí | Kết quả | Trạng thái |
|---|---|---|---|
| G7 | LibreLane hết flow trên template TT, tile 1×1 | `make harden` exit 0, `info.yaml: tiles "1x1"` | Đạt |
| G7 | WS setup, hold sau route ≥ 0 | setup +21.998 ns, hold +0.112 ns, TNS = 0 ở cả 9 corner | Đạt |
| G8 | GLS có SDF ở tt, ss, ff đạt 20 test công khai | chưa chạy | Chưa làm |
| G9 | DRC Magic = 0 | 0 | Đạt |
| G9 | DRC KLayout = 0 | flow không chạy (`RUN_KLAYOUT_DRC: 0` theo template); precheck TT sẽ chạy | Chưa có số |
| G9 | LVS khớp, antenna = 0 | LVS 0 lỗi (thiết bị, net, chân); antenna 0 net, 0 chân | Đạt |
| G9 | GitHub Actions của repo TT xanh | chưa push cấu trúc mới | Chưa làm |
| G9 | Báo cáo đủ 10 mục phần E | chưa làm | Chưa làm |

## 2. Timing sau route

Số liệu lấy từ STA của LibreLane có SPEF, ở 9 corner (3 process × 3 RC). STA của nhóm (`make sta_post`, file `sta/sta_post.tcl` với `constraints/tt_wrapper.sdc`) chạy lại 3 corner chính và ra cùng số: ss/max 21.998 / 0.830, tt/nom 22.872 / 0.310, ff/min 23.191 / 0.112 ns. Clock 40 ns (25 MHz), uncertainty 0.25 ns, input/output delay 8 ns.

| Corner | Setup WS (ns) | Hold WS (ns) |
|---|---|---|
| max_ss_100C_1v60 | **21.998** (xấu nhất) | 0.830 |
| nom_ss_100C_1v60 | 22.042 | 0.822 |
| min_ss_100C_1v60 | 22.084 | 0.817 |
| max_tt_025C_1v80 | 22.847 | 0.315 |
| nom_tt_025C_1v80 | 22.872 | 0.310 |
| min_tt_025C_1v80 | 22.896 | 0.306 |
| max_ff_n40C_1v95 | 23.156 | 0.114 |
| nom_ff_n40C_1v95 | 23.174 | 0.113 |
| min_ff_n40C_1v95 | 23.191 | **0.112** (xấu nhất) |

Ghi chú:
- **Đường critical (setup, ss):** `ui_in[2]` (`spi_cs_n`) → `input4` → `_0830_` (and2b) → `_1542_` (buf) → `uo_out[2]` (`spi_miso`). Đây là đường tổ hợp vào-ra do `spi_miso = miso_q & ~spi_cs_n` trong `spi2apb.v`. Arrival 9.752 ns, trong đó 8 ns là input delay. Bên trong design không có đường reg→reg nào gần tới hạn.
- **Recovery/removal của reset bất đồng bộ:** không có vi phạm (`recrem.rpt`: "No paths found" với `-violators`).
- **Clock skew xấu nhất:** setup 0.278 ns, hold −0.333 ns. Riêng corner max_ss là 0.328 / −0.473 ns.

## 3. Diện tích, cell và công suất

| Hạng mục | Giá trị |
|---|---|
| Die | 161.00 × 111.52 µm (tile 1×1) |
| Diện tích core | 16 493.3 µm² |
| Diện tích cell, không tính fill | 14 117.3 µm² |
| Utilization | **85.6 %** |
| Số instance (gồm fill, tap) / cell logic | 2 213 / 1 384 |
| Dây route / via | 37 590 µm / 9 248 |
| Công suất tổng, nom_tt_025C_1v80 | 0.536 mW (internal 0.416, switching 0.120, leakage 0.000008); các corner khác ở bảng công suất bên dưới |
| IR drop xấu nhất | 0.049 mV |

| Loại cell | Số lượng | Diện tích (µm²) |
|---|---|---|
| Logic tổ hợp | 667 | 6 194.7 |
| Flip-flop | 181 | 4 270.4 |
| Fill | 829 | 2 376.0 |
| Buffer sửa timing (gồm 149 buffer hold) | 214 | 2 083.3 |
| Buffer clock (CTS) | 64 | 1 158.6 |
| Tap | 225 | 281.5 |
| Inverter / buffer / antenna diode | 23 / 7 / 3 | 86.3 / 35.0 / 7.5 |

Công suất theo corner (mW), từ `report_power` của bước `55-openroad-stapostpnr`, có SPEF sau route:

| Corner | Internal | Switching | Leakage | Tổng |
|---|---|---|---|---|
| max_ss_100C_1v60 | 0.331 | 0.097 | 0.008774 | 0.437 |
| nom_ss_100C_1v60 | 0.331 | 0.093 | 0.008774 | 0.433 |
| min_ss_100C_1v60 | 0.331 | 0.089 | 0.008774 | 0.428 |
| max_tt_025C_1v80 | 0.416 | 0.126 | 0.000008 | 0.542 |
| **nom_tt_025C_1v80** | 0.416 | 0.120 | 0.000008 | **0.536** (điển hình) |
| min_tt_025C_1v80 | 0.416 | 0.114 | 0.000008 | 0.530 |
| max_ff_n40C_1v95 | 0.479 | 0.150 | 0.000020 | **0.629** (lớn nhất) |
| nom_ff_n40C_1v95 | 0.479 | 0.143 | 0.000020 | 0.622 |
| min_ff_n40C_1v95 | 0.479 | 0.136 | 0.000020 | 0.615 |

Ghi chú:
- `power__total` = 0.629 mW trong `metrics.json` là giá trị lớn nhất trong 9 corner (max_ff), không phải giá trị ở tt.
- Activity là mặc định của OpenSTA (vectorless, không đọc VCD/SAIF), nên đây là số ước lượng, không phải công suất khi chạy test thật.
- Ở nom_tt: clock 53.0 %, flip-flop 37.8 %, tổ hợp 9.2 %.
- Leakage lớn nhất ở ss (100 °C), nhưng vẫn nhỏ hơn 2 % tổng công suất.

## 4. Kiểm tra vật lý và tương đương

| Kiểm tra | Kết quả |
|---|---|
| Route DRC (OpenROAD) | 0 |
| Magic DRC | 0 |
| KLayout DRC | chưa chạy (xem mục 5.3) |
| LVS (Netgen) | 0 lỗi: thiết bị, net và chân đều khớp |
| Antenna | 0 net, 0 chân vi phạm (3 diode được chèn) |
| Max cap | 0 vi phạm |
| LEC RTL ↔ netlist sau layout (eqy) | `LEC PASS`, 70 partition chứng minh, `eqy rc=0` |

## 5. Vấn đề cần lưu ý

### 5.1 Max slew: 179 vi phạm, chỉ ở corner ss

| Corner | max | nom | min |
|---|---|---|---|
| ss_100C_1v60 | 179 | 139 | 121 |
| tt_025C_1v80 | 0 | 0 | 0 |
| ff_n40C_1v95 | 0 | 0 | 0 |

- Giới hạn bị vi phạm là `MAX_TRANSITION_CONSTRAINT = 0.75 ns` do LibreLane đặt. Slew xấu nhất là 1.05 ns (slack −0.30 ns), tại các chân `B1/C` của cụm `_1096_`…`_1128_`, được kéo bởi net `_0531_` qua `fanout9`. `fanout9` là cell `clkdlybuf4s25_1`, một buffer delay yếu.
- Nguyên nhân: resizer chỉ sửa slew ở `DEFAULT_CORNER = nom_tt_025C_1v80`, với độ dư `DESIGN_REPAIR_MAX_SLEW_PCT = 20 %`, tức mục tiêu 0.6 ns ở tt. Ở ss, cell chậm hơn khoảng 1.75 lần nên slew vượt 0.75 ns.
- Mức độ: thư viện `sky130_fd_sc_hd__ss_100C_1v60.lib` có `max_transition = 1.5 ns`, nên 1.05 ns vẫn nằm trong vùng đã đo đặc tính. Timing ở trên đã tính với slew thật này và còn dư 22 ns. Spec và precheck của TT đều không xét slew. Tuy vậy, bước 6 trong `flow_sta_layout/README.md` yêu cầu `drv.rpt` rỗng, và `make metrics` đang báo FAIL ở mục này.
- Hướng sửa (chưa làm):
  1. Thêm `DESIGN_REPAIR_MAX_SLEW_PCT` / `GRT_DESIGN_REPAIR_MAX_SLEW_PCT` khoảng 50 vào `src/config.json` rồi harden lại.
  2. Hoặc tìm tín hiệu RTL ứng với `_0531_` và giảm fanout của nó.

### 5.2 Max fanout: 1 vi phạm ở gốc cây clock

`clkbuf_0_clk/X` có fanout 16, vượt giới hạn `MAX_FANOUT_CONSTRAINT = 10`. Đây là buffer gốc mà CTS tự dựng. Skew và timing của clock vẫn đạt (mục 2).

### 5.3 KLayout DRC chưa có số liệu

Template TT đặt `RUN_KLAYOUT_DRC: 0` để tiết kiệm thời gian, và ghi chú không sửa phần này. Precheck của TT (`tt/precheck/precheck.py`) chạy `KLayout FEOL`, `KLayout BEOL` và `KLayout offgrid` cho sky130. Job `precheck` trong `.github/workflows/gds.yaml` cũng chạy các bước này, nên khi Actions xanh sẽ có số KLayout DRC = 0. Có thể chạy precheck ở máy trước khi push.

### 5.4 Placement đã chạm trần mật độ

LibreLane cảnh báo `GPL-0302: Target density 0.6000 is too low for the available free area` và tự nâng lên 0.77. Nghĩa là giá trị `PL_TARGET_DENSITY_PCT: 60` trong config không còn tác dụng. Utilization 85.6 % khá cao, nên resizer ít chỗ chèn buffer, và nếu thêm logic thì khó route.

### 5.5 Các cảnh báo khác, không ảnh hưởng kết quả

- `RSZ-0020: found 2 floating nets`: đó là `VGND` và `VPWR`, trước khi tạo lưới nguồn. LVS vẫn khớp.
- `PNR_SDC_FILE` / `SIGNOFF_SDC_FILE` không khai báo, nên LibreLane dùng `base.sdc` mặc định. Ràng buộc giống `constraints/tt_wrapper.sdc`, và STA của nhóm ra cùng số.
- `DRT-0349` (LEF58_ENCLOSURE), `VSRC_LOC_FILES` của IR drop, và checker dây dài bị bỏ qua: đều là cảnh báo chung của TT/sky130.

### 5.6 Trạng thái mã nguồn của run

Lần harden ngày 2026-12-03 chạy trên commit `5c1eef3` (`runs/wokwi/final/commit_id.json`), đã gồm phần đổi cấu trúc sang template TT (`rtl/` → `src/`). RTL không đổi so với `2fb7215`, chỉ đổi đường dẫn. `src/` cũng không đổi từ `5c1eef3` tới `3ac9584`, nên run trên GitHub sẽ khớp với báo cáo này.

## 6. Câu hỏi cho thầy và các anh chị

1. Vi phạm slew ở corner ss (slew 1.05 ns, dưới 1.5 ns của thư viện) có cần sửa để sign-off không, hay chỉ cần giải thích trong báo cáo?
2. Nếu sửa, nên tăng `DESIGN_REPAIR_MAX_SLEW_PCT` trong config hay giảm fanout từ RTL? "LibreLane cấu hình chung" của ban chấm có cho phép thêm khóa này không?
3. Fanout 16 ở `clkbuf_0_clk` có cần xử lý, hay chấp nhận như kết quả của CTS?
4. KLayout DRC: lấy kết quả từ precheck TT (Actions) có được tính cho mục "DRC KLayout = 0" không?
5. Utilization 85.6 % trên tile 1×1 có đáng lo không, khi sau này thêm DFT (scan)?

## 7. Cách tái lập

```bash
nix-shell ~/librelane/shell.nix
export PDK_ROOT=$HOME/.ciel
cd flow_sta_layout
make harden      # LibreLane qua tt_tool, kết quả ở ../runs/wokwi/final/
make signoff     # sta_post + lec_pnr + metrics
```

| Thành phần | Phiên bản / đường dẫn |
|---|---|
| LibreLane | 3.0.14 (nix-shell) |
| PDK | sky130A, ciel `8afc8346a57fe1ab7934ba5a6056ea8b4307` |
| tt-support-tools | `main` @ `76fd03a5` |
| Config | `src/config.json` |
| Số liệu gốc | `runs/wokwi/final/metrics.json`, `flow_sta_layout/out/tt_um_hust_apb_uart/{sta/post_*,lec/pnr,metrics.md}` |
