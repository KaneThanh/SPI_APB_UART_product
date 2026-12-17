"""Chạy testbench nhóm (tb/) trên netlist sau layout v4.1 bằng QuestaSim 10.7c.

python -I -X utf8 run_tb_gls.py <none|tt|ss|ff> --pkg DIR [--tb DIR] [--out NAME] [--case ID ...] [--jobs N]
Netlist chỉ có apb_uart và tt_um_hust_apb_uart. Module unit (baud_gen, uart_regs, spi2apb,
apb_uart_core) lấy từ RTL: ca chỉ có DUT unit bị bỏ qua, ca trộn được ghi kind=lai.
"""
import argparse
import csv
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
PKG = None  # --pkg: thư mục chứa apb_uart/ và tt_um_hust_apb_uart/
SRC = REPO / "src"
QUESTA = Path(os.environ.get("QUESTA_BIN", "C:/questasim64_10.7c/win64"))
COND = {"tt": "tt_025C_1v80", "ss": "ss_100C_1v60", "ff": "ff_n40C_1v95"}
GATE = {"apb_env": ("apb_uart", "block_dut/dut"), "spi_env": ("tt_um_hust_apb_uart", "dut")}
UNIT = {"baud_env", "regs_env", "spi_unit_env"}
UNIT_RTL = ["sync_2ff.v", "baud_gen.v", "uart_tx.v", "uart_rx.v", "uart_regs.v",
            "apb_uart_core.v", "spi2apb.v"]
INSTANCE = re.compile(r"^\s*(tb_\w+|\w+_env)\s*(?:#\s*\((.*?)\)\s*)?(\w+)\s*\(", re.M)


def netlist(top):
    return PKG / top / "nl" / f"{top}.nl.v"


def meta_flops(top):
    """Flip-flop đồng bộ tầng 1 (Q nối *meta_q)."""
    text = netlist(top).read_text()
    cells = re.findall(r"^\s*sky130_fd_sc_hd__\w+\s+(\S+)\s*\((.*?)\);", text, re.M | re.S)
    return [name for name, pins in cells if re.search(r"\.Q\([^)]*meta_q", pins)]


def walk(sources, module, path):
    """Trả (DUT cổng mức: [(top, đường dẫn)], số DUT unit) bên dưới module."""
    gates, units = [], 0
    for kind, params, name in INSTANCE.findall(sources[module]):
        here = f"{path}/{name}"
        if kind in GATE and not (params and "CORE(1)" in params.replace(" ", "")):
            top, dut = GATE[kind]
            gates.append((top, f"{here}/{dut}"))
        elif kind in UNIT or kind == "apb_env":
            units += 1
        else:
            sub_gates, sub_units = walk(sources, kind, here)
            gates += sub_gates
            units += sub_units
    return gates, units


