# Báo cáo GLS sau layout, netlist v4.1

Ngày 17/12/2026. Netlist lấy từ gói `SPI_APB_UART_layout_v4.1_GLS` (không nằm trong repo) (`apb_uart` v4.1, wrapper `tt_um_hust_apb_uart` v4.0), checksum `SHA256SUMS` khớp. Seed 1, `pclk` 40 ns. SDF dùng bản `nom` của mỗi corner; chưa chạy SDF `min`, `max`.

## 1. Kết quả

| Bộ test | Không SDF | SDF tt | SDF ss | SDF ff |
|---|---|---|---|---|
| 20 test public của thầy (`apb_uart`) | 20/20 | 20/20 | 20/20 | 20/20 |
| Testbench nhóm (cả hai top) | 88/88 | 88/88 | 88/88 | 88/88 |

- Không có vi phạm timing check, không có lỗi annotate SDF.
- Testbench nhóm: 89 ca, bỏ qua **C-12** vì DUT là `apb_uart_core`, module này không còn trong netlist đã làm phẳng.
- **13 trong 88 ca là ca lai**: phần DUT unit (`baud_gen`, `uart_regs`, `spi2apb`) chạy trên RTL, nên phần đó không phải GLS. Đó là C-02, H-03, H-04, H-08, H-10, H-11, T-1.1.1.3, T-2.10.3.2, T-2.13.1.1, T-2.13.2.2, T-2.8.1.1, T-2.8.2.1, T-2.8.2.2.
- Wrapper SPI được kiểm qua 16 ca testbench nhóm: C-17, C-18, H-10…H-15, H-20, T-1.3.1, T-2.13.x, T-2.14.x.
- Lượt tt của testbench nhóm gồm `tb_tt_summary.csv` (84 PASS, 4 FAIL do testbench, mục 2) và `tb_tt_fix_summary.csv` (chạy lại 4 ca đó sau khi sửa, 4 PASS).

## 2. Sửa testbench để chạy có SDF

Testbench gốc viết cho RTL (độ trễ bằng 0), nên có chỗ kiểm quá sớm so với netlist. Phần sửa nằm ở `2026-12-17_gls_v4.1/tb_gls.patch`. `tb/` giữ nguyên.

| File | Sửa | Lý do đo được |
|---|---|---|
| `apb_env.sv` | `reset(settle = 2ns)` → `10ns` | Đầu ra về giá trị reset sau 3,0 ns (tt), 5,3 ns (ss), 2,0 ns (ff) kể từ khi `presetn` hạ. Testplan A-04 cho phép nới cửa sổ này với GLS |
| `tb_t_1_2_2.sv`, `tb_h_20.sv` | `#2ns` → `#10ns` sau khi hạ reset | Cùng lý do |
| `tb_h_19.sv` | Thêm `#9ns` trước phép kiểm `rts_n` sau soft reset | `rts_n` lên 1 sau sườn `pclk` 1,46 ns (đo ở tt), testbench kiểm ở +1 ns. Ảnh hưởng H-19, T-2.3.2.1, T-2.7.1.2, T-4.1.1.1 |

Lượt không SDF chạy testbench gốc: 88/88 PASS. 20 test public không bị sửa.

## 3. Cách chạy lại

Trong Git Bash, từ gốc repo. `PKG` trỏ tới thư mục đã giải nén của gói, chỗ có `apb_uart/` và `tt_um_hust_apb_uart/`.

```bash
export PKG=/duong/dan/SPI_APB_UART_layout_v4.1_GLS
export SALT_LICENSE_SERVER='<đường dẫn file license Questa>'
D=docs/reports/2026-12-17_gls_v4.1

# 20 public: none | tt | ss | ff
PKG=$PKG/apb_uart TB=$PWD/pub_hid_tb FRESH=1 bash flow_sta_layout/gls/run_q25.sh tt public 1

# testbench nhóm: không SDF dùng tb/, có SDF dùng bản đã vá
rm -rf tb_gls && cp -r tb tb_gls && git apply --directory=tb_gls $D/tb_gls.patch
python -I -X utf8 $D/run_tb_gls.py none --pkg $PKG
python -I -X utf8 $D/run_tb_gls.py tt --pkg $PKG --tb tb_gls
```

| Mục | 20 public | Testbench nhóm |
|---|---|---|
| Simulator | Questa Altera Starter FPGA Edition 2025.2, `-nocvg` | QuestaSim 10.7c (đổi đường dẫn bằng biến `QUESTA_BIN`) |
| Script | `flow_sta_layout/gls/run_q25.sh` | `2026-12-17_gls_v4.1/run_tb_gls.py` |
| Kết quả đã lưu | `2026-12-17_gls_v4.1/public_<corner>_summary.csv` | `2026-12-17_gls_v4.1/tb_<corner>_summary.csv` |

QuestaSim 10.7c từ chối một cung trễ của cell `lpflow_bleeder_1`, netlist không dùng cell này. `run_tb_gls.py` bỏ dòng đó trong bản sao model cell.

Timing check được tắt ở flip-flop đồng bộ tầng 1: `apb_uart` `_1196_`, `_1198_`; wrapper `_1376_`, `_1378_`, `_1380_`, `_1382_`, `_1384_`.

## 4. Chưa kiểm

- **108 test hidden** trên netlist v4.1. H4.31 từng FAIL ở netlist cũ với lỗi `rts_n`. Lỗi H-19 ở mục 2 cho thấy một khả năng là testbench đọc `rts_n` quá sát sườn clock, nhưng chưa được xác nhận.
- **Test cocotb của wrapper** (`test/`), vì máy này không có Icarus.
- Corner SDF `min`, `max`; seed khác 1; functional coverage và code coverage trên netlist.
