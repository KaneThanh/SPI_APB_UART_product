# Chạy test public và hidden trên Windows

Thư mục này là bản copy `public-tests/` của thầy (`apb-uart-sta-layout-sinh-vien_2026-11-20/`, bỏ `sta/`), gồm 20 test P và 108 test H (mã hoá IEEE 1735). `README.md` là tài liệu gốc của thầy. Phần thêm vào: tệp này, `regress_win.sh`, `reports/`.

## Yêu cầu

- Questa Altera Starter FPGA Edition 2025.2 (25.1std). Mặc định ở `D:\Questa25.1\qts25\questa_fse\win64`, đổi bằng biến `QUESTA_BIN`.
- License `SW-QUESTA`, biến môi trường `SALT_LICENSE_SERVER` trỏ tới tệp license.
- License này không có `svverification`, nên script thêm `-nocvg` (không có functional coverage).
- QuestaSim 10.7c không chạy được bộ H (lỗi cú pháp trong vùng protected).

## Chạy

Trong Git Bash, từ `pub_hid_tb/`:

```bash
bash regress_win.sh public          # 20 test P
bash regress_win.sh hidden          # 108 test H, khoảng 15 phút trở lên
bash regress_win.sh hidden 7 run_s7 # seed 7, kết quả ở run_s7/
```

RTL mặc định là `../src/*.v` (trên Windows `../rtl` thường chỉ là file text). Linux có Questa và make: xem `README.md`.

## Kết quả 2026-12-14 (seed 1, commit `c1b9976`)

| Suite | PASS | CSV |
|---|---|---|
| public | 20/20 | `reports/2026-12-14_public_seed1_q25_summary.csv` |
| hidden | 108/108 | `reports/2026-12-14_hidden_seed1_q25_summary.csv` |

## Kết quả 2026-11-30 (5 seed, RTL commit `af339b0`)

| Seed | public | hidden |
|---|---|---|
| 1, 7, 2026, 134636190, 639149430 | 20/20 ở mỗi seed | 108/108 ở mỗi seed |

CSV: `reports/2026-11-30_{public,hidden}_seed<seed>_q25_summary.csv`. Chạy 5 seed lần lượt mất hơn 2 giờ.

## Kết quả 2026-11-29 (seed 1, RTL commit `2fb7215`)

| Suite | PASS | CSV |
|---|---|---|
| public | 20/20 | `reports/2026-11-29_public_seed1_q25_summary.csv` |
| hidden | 108/108 | `reports/2026-11-29_hidden_seed1_q25_summary.csv` |

Chi tiết từng test, input/output quan sát: `BAO_CAO_HIDDEN_TEST.md`.

Lần trước (2026-11-28, RTL commit `4281820`): public 20/20, hidden 97/108, CSV `reports/2026-11-28_*`.