def run(cmd, cwd, log, timeout=None):
    with log.open("wb") as handle:
        return subprocess.run([str(c) for c in cmd], cwd=cwd, stdout=handle,
                              stderr=subprocess.STDOUT, timeout=timeout).returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("corner", choices=["none", *COND])
    parser.add_argument("--tb", type=Path, default=REPO / "tb")
    parser.add_argument("--pkg", type=Path, required=True)
    parser.add_argument("--out")
    parser.add_argument("--case", nargs="+")
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()

    global PKG
    PKG = args.pkg.resolve()
    args.tb = args.tb.resolve()
    dirs = [args.tb, *(args.tb / d for d in ("common", "unit", "cases"))]
    tb_files = [p for d in dirs for p in sorted(d.glob("*.sv"))]
    sources = {p.stem: p.read_text(encoding="utf-8") for p in tb_files}
    out = Path.cwd() / "run_tb" / (args.out or args.corner)
    out.mkdir(parents=True, exist_ok=True)

    # compile: cell + netlist, RTL unit, testbench
    defines = (["+define+FUNCTIONAL", "+define+UNIT_DELAY=#1"] if args.corner == "none"
               else ["+define+UNIT_DELAY=#0"])
    cells = PKG / "apb_uart" / "pdk" / "sky130A" / "libs.ref" / "sky130_fd_sc_hd" / "verilog"
    # QuestaSim 10.7c từ chối specify "SHORT => VPWR" của cell lpflow_bleeder_1 (netlist không dùng cell này)
    (out / "cells.v").write_text(re.sub(r"(?m)^\(SHORT => VPWR\).*$", "",
                                        (cells / "sky130_fd_sc_hd.v").read_text()))
    steps = [
        ("vlib", [QUESTA / "vlib", "work"]),
        ("vlog_netlist", [QUESTA / "vlog", "-quiet", "-suppress", "2892,13522", *defines, "-timescale", "1ns/1ps",
                          cells / "primitives.v", out / "cells.v",
                          netlist("apb_uart"), netlist("tt_um_hust_apb_uart")]),
        ("vlog_rtl", [QUESTA / "vlog", "-quiet", "-timescale", "1ns/1ps",
                      *[SRC / f for f in UNIT_RTL]]),
        ("vlog_tb", [QUESTA / "vlog", "-quiet", "-sv", *[f"+incdir+{d}" for d in dirs], *tb_files]),
    ]
    for name, cmd in steps:
        if run(cmd, out, out / f"{name}.log"):
            sys.exit(f"{name} lỗi, xem {out / (name + '.log')}")

    cases = {}
    for module in sources:
        if module.startswith("tb_"):
            parts = module[3:].split("_")
            cases[parts[0].upper() + "-" + (parts[1] if parts[0] != "t" else ".".join(parts[1:]))] = module
    selected = args.case or sorted(cases)
    metas = {top: meta_flops(top) for top, _ in GATE.values()}
    for top, names in metas.items():
        print(f"{top}: tắt timing check {names}")

    def one(case):
        module = cases[case]
        gates, units = walk(sources, module, f"/{module}")
        if not gates:
            return [case, "unit", "", "", "SKIP", 0, "DUT là module con, không có trong netlist"]
        kind = "lai" if units else "gls"
        script = []
        opts = []
        if args.corner != "none":
            cond = COND[args.corner]
            for top, path in gates:
                sdf = PKG / top / "sdf" / f"nom_{cond}" / f"{top}__nom_{cond}.sdf"
                opts += ["-sdftyp", f"{path}={sdf.as_posix()}"]
                script += [f"tcheck_set {{{path}/{n}}} ALL OFF" for n in metas[top]]
        do = out / f"{module}.do"
        do.write_text("\n".join(["onerror {quit -code 1}", *script, "run -all", "quit -code 0"]))
        log = out / f"{module}.log"
        start = time.time()
        try:
            run([QUESTA / "vsim", "-c", "-sv_seed", "1", "-onfinish", "stop", *opts,
                 "-l", f"{module}.transcript", "-wlf", f"{module}.wlf", module,
                 "-do", f"do {module}.do"], out, log, timeout=4 * 3600)
        except subprocess.TimeoutExpired:
            return [case, kind, "", "", "TIMEOUT", 14400, ""]
        text = log.read_text(encoding="utf-8", errors="replace")
        viol = len(re.findall(r"\$(?:setup|hold|setuphold|recovery|removal|recrem|width|period) *\(", text))
        sdf_err = len(re.findall(r"(?m)^# \*\* (?:Error|Fatal).*vsim-SDF|Failed to find", text))
        passed = re.findall(r"(?m)^\s*#?\s*PASS ([HTC]-[\d.]+)\s*$", text) == [case]
        passed = passed and not re.search(r"(?m)^# \*\* Fatal", text) and not viol and not sdf_err
        reason = ""
        if not passed:
            found = re.search(r"(?m)^# \*\* (?:Fatal|Error)[^\n]*(?:\n#(?! \*\*)[^\n]*)?", text)
            reason = " ".join(found[0].replace("# ", " ").split())[:300] if found else "không có dòng PASS"
        return [case, kind, viol, sdf_err, "PASS" if passed else "FAIL", round(time.time() - start), reason]

    rows = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for row in pool.map(one, selected):
            rows.append(row)
            print(*row[:6], row[6][:160], flush=True)
    with (out / "summary.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow(["test", "kind", "timing_viol", "sdf_err", "result", "seconds", "reason"])
        writer.writerows(rows)
    count = {r: sum(row[4] == r for row in rows) for r in ("PASS", "FAIL", "SKIP", "TIMEOUT")}
    print(f"TOTAL {args.corner} {count} -> {out / 'summary.csv'}")


if __name__ == "__main__":
    main()
