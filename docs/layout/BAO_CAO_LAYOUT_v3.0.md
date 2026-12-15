# Báo cáo layout v3.0 — Tối ưu PPA bằng cây clock, biên hold và loại cell yếu

**Kết quả ngày 14/12/2026 · RTL v2.0 (không đổi) · Layout v3.0**

Cả hai top đạt `make signoff` ở 25 MHz và đã xuất GDS. Layout v3.0 dùng đúng RTL của v2.0, chỉ thay cấu hình LibreLane. Vì vậy hành vi theo đặc tả và toàn bộ kết quả kiểm chứng RTL của v2.0 vẫn giữ nguyên. LEC sau route chứng minh netlist tương đương RTL ở cả hai top.

So với v2.3, wrapper Tiny Tapeout giảm **31,20% công suất ước tính** và **13,56% diện tích standard cell**. So với lượt chạy lại v1.0, mức giảm lần lượt là **36,92%** và **18,11%**. Top APB giảm 4,82% công suất và 6,58% diện tích. Setup và hold có slack dương ở cả chín tổ hợp PVT và RC. Không còn vi phạm slew, fanout hay điện dung.

| Chỉ tiêu sau route | Wrapper v2.3 | **Wrapper v3.0** | APB v2.3 | **APB v3.0** |
|---|---:|---:|---:|---:|
| Diện tích standard cell (µm²) | 13 375,3 | **11 561,1** (−13,56%) | 10 940,5 | **10 221,1** (−6,58%) |
| Công suất ước tính TT/nom (mW) | 0,49132 | **0,33804** (−31,20%) | 0,32126 | **0,30579** (−4,82%) |
| Trong đó: clock (µW) | 280,37 | **138,67** (−50,5%) | 111,53 | **98,40** (−11,8%) |
| Setup slack thấp nhất (ns) | +22,2115 | +21,9636 | +16,5056 | +15,2438 |
| Hold slack thấp nhất (ns) | +0,1095 | +0,0300 | +0,1118 | +0,0374 |
| Biên slew còn lại tại SS/Max RC (ps) | 38,8 | **101,1** | 96,6 | **148,5** |
| Vi phạm slew / fanout / cap | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 |
| `make signoff` | PASS | **PASS** | PASS | **PASS** |

## 1. Phạm vi và điều kiện đo

RTL trong `src/` giữ nguyên bản v2.0 mô tả trong [báo cáo layout v2.0](BAO_CAO_LAYOUT_v2.0.md). Chỉ ba file thay đổi: [src/config.json](../../src/config.json), [librelane_apb_uart/config.json](../../flow_sta_layout/librelane_apb_uart/config.json) và giá trị mặc định `SELECTIVE_UPSIZING` trong [Makefile](../../flow_sta_layout/Makefile).

Môi trường giống v2.3: `nix-shell ~/librelane/shell.nix`, LibreLane 3.0.14, OpenROAD 2026-02-17, Yosys 0.62, OpenSTA 2.7.0, Sky130A `8afc8346a57fe1ab7934ba5a6056ea8b43078e71`, thư viện `sky130_fd_sc_hd`. SDC không đổi: chu kỳ 40 ns, uncertainty 0,25 ns, input và output delay 8 ns, max transition 0,75 ns, max capacitance 0,2 pF, max fanout 10. SS là 100 °C, 1,60 V. TT là 25 °C, 1,80 V. FF là −40 °C, 1,95 V.

Diện tích lấy từ `design__instance__area__stdcell`, không gồm filler. Công suất là dòng Total trong `*-openroad-stapostpnr/nom_tt_025C_1v80/power.rpt`, dùng SPEF nominal và activity mặc định của OpenSTA. Đây là ước tính vectorless, giống cách đo của báo cáo v2.0.

## 2. Chẩn đoán v2.3: công suất và diện tích nằm ở đâu

### 2.1. Clock và flip-flop chiếm 94% công suất

| Nhóm công suất wrapper v2.3 | µW | Tỷ lệ |
|---|---:|---:|
| Clock (buffer cây clock và dây clock) | 280,37 | 57,1% |
| Sequential (165 FF) | 179,56 | 36,5% |
| Combinational | 31,39 | 6,4% |

