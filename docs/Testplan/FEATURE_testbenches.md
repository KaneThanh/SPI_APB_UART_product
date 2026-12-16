# Triển khai test và testbench APB UART

Nguồn triển khai là [TESTPLAN.md](TESTPLAN.md), đặc biệt Phần 1–3 cho kịch bản và Phần 5 cho yêu cầu môi trường. Hai kế hoạch cũ trong `docs/superpowers/plans/` mô tả giai đoạn soạn testplan. Hướng dẫn chạy nằm tại [testbenches/README.md](../testbenches/README.md).

| Giai đoạn | Tiến độ |
|---|---|
| Tạo file theo ID | Có 20 ca H, 51 ca T và 15 ca C. 26 file T dùng lại kịch bản nguồn theo các dòng `covered by`. |
| Dựng fixture | Có BFM APB/SPI, UART peer, checker, fixture unit cho baud, thanh ghi và SPI, cùng runner QuestaSim xuất UCDB. |
| Biên dịch | QuestaSim 2024.3 biên dịch 91 file SystemVerilog với 0 lỗi và 0 cảnh báo. |
| Smoke test runner | QuestaSim 10.7c chạy DUT giả tối giản: H-01, H-02 và T-2.1.1.2 PASS. Khi đổi BAUD từ `0x900D` thành `0x900C`, H-02 FAIL ở SB-01 và runner thoát mã 1. |
| Rà soát 2026-11-17 | Đối chiếu ca với TESTPLAN.md, sửa 4 chỗ yếu hơn testplan: ngưỡng CTS 59 → 80 ns (H-16, T-2.9.3.1); H-19 kiểm `tx=1` liên tục sau soft reset giữa khung; T-1.2.2 đặt đủ điều kiện đầu (CFG 0x1B, IER 0x07, `rx_done=1`, `irq=1`, TX giữa khung); C-04 thêm TX đang phát; T-1.1.1.5 đưa CFG về 0x03 và TXDATA 0x41. Biên dịch lại 91 file: 0 lỗi, 0 cảnh báo. Chưa chạy trên RTL đích. |
| Đưa vào repo thiết kế 2026-11-17 | Copy vào `APB_UART_Git/i2c-apb-uart/tb/` (`common/`, `unit/`, `cases/`, `run.py`, `README.md`) và `docs/Testplan/FEATURE_testbenches.md`; thêm `tb/run-*/` vào `.gitignore`. `run.py` sửa để chạy được cả bố cục phẳng (`testbenches/`) lẫn bố cục repo. Repo có đủ 9 file RTL: biên dịch 91 file testbench cùng RTL không lỗi; H-01, H-02, H-20 PASS trên RTL thật. Chưa chạy đủ 86 ca. Dòng "Mô phỏng RTL mục tiêu" bên dưới là trạng thái cũ. |
| Regression 86 ca trên RTL thật 2026-11-17 | `tb/run.py` với 9 file RTL của `i2c-apb-uart/rtl`, QuestaSim 10.7c, seed 1: **85/86 PASS**. FAIL: T-1.2.2 (xem dưới). `regression.ucdb` gộp có độ phủ code theo file 89,29 % (số lọc của vcover); chưa tách statement/branch của RTL để so ngưỡng 90 %. |
| Sửa lỗi T-1.2.2 và chạy lại 2026-11-21 | `src/uart_regs.v:58` thêm `& presetn` vào `pslverr`. Regression 86 ca, QuestaSim 10.7c, seed 1: **86/86 PASS**. 20 test P của khung chấm `apb-uart-sinh-vien` PASS với seed 1, 7, 2026. |
| Bộ test đội D trên khung của thầy 2026-11-28 | Bộ H mã hoá (`apb-uart-sinh-vien/public-tests/hidden-enc/tests_pkg.svp`) không chạy được: QuestaSim 10.7c lỗi cú pháp vùng protected, 2024.3 Intel Starter thiếu licence `intelqsimstarter`. Đã viết 108 test tương đương `D1.01`–`D7.04` (G1–G7: 12/10/30/36/8/8/4) trong `doi-tests/` (bản sao khung của thầy, xem `doi-tests/README.md`). QuestaSim 10.7c seed 1: **99/108 PASS**; stub rỗng: 38/38 test G1, G2, G5, G6 FAIL. 9 FAIL do 3 lỗi RTL mới (mục dưới). |
| Chạy lại toàn bộ 2026-11-29, RTL commit `2fb7215` | 86 ca (`tb/`, QuestaSim 10.7c, seed 1): **80/86 PASS**, 6 ca lỗi gắn DUT do fixture `baud_env.sv` nối cổng `presetn` đã bỏ khỏi `baud_gen` (bản copy đã sửa fixture: 6/6 PASS). `pub_hid_tb/` (Questa FSE 25.1, `-nocvg`, seed 1): public **20/20**, hidden **108/108 PASS**. |
| C-16 và chạy nhiều seed 2026-11-30, RTL commit `af339b0` | Thêm ca C-16 (`tb_c_16.sv`) đo giới hạn lệch baud; `apb_env` thêm tham số `TIMEOUT_MS` (mặc định 100). 87 ca (seed 1): **81/87 PASS**, 6 ca FAIL vẫn do fixture `baud_env.sv`. C-16 với seed 1, 7, 2026, 134636190, 639149430: 5/5 PASS, đạt ±3 % ở mọi dạng khung, giới hạn nhỏ nhất 4,77 %. `pub_hid_tb/` cùng 5 seed: public 20/20, hidden 108/108 PASS. `regress_win.sh` mặc định RTL `../src/*.v`. Sau review: C-16 thêm byte cố định `0x01` (5 khung) vì với 8O1, 8O2 ba byte cũ không lộ lỗi ở giới hạn; giờ 5 seed cho cùng kết quả. Giới hạn là của khung rời; đo thử khung nối liền ở 115200 thấp hơn. Cùng ngày đã đưa phép đo khung liền nhau vào C-16 (`lien±`): thấp nhất 4,16 % qua 4 tốc độ và 5 seed, mọi dạng khung trên 3 %. |
| SVA A-06…A-11 và coverage 2026-12-13 | Sửa `baud_env.sv` (bỏ cổng `presetn`) và `TB_GUIDE.md`. Thêm `apb_sva.sv` (bind vào `uart_regs`, `apb_uart_core`), cover `aNN_active` cho A-04, A-14, A-15; `run.py` nạp `sva_bind`. 87 ca (QuestaSim 10.7c, seed 1): **87/87 PASS**, A-01…A-15 đều được kích hoạt, statement và branch của `src/` 100 %. Cấy 6 lỗi, A-06…A-11 đều bắt được (A-10 sau khi bỏ `check()` trùng ở H-16). |
| Netlist Yosys 2026-12-13 | `apb_uart` từ `make synth` (Yosys 0.62), Questa FSE 25.1, không SDF, seed 1: **20/20 test public PASS**. Báo cáo: `flow_sta_layout/gls/reports/2026-12-13_netlist_yosys_public_seed1_summary.csv`. |
| Chạy lại sau pull 2026-12-14, commit `c1b9976` | `src/` như commit `b9c2f01`, seed 1: `tb/` 87 ca **87/87 PASS** (QuestaSim 10.7c); `pub_hid_tb/` public **20/20**, hidden **108/108 PASS** (Questa FSE 25.1, `-nocvg`). Chỉ mô phỏng RTL. |
| C-17 ngày 2026-12-16 | Thêm ca C-17 (`tb_c_17.sv`): UART qua SPI ở 115200, 230400, 460800, 921600, testplan thành 88 ca. QuestaSim 10.7c: C-17 PASS với seed 1 và 7, bắt được 4/4 lỗi cấy. Chưa chạy lại đủ 88 ca. Bỏ qua `rts_n` thì mất byte từ 230400 khi host đọc `STAT` rồi `RXDATA`, từ 460800 khi chỉ đọc `RXDATA`. Số đo trong README của testbench. |
| C-18 ngày 2026-12-16 | Thêm ca C-18 (`tb_c_18.sv`): host ghi qua SPI, IP phát trên `tx` ở 115200–921600 baud, testplan thành 89 ca. QuestaSim 10.7c: C-18 PASS với seed 1 và 7, bắt được 5/5 lỗi cấy; C-17, H-14, H-16 PASS seed 7. Chưa chạy lại đủ 89 ca. Không chờ `tx_done` thì ở 115200 và 230400 chỉ byte đầu được phát. Số đo trong README của testbench. |
| Mô phỏng RTL mục tiêu | Chưa chạy được. RTL tại `D:/APB_UART/APB_UART/sources/rtl` thiếu `apb_uart`, `apb_uart_core` và `tt_um_hust_apb_uart`. Elaborate H-01, H-20 và C-12 báo thiếu đúng các module này. |
| Hoàn thiện Phần 5 | Còn các mục dưới đây. Chưa có kết luận đạt tiêu chí nghiệm thu hoặc đạt độ phủ trên DUT. |

