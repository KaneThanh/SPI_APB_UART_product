read_liberty $::env(LIB)
read_verilog $::env(NETLIST)
link_design tt_um_hust_apb_uart
read_sdc constraints/tt_wrapper.sdc
read_vcd -scope workload/dut activity.vcd
report_power -digits 6