Mọi thay đổi logic tổ hợp trong RTL chỉ tác động tới phần 6,4%. Công suất clock thì phụ thuộc chủ yếu vào số lượng và kích thước buffer trong cây clock. Đây là phần lớn nhất và nằm hoàn toàn ở bước layout.

### 2.2. Cây clock của wrapper dùng buffer quá lớn

TritonCTS dựng H-tree 5 tầng cho 165 sink. Tiêu chí dừng là mỗi vùng có tối đa 10 sink, theo `max_fanout 10` của SDC. Tầng 4 còn 11 sink mỗi vùng nên công cụ thêm tầng 5 với 32 buffer lá. Mỗi lá chỉ lái 5–6 FF.

Trong netlist v2.3, cả 32 buffer lá đều là `clkbuf_16`. Đây là cùng loại với `CTS_ROOT_BUFFER` mặc định. Thêm root và hai buffer chia nhánh, wrapper có 35 `clkbuf_16`. `clkbuf_16` có điện dung vào và công suất nội lớn, trong khi tải thực tế chỉ vài chân CLK. Đây là nguồn chính của 280 µW công suất clock.

Top APB có 126 FF nên cây chỉ có 4 tầng. Lá của APB đã là `clkbuf_8`, và chỉ root cùng hai buffer chia nhánh là `clkbuf_16`. Vì vậy mức giảm của APB nhỏ hơn wrapper.

### 2.3. 132 cell trễ để sửa hold

Sau CTS, bước `ResizerTimingPostCTS` chèn **132 `dlygate4sd3_1`** vào wrapper. Cộng với các `clkdlybuf4s25_1`, netlist cuối có 150 cell trễ, khoảng 1 300 µm², tức gần 10% diện tích cell. Hai nguyên nhân cộng dồn:

- SDC đặt `set_clock_uncertainty 0.25` không phân biệt setup và hold. Mọi đường FF→FF ngắn như thanh ghi dịch SPI, chuỗi đồng bộ hay `settle_q` đều phải trễ thêm ít nhất 0,25 ns.
- LibreLane còn yêu cầu thêm biên hold `PL_RESIZER_HOLD_SLACK_MARGIN = 0.1` ns và `GRT_RESIZER_HOLD_SLACK_MARGIN = 0.05` ns *ngoài* uncertainty đó.

Kết quả là hold slack cuối của v2.3 (+0,1095 ns) gần như đúng bằng biên 0,1 ns. Phần trễ này là biên an toàn chồng lên biên an toàn, không phải yêu cầu của đặc tả.

### 2.4. Vi phạm slew đến từ vài driver yếu

Lần chạy tái lập không có ECO cho ra 29 chân vi phạm slew. Toàn bộ thuộc bốn driver: `fanout15`, `fanout20`, `fanout38` (`buf_1`) và `_0977_` (`a2111oi_1`). v2.3 xử lý bằng [selective_upsizing.tcl](../../flow_sta_layout/selective_upsizing.tcl), đổi master theo tên instance. Cách này phụ thuộc vào tên do công cụ đặt và sẽ hỏng khi netlist thay đổi.

## 3. Các phương pháp tối ưu đã áp dụng

### 3.1. Thu nhỏ buffer của cây clock: `CTS_ROOT_BUFFER = clkbuf_2`

**Lý do.** Mục 2.2 cho thấy buffer lá trong cây 5 tầng của wrapper lấy theo loại root buffer. Ở 25 MHz, mỗi lá chỉ lái 5–6 FF, và setup slack còn khoảng 22 ns. Không cần khả năng lái của `clkbuf_16`.

**Thay đổi.** Đặt `CTS_ROOT_BUFFER` thành `sky130_fd_sc_hd__clkbuf_2`. Danh sách `CTS_CLK_BUFFERS` giữ nguyên (`clkbuf_8`, `clkbuf_4`, `clkbuf_2`). Plugin chia gốc clock vẫn chạy. Gốc mới lái hai buffer nhánh, và mỗi nhánh lái 8 buffer tầng giữa.

