# Nios V và mọi khối chạy thẳng 50 MHz của board.
create_clock -name CLOCK_50 -period 20.000 [get_ports CLOCK_50]
derive_clock_uncertainty
# JTAG của USB-Blaster (hệ Nios V có debug module, JTAG UART).
create_clock -name altera_reserved_tck -period 100.000 [get_ports altera_reserved_tck]
set_clock_groups -asynchronous -group {altera_reserved_tck}
# Chân ngoài không đồng bộ (nút, công tắc, dây từ FPGA1): đã qua đồng bộ trong thiết kế / PIO đọc mức.
set_false_path -from [get_ports {KEY[*] SW[*] GPIO_IN[*]}]
set_false_path -to   [get_ports {GPIO_OUT[*] LEDR[*] LEDG[*] HEX*}]
