# =============================================================================
# flow_sta_layout/Makefile - APB-UART implementation flow: lint -> synthesis -> pre-layout STA -> LEC
# -> layout (LibreLane through Tiny Tapeout tt_tool) -> post-layout STA -> LEC -> GLS -> sign-off.
# Rules: docs/sta/STA_toi_uu_DC_ICC.md. How to run: README.md in this folder.
#
#   make help                                   list targets
#   make all          [TOP=...]                 lint, synth, sta_all, lec_syn
#   make lint                                   Verilator -Wall on both tops
#   make synth        [TOP=...]                 Yosys netlist -> out/<TOP>/synth/
#   make sta          [TOP=...] [CORNER=ss]     pre-layout STA, ideal clock -> out/<TOP>/sta/pre_<CORNER>/
#   make sta_all      [TOP=...]                 pre-layout STA at tt, ss, ff
#   make lec_syn      [TOP=...]                 eqy: RTL == Yosys netlist
#   make harden                                 LibreLane through tt_tool (as in GitHub Actions)
#   make harden_apb                             LibreLane on apb_uart alone (GLS netlist only)
#   make sta_post     [TOP=...] [RUN=...]       post-layout STA: ss+max SPEF, tt+nom, ff+min SPEF
#   make lec_pnr      [TOP=...] [RUN=...]       eqy: RTL == layout netlist
#   make gls          GLS_CORNER=... TB_TOP=... TB_DUT=... TB_FILES="..."
#   make metrics      [RUN=...]                 sign-off table from LibreLane metrics.json
#   make signoff                                sta_post + lec_pnr + metrics
#   make clean
#
# TOP: tt_um_hust_apb_uart (default, taped out) or apb_uart (APB top, for STA/LEC/GLS only).
# synth/synth.tcl, sta/sta.tcl and constraints/tt_wrapper.sdc are copies of the student kit
# (apb-uart-sta-layout-sinh-vien_2026-11-20/public-tests/sta): keep them identical.
# Environment: LibreLane 3.0.14 nix-shell (yosys, sta, eqy, verilator), PDK_ROOT with sky130A.
# =============================================================================
SHELL     := /bin/bash
ROOT      := $(abspath ..)
PDK_ROOT  ?= $(HOME)/.ciel
PDK       ?= sky130A
# Same open_pdks version LibreLane 3.0.14 pins (librelane/pdk_hashes.yaml), whatever `ciel enable` chose.
PDK_HASH  ?= 8afc8346a57fe1ab7934ba5a6056ea8b43078e71
SKY130A   ?= $(PDK_ROOT)/ciel/sky130/versions/$(PDK_HASH)/$(PDK)
PDK_HD    ?= $(SKY130A)/libs.ref/sky130_fd_sc_hd
DU_DIR    ?= $(SKY130A)/libs.tech/openlane/sky130_fd_sc_hd
LIB_tt    ?= $(PDK_HD)/lib/sky130_fd_sc_hd__tt_025C_1v80.lib
LIB_ss    ?= $(PDK_HD)/lib/sky130_fd_sc_hd__ss_100C_1v60.lib
LIB_ff    ?= $(PDK_HD)/lib/sky130_fd_sc_hd__ff_n40C_1v95.lib
YOSYS     ?= yosys
STA       ?= sta
VERILATOR ?= verilator
LIBRELANE ?= librelane
# Disable both project steps with CLOCK_ROOT_SPLIT=0. Since v3.0 the slew ECO is off by default
# (EXTRA_EXCLUDED_CELLS removes the weak drivers); SELECTIVE_UPSIZING=1 reproduces v2.3 with its config.
CLOCK_ROOT_SPLIT ?= 1
SELECTIVE_UPSIZING ?= 0
ifeq ($(CLOCK_ROOT_SPLIT),1)
LAYOUT_PLUGIN_ENV = SELECTIVE_UPSIZING=$(SELECTIVE_UPSIZING) PYTHONPATH="$(CURDIR)$${PYTHONPATH:+:$$PYTHONPATH}"
endif