## Quyết định triển khai

- Giữ giao diện theo `TB_GUIDE.md` và chọn DUT theo cấp kiểm. Không thay `apb_uart` bằng top DE2-115 `uart_apb_top`, vì địa chỉ, chân và phân cấp của hai bản RTL không tương ứng. Nếu bản RTL đích khác `TB_GUIDE.md`, cần đối chiếu lại ánh xạ và kết quả mong đợi.
- Ca có dòng `covered by` vẫn có file và top riêng, nhưng gọi trực tiếp kịch bản nguồn. Khi chạy đủ 86 ID, các kịch bản dùng chung được chạy lại để tạo báo cáo theo từng ID.
- T-2.10.3.2 kiểm trùng sườn tại cổng unit `uart_regs`: lái `rx_valid` cùng access đọc RXDATA. Các bước còn lại chạy ở mức khối với khung UART thật. Phần quét lệch −3…+3 tại lõi còn thiếu.
- Workspace hiện tại không có metadata Git. Toàn bộ file mới nằm trong `testbenches/` và hồ sơ tiến độ này nằm trong `docs/`.

## Lỗi RTL phát hiện (không sửa trong `src/`)

- **T-1.2.2** (REQ-IO-02, Spec ID 1.2.2 / 2.6.1): hạ `presetn=0` giữa pha access của lệnh ghi lỗi (`W 020`, `psel=penable=1`) thì `pslverr` vẫn bằng 1, mong đợi 0. `src/uart_regs.v:58`: `assign pslverr = access & (e1 | e2 | e3 | e4 | e5);` với `access = psel & penable` (dòng 26), không có điều kiện `presetn`. Thêm `& presetn` vào `pslverr` là đủ. Các output khác (`tx`, `rts_n`, `irq`, `pready`) về giá trị reset đúng.
- **Đã sửa 2026-11-21:** dòng 58 thành `assign pslverr = access & presetn & (e1 | e2 | e3 | e4 | e5);`; T-1.2.2 PASS, regression 86/86 PASS.
- **Cập nhật 2026-11-28:** bộ H mã hoá chạy được trên Questa FSE 25.1 (`-nocvg`): 97/108 PASS, public 20/20. Bộ chạy ở `pub_hid_tb/` trong repo, báo cáo `BAO_CAO_HIDDEN_TEST.md`. Đã xoá bộ test `tb_doi/` khỏi repo (thư mục này hiện chỉ còn `reports/` Xcelium); các mã D dưới đây chỉ còn trong `doi-tests/` của workspace.
- **Cập nhật 2026-11-29:** ba lỗi dưới đây đã sửa trong commit `8605bff`, `2fb7215`; hidden 108/108 PASS. Mô tả "Chưa sửa" là trạng thái ngày 2026-11-28.
- **`rts_n` trễ `rx_done` 1 chu kỳ** (spec 6.4, `ap_rts_eq` của khung thầy; D4.19, D4.31, D4.35, D5.06, D5.07, D7.01, D7.03, D7.04): `src/uart_regs.v:106` `rts_n_q <= cfg_q[6] | rx_done_q | ...` dùng `rx_done_q` cũ. Sửa: tính từ giá trị kế tiếp của `rx_done_q`, `cfg_q[6]`. Chưa sửa.
- **1 chu kỳ `rx_busy = 0`, `rx_done = 0` cuối khung nhận** (SI-08; D4.31): `src/uart_rx.v:118` hạ `busy_q` cùng sườn `valid_q`, `rx_done_q` lên sườn sau. Sửa: giữ `busy_q` thêm một chu kỳ. Chưa sửa.
- **E3 khi ghi TXDATA với `pstrb[0] = 0`** (spec 5.2; D2.04): `src/uart_regs.v:45` dùng `|pstrb`; khung thầy (spec 1.2, SI-04) chỉ báo khi `pstrb[0] = 1`. Spec 1.1 trong workspace ghi `pstrb ≠ 0`: cần chốt theo bản 1.2. Chưa sửa.

