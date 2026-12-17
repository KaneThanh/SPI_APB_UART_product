#!/usr/bin/env bash
# Mô phỏng FPGA2 (mức A, B của TESTPLAN_HW.md): fpga2_top + stub Nios, nối dây với fpga1_top thật.
# Chạy (Git Bash): bash run_sim.sh
set -e
cd "$(dirname "$0")"
Q=/d/APP/Altera/25.1std/questa_fse/win64
export SALT_LICENSE_SERVER='D:\APP\Altera\25.1std\LR-216853_License.dat'
SRC="../../../src"   # RTL của IP trong repo; F1="../../fpga1/rtl"
rm -rf work && "$Q/vlib" work >/dev/null
"$Q/vmap" altera_mf D:/APP/Altera/25.1std/questa_fse/intel/verilog/altera_mf >/dev/null
"$Q/vlog" -quiet -sv "$SRC"/*.v "$F1"/fpga1_pll.v "$F1"/fpga1_top.v nios_sys_stub.sv ../rtl/fpga2_top.v tb_fpga2.sv
"$Q/vsim" -c -quiet -nocvg -L altera_mf tb_fpga2 -do "run -all; quit -f" | grep -E "PASS|FAIL|TONG|Error|Fatal"