# ---- design --------------------------------------------------------------------------------------
CORE_SRC  := $(addprefix $(ROOT)/src/,sync_2ff.v baud_gen.v uart_tx.v uart_rx.v uart_regs.v apb_uart_core.v)
APB_SRC   := $(CORE_SRC) $(ROOT)/src/apb_uart.v
TT_SRC    := $(CORE_SRC) $(ROOT)/src/spi2apb.v $(ROOT)/src/tt_um_hust_apb_uart.v

TOP       ?= tt_um_hust_apb_uart
ifeq ($(TOP),apb_uart)
SRCS      := $(APB_SRC)
SDC       := constraints/apb_uart.sdc
RUN       ?= $(lastword $(sort $(wildcard librelane_apb_uart/runs/*)))
else
SRCS      := $(TT_SRC)
SDC       := constraints/tt_wrapper.sdc
TT_REPO   ?= $(ROOT)
TT_VENV   ?= $(ROOT)/.venv-tt
RUN       ?= $(TT_REPO)/runs/wokwi
endif
CORNER    ?= ss
O         := out/$(TOP)
NL        := $(O)/synth/$(TOP).v

# ---- after layout -------------------------------------------------------------------------------
PNR_NL    = $(RUN)/final/nl/$(TOP).nl.v
SPEF_DIR  = $(RUN)/final/spef

export PDK_ROOT PDK

.PHONY: help all lint pdk_check synth sta sta_all lec_syn harden harden_apb \
        sta_post lec_pnr gls metrics signoff clean

help:
	@sed -n '2,24p' Makefile | sed 's/^# \{0,1\}//'

all: lint synth sta_all lec_syn

# ---- 1. lint (gate G2) ---------------------------------------------------------------------------
lint:
	@mkdir -p out/lint
	$(VERILATOR) --lint-only -Wall --top-module apb_uart $(APB_SRC) 2>&1 | tee out/lint/apb_uart.log
	$(VERILATOR) --lint-only -Wall --top-module tt_um_hust_apb_uart $(TT_SRC) 2>&1 | tee out/lint/tt_um.log
	@! grep -h "%Warning\|%Error" out/lint/*.log && echo "LINT PASS: 0 %Warning"

# ---- 2. synthesis ---------------------------------------------------------------------------------
DU_FILES  ?= $(DU_DIR)/no_synth.cells $(DU_DIR)/drc_exclude.cells
pdk_check:
	@for f in $(DU_FILES) $(LIB_tt); do test -f $$f || { echo "missing $$f: install the PDK with: ciel enable --pdk-family sky130 $(PDK_HASH) (README section 1)"; exit 2; }; done

out/dont_use.txt: $(wildcard $(DU_FILES))
	@mkdir -p out
	cat $(DU_FILES) | sed -E 's/#.*//; s/[[:space:]]+//g' | grep -v '^$$' | LC_ALL=C sort -u > $@

synth: pdk_check out/dont_use.txt
	@mkdir -p $(O)/synth
	TOP=$(TOP) LIB=$(LIB_tt) DONT_USE=$(abspath out/dont_use.txt) OUT_V=$(NL) SRCS="$(SRCS)" \
	  $(YOSYS) -q -l $(O)/synth/synth.log -c synth/synth.tcl
	@grep -E "Chip area|cells$$" $(O)/synth/$(TOP).stat.txt | tail -2

# ---- 3. pre-layout STA: ideal clock, zero wire load -------------------------------------------
sta:
	@test -f $(NL) || { echo "missing $(NL): run make synth first"; exit 2; }
	@test -n "$(LIB_$(CORNER))" || { echo "CORNER must be tt, ss or ff"; exit 2; }
	TOP=$(TOP) NETLIST=$(NL) SDC=$(SDC) LIB=$(LIB_$(CORNER)) CORNER=$(CORNER) OUT=$(O)/sta/pre_$(CORNER) \
	  $(STA) -no_splash -exit sta/sta.tcl > $(O)/sta_pre_$(CORNER).log 2>&1 \
	  || { tail -20 $(O)/sta_pre_$(CORNER).log; exit 1; }
	@cat $(O)/sta/pre_$(CORNER)/summary.txt

sta_all:
	@for c in ss tt ff; do $(MAKE) --no-print-directory sta TOP=$(TOP) CORNER=$$c || exit 1; done

# ---- 4. LEC after synthesis (gate G6) -----------------------------------------------------------
lec_syn:
	@test -f $(NL) || { echo "missing $(NL): run make synth first"; exit 2; }
	bash lec/run_eqy.sh $(TOP) $(NL) $(O)/lec/syn $(SRCS)

# ---- 5. layout -------------------------------------------------------------------------------
# The repository root is the TT project (info.yaml, src/); tt/ = tt-support-tools, cloned locally, not committed.
harden:
	@test -x $(TT_REPO)/tt/tt_tool.py || { echo "missing $(TT_REPO)/tt: clone tt-support-tools there (README.md)"; exit 2; }
	@test -f $(TT_VENV)/bin/activate || { echo "missing $(TT_VENV): create the tt_tool venv (README.md)"; exit 2; }
	cd $(TT_REPO) && . $(TT_VENV)/bin/activate && ./tt/tt_tool.py --create-user-config && $(LAYOUT_PLUGIN_ENV) ./tt/tt_tool.py --harden --no-docker

harden_apb:
	$(LAYOUT_PLUGIN_ENV) $(LIBRELANE) --pdk-root $(PDK_ROOT) librelane_apb_uart/config.json

# ---- 6. post-layout STA: extracted RC; sta_post.tcl sets propagated clocks when SPEF is given ----
# setup at the slow corner with max RC, hold at the fast corner with min RC, tt for power.
sta_post:
	@test -f $(PNR_NL) || { echo "missing $(PNR_NL): run the layout first (RUN=$(RUN))"; exit 2; }
	@mkdir -p $(O)/sta
	@set -e; for c in ss:max tt:nom ff:min; do \
	  lc=$${c%%:*}; rc=$${c##*:}; \
	  case $$lc in ss) lib=$(LIB_ss);; tt) lib=$(LIB_tt);; ff) lib=$(LIB_ff);; esac; \
	  spef=$(SPEF_DIR)/$$rc/$(TOP).$$rc.spef; test -f $$spef || { echo "missing $$spef"; exit 2; }; \
	  OPENLANE_SDC_IDEAL_CLOCKS=0 TOP=$(TOP) NETLIST=$(PNR_NL) SPEF=$$spef SDC=$(SDC) LIB=$$lib \
	    CORNER=$$lc OUT=$(O)/sta/post_$${lc}_$$rc \
	    $(STA) -no_splash -exit sta/sta_post.tcl > $(O)/sta_post_$${lc}_$$rc.log 2>&1 \
	    || { tail -20 $(O)/sta_post_$${lc}_$$rc.log; exit 1; }; \
	  echo "== post $$lc $$rc"; cat $(O)/sta/post_$${lc}_$$rc/summary.rpt; \
	done

lec_pnr:
	@test -f $(PNR_NL) || { echo "missing $(PNR_NL): run the layout first"; exit 2; }
	bash lec/run_eqy.sh $(TOP) $(PNR_NL) $(O)/lec/pnr $(SRCS)

# ---- 7. gate-level simulation (testbench supplied by verification) ------------------------------
GLS_CORNER ?= tt
gls:
	@test -n "$(TB_TOP)" -a -n "$(TB_DUT)" -a -n "$(TB_FILES)" || { echo "set TB_TOP, TB_DUT, TB_FILES"; exit 2; }
	NETLIST=$(PNR_NL) SDF_DIR=$(RUN)/final/sdf TOP=$(TOP) \
	  bash gls/run_gls.sh $(GLS_CORNER) $(TB_TOP) $(TB_DUT) $(TB_FILES)

# ---- 8. sign-off ------------------------------------------------------------------------------
metrics:
	@mkdir -p $(O)
	python3 signoff/collect_metrics.py $(RUN) --md $(O)/metrics.md

signoff: sta_post lec_pnr metrics

clean:
	rm -rf out