**Kết quả.** Wrapper v3.0 không còn `clkbuf_16` nào: 32 lá, root và hai nhánh đều là `clkbuf_2`. Công suất clock giảm từ 280,37 xuống 138,67 µW. Độ trễ chèn clock tăng từ khoảng 1,24 lên 1,72 ns. Skew setup tại SS/Max RC, đo cùng phương pháp `report_clock_skew -setup`, tăng từ 0,352 lên 0,409 ns. Với setup slack khoảng 22 ns, mức tăng này không đáng kể. Ở APB, ba `clkbuf_16` được thay bằng `clkbuf_2`.

Đã thử ba mức root buffer trên wrapper. Run x5 chưa loại `clkbuf_1`, nên chỉ so sánh trực tiếp được x10 với x11:

| Root buffer | Công suất (mW) | Clock (µW) | Diện tích (µm²) |
|---|---:|---:|---:|
| `clkbuf_8` (run x5) | 0,3999 | 197,5 | 11 976,5 |
| `clkbuf_4` (run x10) | 0,3564 | 156,4 | 11 668,7 |
| `clkbuf_2` (run x11, chọn) | 0,3380 | 138,7 | 11 561,1 |

### 3.2. Bỏ biên hold chồng lên uncertainty

**Lý do.** SDC đã giữ 0,25 ns uncertainty cho hold. Biên 0,1 ns của resizer không do đặc tả hay SDC yêu cầu. Nó buộc công cụ chèn thêm khoảng 110 cell trễ. Tiêu chí G6/G7 chỉ yêu cầu hold slack ≥ 0 ở mọi corner.

**Thay đổi.** `PL_RESIZER_HOLD_SLACK_MARGIN` từ 0,1 xuống 0,03 ns. `GRT_RESIZER_HOLD_SLACK_MARGIN` từ 0,05 xuống 0,02 ns. SDC, kể cả uncertainty 0,25 ns, giữ nguyên.

**Kết quả.** Số cell trễ chèn sau CTS ở wrapper giảm từ 132 xuống 22. Diện tích instance sau bước này (gồm cả tap cell) giảm từ 13 736,9 xuống 11 951,5 µm². Hold slack thấp nhất là +0,0300 ns tại FF/min, vẫn dương ở cả chín corner. Run x12 giữ biên cũ nhưng áp các thay đổi khác. Kết quả của x12 cho thấy riêng biên hold đóng góp khoảng 1 080 µm² và 12 µW.

### 3.3. Loại cell yếu khỏi PnR thay cho ECO theo tên

**Lý do.** Mục 2.4 cho thấy mọi vi phạm slew đến từ `buf_1` và `a2111oi_1` lái 7–10 tải. Loại các cell này khỏi tập resizer được dùng sẽ xử lý tận gốc, không phụ thuộc tên instance.

**Thay đổi.** `EXTRA_EXCLUDED_CELLS` gồm `sky130_fd_sc_hd__buf_1`, `sky130_fd_sc_hd__clkbuf_1` và `sky130_fd_sc_hd__a2111oi_1`. Phải loại cả `clkbuf_1`. Ở run x5 và x6, nếu chỉ loại `buf_1`, resizer dùng `clkbuf_1` thay thế cho `fanout38` và vẫn còn 11–19 chân vi phạm. `SELECTIVE_UPSIZING` trong Makefile đổi mặc định thành 0. [selective_upsizing.tcl](../../flow_sta_layout/selective_upsizing.tcl) được giữ để tái lập v2.3.

**Kết quả.** 0 vi phạm slew, fanout và điện dung ở mọi corner mà không cần ECO. Biên slew nhỏ nhất tại SS/Max RC tăng từ 38,8 lên 101,1 ps ở wrapper (chân `fanout19/A`) và từ 96,6 lên 148,5 ps ở APB (chân `_0736_/B`).

### 3.4. Tham số clustering

Cấu hình v3.0 đặt `CTS_SINK_CLUSTERING_SIZE = 10` và `CTS_SINK_CLUSTERING_MAX_DIAMETER = 80`. Run x4 tắt hẳn clustering và cho kết quả giống hệt x2. Vì vậy hai tham số này **không ảnh hưởng** tới kết quả. Chúng được giữ chỉ để cấu hình khớp với run đã đo.

## 4. Các phép thử và phương án bị loại

