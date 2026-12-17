# LibreLane default constraints, plus a minimum input delay on the APB pins.
# GLS drives APB right at the pclk edge. The default 8 ns is also used for hold, which hides that race.
# 0.25 ns cancels the 0.25 ns hold uncertainty: hold is checked for inputs that change at the edge.
source $::env(SCRIPTS_DIR)/base.sdc
set_input_delay -min 0.25 -clock [get_clocks pclk] [get_ports {psel penable pwrite paddr[*] pstrb[*] pwdata[*]}]
