"""Điểm vào app demo APB-UART.

    python main.py            # phần cứng thật: FT232RL + STM32F103
    python main.py --sim      # giả lập, không cần board (--drop, --flip: xác suất mất byte / lật bit)
"""
import argparse
import sys


def main():
    ap = argparse.ArgumentParser(description="Demo APB-UART: STM32F103 + FPGA")
    ap.add_argument("--sim", action="store_true", help="chạy với phần cứng giả lập")
    ap.add_argument("--drop", type=float, default=0.0, help="giả lập: xác suất mất mỗi byte")
    ap.add_argument("--flip", type=float, default=0.0, help="giả lập: xác suất lật 1 bit mỗi byte")
    args = ap.parse_args()
    import ui                       # import muộn: --help chạy được khi chưa cài PySide6
    sys.exit(ui.run(sim=args.sim, drop=args.drop, flip=args.flip))


if __name__ == "__main__":
    main()