Mọi run dưới đây dùng wrapper, cùng RTL v2.0 và cùng môi trường. Các run được chạy trong thư mục tạm với `--run-tag` riêng, sau đó chỉ cấu hình được chọn mới chạy lại trong `runs/wokwi`. Run x0 tái lập đúng v2.2 (13 366,6 µm², 0,4915 mW, 29 chân slew), xác nhận cách đo nhất quán với các báo cáo trước. Cột “Trễ hold” đếm `dlygate4sd3_1` và `clkdlybuf4s25_1` trong netlist cuối.

| Run | Thay đổi | Diện tích (µm²) | Công suất (mW) | Trễ hold | Hold WS (ns) | Chân slew |
|---|---|---:|---:|---:|---:|---:|
| x0 | v2.2 tái lập, không ECO | 13 366,6 | 0,4915 | 150 | 0,1085 | 29 |
| x1 | Root `clkbuf_8` | 12 983,7 | 0,4087 | 151 | 0,1084 | 29 |
| x2 | x1 + clustering 10/80 + biên hold 0,03/0,02 | 11 950,2 | 0,3983 | 48 | 0,0362 | 29 |
| x4 | Như x2 nhưng tắt clustering | 11 950,2 | 0,3983 | 48 | 0,0362 | 29 |
| x5 | x2 + loại `buf_1`, `a2111oi_1` | 11 976,5 | 0,3999 | 31 | 0,0391 | 19 |
| x6 | x5 + root `clkbuf_4` | 11 713,7 | 0,3568 | 26 | 0,0370 | 11 |
| x10 | x6 + loại `clkbuf_1` | 11 668,7 | 0,3564 | 26 | 0,0376 | 0 |
| **x11** | **x10 + root `clkbuf_2` (v3.0)** | **11 561,1** | **0,3380** | **24** | **0,0300** | **0** |
| x12 | Như x10 nhưng giữ biên hold 0,1/0,05 | 12 748,5 | 0,3683 | 134 | 0,1138 | 0 |
| x8 | x5 + RTL đếm chu kỳ bit (mục 4.1) | 11 607,4 | 0,4112 | 33 | 0,0384 | 30 |
| x9 | x6 + RTL đếm chu kỳ bit | 11 410,9 | 0,3706 | 35 | 0,0375 | 30 |

Tất cả các run đều có setup và hold dương ở chín corner và 0 lỗi DRC, LVS, antenna.

### 4.1. RTL: bộ đếm chu kỳ bit thay cho bộ tạo tick — đã thử, loại

**Ý tưởng.** Mỗi bit dài đúng `{div_int, div_frac} = 16 × div_int + div_frac` chu kỳ. TX có thể đếm thẳng chu kỳ bit. RX đếm nửa chu kỳ đầu (`floor(P/2)`), sau đó đếm đủ chu kỳ. Phép biến đổi này cho đúng các điểm lấy mẫu của RTL hiện tại, vì tick thứ `8 + 16k` rơi vào `8 × div_int + floor(div_frac/2) + k × P`. Cách này bỏ accumulator 4 bit và hai `tick_cnt` 4 bit, giảm 8 FF (165 → 157).

**Kiểm chứng.** Mô phỏng lockstep RTL cũ và mới với cùng kích thích APB ngẫu nhiên, nối vòng TX→RX và nhiễu trên `rx`. 20 seed, khoảng 11,2 triệu chu kỳ và 8 161 khung RX đều khớp từng chu kỳ ở `tx`, `rts_n`, `irq`, `pslverr` và `prdata`. Chỉ một trường hợp khác biệt: phần mềm ghi BAUD trong lúc RX đang xác nhận start bit (`S_START`, khi `rx_busy = 0`). Đặc tả không định nghĩa trường hợp này. Diện tích tổng hợp APB giảm 2,9%.

**Lý do loại.**

