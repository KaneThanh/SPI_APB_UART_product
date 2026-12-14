#!/usr/bin/env bash
# Mô phỏng FPGA1 bằng Questa FSE (Git Bash). RTL IP lấy từ worktree main (không sửa).
# Chạy: bash run_sim.sh   -> in PASS/FAIL từng ca, dòng cuối "TONG: ..."
set -e
cd "$(dirname "$0")"
Q=/d/APP/Altera/25.1std/questa_fse/win64
export SALT_LICENSE_SERVER='D:\APP\Altera\25.1std\LR-216853_License.dat'
SRC="../../../src"   # RTL của IP trong repo
rm -rf work && "$Q/vlib" work >/dev/null
"$Q/vmap" altera_mf D:/APP/Altera/25.1std/questa_fse/intel/verilog/altera_mf >/dev/null
"$Q/vlog" -quiet -sv "$SRC"/*.v ../rtl/fpga1_pll.v ../rtl/fpga1_top.v tb_fpga1.sv
"$Q/vsim" -c -quiet -nocvg -L altera_mf tb_fpga1 -do "run -all; quit -f" | grep -E "PASS|FAIL|TONG|Error|Fatal"