## Còn mở

- Hoàn thiện mô hình tham chiếu có theo dõi trạng thái và sự kiện dư cho toàn bộ kịch bản. Các checker hiện dự đoán khung UART từ cấu hình/stimulus, đối chiếu giao dịch APB/SPI, cờ và thời gian tại các điểm đặt trong từng ca.
- A-06, A-07 xét khi giá trị mong đợi đã đứng yên 3 chu kỳ (spec cho trễ ≤ 2). Một số thuộc tính thời gian vẫn được kiểm thêm trong từng testcase. H-01 đã nối theo tên và kiểm đầu ra reset, còn kiểm tự động hướng và độ rộng của toàn bộ cổng.
- Bổ sung CG-04, CG-06…CG-09, CG-11 và CG-12. Hoàn thiện các bin còn thiếu của các nhóm hiện có, rồi kiểm độ phủ chức năng, statement/branch và ngưỡng được quy định trong Phần 5. Condition/expression của `spi2apb` và chuyển trạng thái FSM của `uart_rx`, `uart_tx` còn dưới mục tiêu nhóm.
- Đưa unit regression có sẵn vào runner khi có đúng nguồn. Thực hiện kiểm CDC trên netlist, regression netlist Yosys, GLS có SDF theo tt/ss/ff và regression seed theo Phần 5.