1. Đặc tả mục 3 và 6.2 mô tả `baud_gen` là bộ tích lũy phân số phát `tick` 16 lần mỗi bit, với `cnt` 12 bit và `acc` 4 bit. REQ-GEN-04 yêu cầu oversampling 16×.
2. Các ca `tb_h_03`, `tb_h_04` và `tb_c_02` dùng [baud_env.sv](../../tb/unit/baud_env.sv) để kiểm tra trực tiếp `baud_gen`: khoảng cách tick phải bằng `div_int` hoặc `div_int + 1`, và có đúng `div_frac` khoảng dài trong 16 tick. Bộ ca chấm cũng yêu cầu `baud_gen` là một top. Bộ đếm chu kỳ bit vi phạm hợp đồng này.
3. Sau layout, công suất còn **cao hơn** (x8 0,4112 mW so với x5 0,3999 mW). Bộ so sánh 16 bit chuyển mạch nhiều hơn mức tiết kiệm từ 8 FF.

### 4.2. Giảm FF để cây clock bớt một tầng — không hiệu quả

Giả thuyết: với 160 FF trở xuống, mỗi vùng ở tầng 4 còn tối đa 10 sink và TritonCTS sẽ dừng ở 4 tầng. Run x8/x9 với 157 FF cho thấy tầng 4 có 10 sink mỗi vùng nhưng công cụ vẫn dựng 5 tầng và 49 buffer. Cắt bớt vài FF trong RTL không thay đổi được topo cây clock của wrapper.

### 4.3. Các phương án không áp dụng

| Phương án | Lý do không áp dụng |
|---|---|
| Clock gating (ICG) | REQ-RTL-01 cấm clock sinh từ logic. REQ-RTL-05 cấm khởi tạo trực tiếp cell `sky130_`. |
| Tách uncertainty, chỉ giữ 0,25 ns cho setup | Nới ràng buộc SDC chứ không phải tối ưu thiết kế. Phải sửa cả SDC signoff. |
| Bỏ majority vote 3 mẫu ở RX | Đặc tả cho phép nhưng làm thay đổi hành vi khi đường truyền có nhiễu. |
| Gộp `stop_idx_q` vào mã trạng thái thừa, rút `settle_q` thành bộ đếm 2 bit | Tương đương từng chu kỳ, giảm 4 FF, nhưng ước tính chỉ khoảng 1% công suất. Không đáng phải kiểm chứng lại RTL. |

## 5. Kết quả layout v3.0

### 5.1. Timing với RC trích xuất

Mỗi ô ghi setup / hold slack (ns) theo metrics của LibreLane. Cột cuối ghi số chân vi phạm slew theo thứ tự wrapper / APB.

| Corner | Wrapper | APB | Vi phạm slew |
|---|---:|---:|---:|
| max_ss_100C_1v60 | 21,9636 / 0,6623 | 15,2438 / 0,6547 | 0 / 0 |
| nom_ss_100C_1v60 | 21,9712 / 0,6562 | 15,2979 / 0,6494 | 0 / 0 |
| min_ss_100C_1v60 | 21,9839 / 0,6503 | 15,3604 / 0,6453 | 0 / 0 |
| max_tt_025C_1v80 | 22,7795 / 0,2008 | 19,3720 / 0,2121 | 0 / 0 |
| nom_tt_025C_1v80 | 22,7842 / 0,1986 | 19,4035 / 0,2092 | 0 / 0 |
| min_tt_025C_1v80 | 22,7920 / 0,1974 | 19,4362 / 0,2070 | 0 / 0 |
| max_ff_n40C_1v95 | 23,1115 / 0,0323 | 20,9562 / 0,0407 | 0 / 0 |
| nom_ff_n40C_1v95 | 23,1148 / 0,0307 | 20,9778 / 0,0388 | 0 / 0 |
| min_ff_n40C_1v95 | 23,1199 / 0,0300 | 21,0007 / 0,0374 | 0 / 0 |

Setup TNS và hold TNS bằng 0 ở cả hai top. Đường setup xấu nhất của wrapper vẫn đi từ CS `ui_in[2]` đến MISO `uo_out[2]`. Đường xấu nhất của APB đi từ `paddr[8]` đến `prdata[12]`, đều là đường tổ hợp từ input tới output với delay I/O 8 ns mỗi phía. Setup slack của APB giảm 1,26 ns so với v2.3 vì độ trễ chèn clock lớn hơn, nhưng vẫn còn +15,24 ns.

