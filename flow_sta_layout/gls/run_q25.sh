#!/bin/bash
# GLS apb_uart sau layout trên Questa FSE 25.1 (Windows, Git Bash).
# Dùng: bash run_q25.sh <none|tt|ss|ff> <public|hidden> [seed] [mã test...]
# Chạy lại cùng lệnh sẽ bỏ qua test đã PASS (FRESH=1 để làm từ đầu).
# License Starter chỉ cho MỘT vsim tại một thời điểm: không chạy song song.
# PKG=<gói netlist>, mặc định ./pkg
# Kết quả: run_q25/<corner>_<suite>_<seed>/{summary.csv,<mã>/sim.log}
HERE=$(cd "$(dirname "$0")" && pwd)
# PKG: gói netlist sau layout (apb_uart.nl.v, sdf/, pdk/); không commit
PKG=$(cd "${PKG:-$HERE/pkg}" 2>/dev/null && pwd) || { echo "thiếu gói netlist: đặt PKG=<thư mục>"; exit 2; }
TB=${TB:-$HERE/../../pub_hid_tb}
Q=${QUESTA_BIN:-/d/Questa25.1/qts25/questa_fse/win64}
C=$1; SUITE=$2; SEED=${3:-1}; shift $(( $# < 3 ? $# : 3 ))
case $C in none) COND= ;; tt) COND=tt_025C_1v80 ;; ss) COND=ss_100C_1v60 ;; ff) COND=ff_n40C_1v95 ;; *) echo "corner: none|tt|ss|ff"; exit 2 ;; esac
case $SUITE in public) F=files.f ;; hidden) F=files_hidden.f ;; *) echo "suite: public|hidden"; exit 2 ;; esac
TESTS=${*:-$(grep -vE '^\s*(#|$)' "$TB/suites/$SUITE.txt" | tr -d '\r')}
OUT=$HERE/run_q25/${C}_${SUITE}_$SEED; [ -n "$FRESH" ] && rm -rf "$OUT"; mkdir -p "$OUT"; rm -rf "$OUT/work"
W=$(cd "$OUT" && pwd -W)/work; P=$(cd "$PKG" && pwd -W)
"$Q/vlib" "$W" > /dev/null || exit 2

# 1) cell sky130 + netlist (có SDF: giữ khối specify, không đặt FUNCTIONAL)
if [ $C = none ]; then DEF="+define+FUNCTIONAL +define+UNIT_DELAY=#1"; else DEF="+define+UNIT_DELAY=#0"; fi
V=$P/pdk/sky130A/libs.ref/sky130_fd_sc_hd/verilog
"$Q/vlog" -quiet -suppress 2892,13522 -work "$W" $DEF -timescale 1ns/1ps "$V/primitives.v" "$V/sky130_fd_sc_hd.v" "$P/apb_uart.nl.v" \
  > "$OUT/vlog_netlist.log" 2>&1 || { tail -20 "$OUT/vlog_netlist.log"; exit 1; }
# 2) testbench, cùng cờ với regress_win.sh
(cd "$TB" && "$Q/vlog" -sv -mfcu -quiet -work "$W" -timescale 1ns/1ps -f $F) > "$OUT/vlog_tb.log" 2>&1 \
  || { tail -20 "$OUT/vlog_tb.log"; exit 1; }
"$Q/vopt" -quiet -work "$W" +acc -suppress 2685,2718 tb_top -o tb_opt > "$OUT/vopt.log" 2>&1 \
  || { tail -20 "$OUT/vopt.log"; exit 1; }

# 3) tắt timing check ở flip-flop đồng bộ tầng 1 (Q nối *meta_q)
: > "$OUT/tc.do"
SDF=()
if [ $C != none ]; then
  SDF=(-sdftyp "/tb_top/dut=$P/sdf/nom_$COND/apb_uart__nom_$COND.sdf")
  awk '/^[ \t]*sky130_fd_sc_hd__[a-z0-9_]+[ \t]+[^ \t(]+/{inst=$2; ok=1}
       ok && /\.Q\(.*meta_q/{print "tcheck_set {/tb_top/dut/" inst "} ALL OFF"; ok=0}
       /\);[ \t]*$/{ok=0}' "$PKG/apb_uart.nl.v" > "$OUT/tc.do"
  echo "meta_q flops tắt timing check: $(wc -l < "$OUT/tc.do")"
fi
TCDO=$(cd "$OUT" && pwd -W)/tc.do

export MSYS2_ARG_CONV_EXCL=/tb_top
# 4) chạy
[ -f "$OUT/summary.csv" ] || echo "test,seed,errors_tb,timing_viol,sdf_err,result,seconds" > "$OUT/summary.csv"
sed -i '/,FAIL,/d' "$OUT/summary.csv"   # test FAIL được chạy lại
np=0; nf=0
for t in $TESTS; do
  if grep -q "^$t,.*,PASS," "$OUT/summary.csv"; then np=$((np+1)); continue; fi
  d=$OUT/$t; mkdir -p "$d"; echo 2 > "$d/sim.status"; ts=$(date +%s)
  (cd "$d" && "$Q/vsim" -c -quiet -nocvg -suppress 2685,2718 "${SDF[@]}" -lib "$W" tb_opt +TEST=$t +SEED=$SEED \
     -do "onfinish stop; do {$TCDO}; run -all; quit -code [exec cat sim.status]" > sim.log 2>&1)
  rc=$?; sec=$(( $(date +%s) - ts ))
  er=$(sed -nE 's/^# (PASS|FAIL) [^ ]+ checks=[0-9]+ errors=([0-9]+).*/\2/p' "$d/sim.log" | tail -1)
  tv=$(grep -cE '\$(setup|hold|setuphold|recovery|removal|recrem|width|period) *\(' "$d/sim.log")
  se=$(grep -cE '^# \*\* (Error|Fatal).*vsim-SDF|Failed to find' "$d/sim.log")
  if [ $rc -eq 0 ] && grep -qE "^# PASS $t( |$)" "$d/sim.log" && ! grep -qE "^# (\*\* Fatal|FAIL)" "$d/sim.log" \
     && [ $tv -eq 0 ] && [ $se -eq 0 ]; then res=PASS; np=$((np+1)); else res=FAIL; nf=$((nf+1)); fi
  echo "$t,$SEED,$er,$tv,$se,$res,$sec" >> "$OUT/summary.csv"
  printf '%-7s %-4s err=%s viol=%s sdf=%s %ss\n' $t $res "${er:--}" $tv $se $sec
done
echo "TOTAL $C $SUITE PASS=$np FAIL=$nf -> $OUT/summary.csv"
[ $nf -eq 0 ]
