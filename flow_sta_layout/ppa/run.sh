#!/usr/bin/env bash
# Compare the v1.0 RTL with the working tree or a subset of the v2 changes.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
work=$(mktemp -d)
echo "PPA experiment in $work"
cd "$work"
mkdir -p base/flow_sta_layout
git -C "$root" archive fc44791dea6412bf15254471e84f7d582bbd6a9c src | tar -x -C base
cp -R "$root/flow_sta_layout"/{Makefile,synth,sta,constraints,lec} base/flow_sta_layout/
cp -R base candidate
if [[ $# == 0 || ( $# == 1 && $1 == all ) ]]; then
  cp -R "$root/src/." candidate/src/
else
  for change in "$@"; do
    case "$change" in
      spi2apb|uart_regs|baud_gen) patch --batch --forward -d candidate -p1 < "$here/$change.patch" ;;
      *) echo "Expected spi2apb, uart_regs or baud_gen" >&2; exit 2 ;;
    esac
  done
fi

cp "$here/spi_compare.v" .
yosys -q -l core.log -s "$here/core.ys"
grep 'Equivalence successfully proven' core.log
yosys -q -l spi.log -s "$here/spi.ys"
grep 'SAT proof finished' spi.log

# Resolve the same PDK for synthesis, functional cell models and power.
export PDK_ROOT=${PDK_ROOT:-$HOME/.ciel}
export SKY130A=${SKY130A:-$PDK_ROOT/ciel/sky130/versions/8afc8346a57fe1ab7934ba5a6056ea8b43078e71/sky130A}
hd="$SKY130A/libs.ref/sky130_fd_sc_hd"
export LIB="$hd/lib/sky130_fd_sc_hd__tt_025C_1v80.lib"
top=tt_um_hust_apb_uart
for variant in base candidate; do
  echo "Measuring $variant"
  (
    cd "$variant/flow_sta_layout"
    make -s lint
    for design in "$top" apb_uart; do
      make -s -j1 synth sta_all TOP="$design" | tee "$design.log"
    done
    export NETLIST="out/$top/synth/$top.v"
    iverilog -g2012 -s workload -DFUNCTIONAL '-DUNIT_DELAY=#1' -o sim \
      "$here/workload.sv" "$hd/verilog/primitives.v" "$hd/verilog/sky130_fd_sc_hd.v" "$NETLIST"
    vvp sim
    sta -no_splash -exit "$here/power.tcl" | tee power.log
    grep -q '^Total ' power.log
  )
done