Signoff riêng của dự án (`make signoff`, OpenSTA với SDC trong `constraints/`) cho cùng kết quả: wrapper setup/hold +21,964/+0,662 ns tại SS/max, +22,784/+0,199 ns tại TT/nom, +23,120/+0,030 ns tại FF/min. APB lần lượt +15,244/+0,655, +19,404/+0,209 và +21,001/+0,037 ns. Cả sáu file `drv.rpt` đều rỗng.

### 5.2. Công suất theo nhóm (TT/nom, µW)

| Nhóm | Wrapper v2.3 | Wrapper v3.0 | APB v2.3 | APB v3.0 |
|---|---:|---:|---:|---:|
| Clock | 280,37 | 138,67 | 111,53 | 98,40 |
| Sequential | 179,56 | 182,76 | 141,42 | 141,60 |
| Combinational | 31,39 | 16,61 | 68,31 | 65,79 |
| **Tổng** | **491,32** | **338,04** | **321,26** | **305,79** |

Combinational của wrapper giảm gần một nửa vì phần lớn cell trễ hold được tính vào nhóm này. Sequential tăng khoảng 1,8%, có thể do sườn clock tại chân CLK chậm hơn khi lá là `clkbuf_2`. Mức tăng này nhỏ so với 141,7 µW tiết kiệm ở nhóm clock.

### 5.3. Thống kê vật lý

| Chỉ tiêu | Wrapper v2.3 | Wrapper v3.0 | APB v2.3 | APB v3.0 |
|---|---:|---:|---:|---:|
| Diện tích core (µm²) | 16 493,3 | 16 493,3 | 20 756,2 | 20 756,2 |
| Tỷ lệ sử dụng core | 81,10% | 70,10% | 52,71% | 49,24% |
| Số standard cell | 1 348 | 1 224 | 1 268 | 1 189 |
| Số `clkbuf_16` | 35 | 0 | 3 | 0 |
| Tổng chiều dài dây (µm) | 30 827 | 24 994 | 22 513 | 21 802 |
| Số via | 8 452 | 7 534 | 6 584 | 6 301 |

Tile Tiny Tapeout 1×1 giữ nguyên 161,00 × 111,52 µm. Tỷ lệ sử dụng của wrapper giảm 11 điểm phần trăm, giải phóng chỗ cho định tuyến và cho các thay đổi sau này. Dây ngắn hơn 18,9%.

### 5.4. Kiểm tra signoff

| Kiểm tra v3.0 | Wrapper | APB |
|---|---|---|
| Lint, synth check | 0 lỗi, 0 cảnh báo | 0 lỗi, 0 cảnh báo |
| Setup, hold, TNS | Dương ở 9 corner, TNS = 0 | Dương ở 9 corner, TNS = 0 |
| Max slew, fanout, capacitance | 0 vi phạm | 0 vi phạm |
| EQY sau route (RTL ↔ netlist) | Đạt, 70 partition | Đạt, 52 partition |
| Routing DRC, Magic DRC, LVS, antenna | Đạt | Đạt |
| KLayout DRC | Tắt theo cấu hình Tiny Tapeout | 0 lỗi |
| `make signoff` | **PASS** | **PASS** |

## 6. Giới hạn và rủi ro

- **Biên hold nhỏ hơn.** Hold slack thấp nhất giảm từ +0,1095 xuống +0,0300 ns tại FF/min. Giá trị này vẫn nằm trên 0,25 ns uncertainty của SDC, và tiêu chí G6/G7 chỉ yêu cầu ≥ 0. Nếu cần biên lớn hơn, dùng cấu hình x12 (biên 0,1/0,05). x12 vẫn giảm 25,0% công suất nhưng chỉ giảm 4,7% diện tích.
- **Công suất là ước tính vectorless.** Tỷ lệ giảm ở nhóm clock không phụ thuộc kích thích. Phần sequential và combinational có thể khác khi dùng VCD thực.
- **Chưa chạy GLS với SDF.** RTL không đổi, nhưng netlist và SDF mới cần GLS trước khi chốt G8.
- **Cấu hình chung của hội đồng.** Theo mục 15 của đặc tả, hội đồng chạy “common LibreLane configuration”. Nếu cấu hình đó thay cho `src/config.json`, lượt chạy của hội đồng sẽ không có các mức giảm này. GDS nộp qua Tiny Tapeout dùng `src/config.json`, nên vẫn hưởng các thay đổi.
- **GitHub Actions của Tiny Tapeout chưa chạy** với cấu hình mới.

## 7. Tái lập và tra cứu

Chạy từ thư mục gốc dự án:

```bash
nix-shell ~/librelane/shell.nix
export PDK_ROOT="$HOME/.ciel" JOBS=6

make -C flow_sta_layout harden          # SELECTIVE_UPSIZING mặc định 0 từ v3.0
make -C flow_sta_layout harden_apb

make -C flow_sta_layout -k signoff TOP=tt_um_hust_apb_uart
make -C flow_sta_layout -k signoff TOP=apb_uart
```

Các khóa thay đổi trong cấu hình wrapper (APB dùng cùng giá trị):

```json
"CTS_SINK_CLUSTERING_SIZE": 10,
"CTS_SINK_CLUSTERING_MAX_DIAMETER": 80,
"CTS_ROOT_BUFFER": "sky130_fd_sc_hd__clkbuf_2",
"PL_RESIZER_HOLD_SLACK_MARGIN": 0.03,
"GRT_RESIZER_HOLD_SLACK_MARGIN": 0.02,
"EXTRA_EXCLUDED_CELLS": ["sky130_fd_sc_hd__buf_1", "sky130_fd_sc_hd__clkbuf_1", "sky130_fd_sc_hd__a2111oi_1"]
```

Để tái lập v2.3, khôi phục hai file cấu hình về bản v2.3 rồi chạy `make harden SELECTIVE_UPSIZING=1`. Layout wrapper v2.3 được giữ ở `runs/wokwi_v2.3` và kết quả signoff v2.3 ở `runs/v2.3-signoff`.

### File kết quả v3.0

| Nội dung | Wrapper | APB |
|---|---|---|
| GDS | [tt_um_hust_apb_uart.gds](../../runs/wokwi_v3.0/final/gds/tt_um_hust_apb_uart.gds) | [apb_uart.gds](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-14_09-00-11/final/gds/apb_uart.gds) |
| LibreLane metrics | [metrics.json](../../runs/wokwi_v3.0/final/metrics.json) | [metrics.json](../../flow_sta_layout/librelane_apb_uart/runs/RUN_2026-12-14_09-00-11/final/metrics.json) |
| Bảng signoff | [metrics.md](../../runs/v3.0-signoff/tt_um_hust_apb_uart/metrics.md) | [metrics.md](../../runs/v3.0-signoff/apb_uart/metrics.md) |
| Vi phạm SS/Max RC | [drv.rpt](../../runs/v3.0-signoff/tt_um_hust_apb_uart/sta/post_ss_max/drv.rpt) | [drv.rpt](../../runs/v3.0-signoff/apb_uart/sta/post_ss_max/drv.rpt) |
| Log v3.0 | [Layout](../../runs/v3.0-logs/tt_um_hust_apb_uart-layout.log) · [Signoff](../../runs/v3.0-logs/tt_um_hust_apb_uart-signoff.log) | [Layout](../../runs/v3.0-logs/apb_uart-layout.log) · [Signoff](../../runs/v3.0-logs/apb_uart-signoff.log) |

Các link trỏ tới file cục bộ do flow tạo và Git bỏ qua. Khi chạy layout v4.0, layout wrapper v3.0 được sao lưu sang `runs/wokwi_v3.0` và kết quả signoff sang `runs/v3.0-signoff`. Các link ở trên đã trỏ tới hai thư mục này. Tiny Tapeout ghi Git HEAD `b9c2f01` trong `final/commit_id.json`. Commit này chứa RTL v2.0, trùng với `src/*.v` đã dùng. Các thay đổi cấu hình v3.0 còn ở cây làm việc. Hai SHA-256 sau nhận diện GDS của đúng lượt v3.0:

```text
b2523b7791dc8fe97f8cd02819a532da32b1ef0d3ed13f3e35d69c1d56370a6c  tt_um_hust_apb_uart.gds
0dd63ca87ac03f655bb9cdc79ee39ede11a96a93fb081c290e54bfc2f55c569b  apb_uart.gds
```
