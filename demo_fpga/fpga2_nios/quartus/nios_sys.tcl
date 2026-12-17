# Dựng hệ Platform Designer nios_sys bằng script (sinh lại được, không phải bấm GUI).
# Chạy: qsys-script --script=nios_sys.tcl  -> nios_sys.qsys; rồi qsys-generate nios_sys.qsys --synthesis=VERILOG
# Tên thành phần phải khớp firmware/hal_niosv.c (system.h sinh ra <TÊN>_BASE).
package require -exact qsys 18.0
create_system nios_sys
set_project_property DEVICE_FAMILY "Cyclone IV E"
set_project_property DEVICE EP4CE115F29C7

# ---------- Clock 50 MHz + reset (export ra fpga2_top: clk_clk, reset_reset_n) ----------
add_instance clk_0 clock_source
set_instance_parameter_value clk_0 clockFrequency 50000000
set_instance_parameter_value clk_0 clockFrequencyKnown true
set_instance_parameter_value clk_0 resetSynchronousEdges DEASSERT
set_interface_property clk EXPORT_OF clk_0.clk_in
set_interface_property reset EXPORT_OF clk_0.clk_in_reset

# ---------- CPU và bộ nhớ ----------
add_instance cpu intel_niosv_m
set_instance_parameter_value cpu resetSlave Absolute
set_instance_parameter_value cpu resetOffset 0x00000000   ;# chạy từ đầu onchip_ram

add_instance onchip_ram altera_avalon_onchip_memory2
set_instance_parameter_value onchip_ram memorySize 65536   ;# 64 KiB đủ cho firmware + HAL
set_instance_parameter_value onchip_ram dataWidth 32
set_instance_parameter_value onchip_ram initMemContent false ;# .elf nạp qua JTAG (niosv-download)

add_instance jtag_uart_0 altera_avalon_jtag_uart

# ---------- SPI master tới FPGA1: mode 0, 28 bit (khung 56 bit = 2 từ, xem firmware/spi28.h), MSB trước, 2,5 MHz = pclk/10, mức tối đa spec cho phép ----------
# 50 MHz / 20 = đúng 2,5 MHz -> khung 56 bit 22,4 µs. (Bản cũ 2 MHz ra thật 1,923 MHz: khung 29,1 µs, 3 khung > 1 ký tự 115200.)
add_instance spi_0 altera_avalon_spi
set_instance_parameter_value spi_0 masterSPI true
set_instance_parameter_value spi_0 numberOfSlaves 1
set_instance_parameter_value spi_0 dataWidth 28
set_instance_parameter_value spi_0 lsbOrderedFirst false
set_instance_parameter_value spi_0 clockPolarity 0
set_instance_parameter_value spi_0 clockPhase 0
set_instance_parameter_value spi_0 targetClockRate 2500000
set_interface_property spi EXPORT_OF spi_0.external

# ---------- PIO: tên, độ rộng, hướng, tên export ----------
proc add_pio {name width dir export} {
    add_instance $name altera_avalon_pio
    set_instance_parameter_value $name width $width
    set_instance_parameter_value $name direction $dir
    set_interface_property $export EXPORT_OF $name.external_connection
}
add_pio pio_gpio_in 4  Input  gpio_in   ;# tx_done, rx_done, parity_err, irq từ FPGA1
add_pio pio_ledr    18 Output ledr
add_pio pio_ledg    9  Output ledg
add_pio pio_hex_lo  28 Output hex_lo    ;# HEX3..HEX0, 7 bit mỗi số
add_pio pio_hex_hi  28 Output hex_hi    ;# HEX7..HEX4
add_pio pio_sw      18 Input  sw
add_pio pio_key     4  Input  key

# ---------- Clock, reset cho mọi khối ----------
set slaves {onchip_ram.s1 jtag_uart_0.avalon_jtag_slave spi_0.spi_control_port
            pio_gpio_in.s1 pio_ledr.s1 pio_ledg.s1 pio_hex_lo.s1 pio_hex_hi.s1 pio_sw.s1 pio_key.s1}
foreach inst {cpu onchip_ram jtag_uart_0 spi_0 pio_gpio_in pio_ledr pio_ledg pio_hex_lo pio_hex_hi pio_sw pio_key} {
    # onchip_ram đặt tên cổng khác (clk1, reset1); Tcl của qsys-script không có toán tử ?: cho chuỗi
    if {[string equal $inst onchip_ram]} { set clk_if clk1; set rst_if reset1 } else { set clk_if clk; set rst_if reset }
    add_connection clk_0.clk $inst.$clk_if
    add_connection clk_0.clk_reset $inst.$rst_if
}

# ---------- Bus: data_manager tới mọi slave; instruction_manager tới RAM; cả hai tới debug ----------
foreach s $slaves { add_connection cpu.data_manager $s }
add_connection cpu.data_manager cpu.timer_sw_agent
add_connection cpu.data_manager cpu.dm_agent
add_connection cpu.instruction_manager onchip_ram.s1
add_connection cpu.instruction_manager cpu.dm_agent

# ---------- Ngắt (firmware đọc thanh ghi trực tiếp, nối để HAL không cảnh báo) ----------
add_connection cpu.platform_irq_rx jtag_uart_0.irq
set_connection_parameter_value cpu.platform_irq_rx/jtag_uart_0.irq irqNumber 0
add_connection cpu.platform_irq_rx spi_0.irq
set_connection_parameter_value cpu.platform_irq_rx/spi_0.irq irqNumber 1

# ---------- Địa chỉ: RAM ở 0 (khớp reset vector), còn lại tự xếp ----------
set_connection_parameter_value cpu.data_manager/onchip_ram.s1 baseAddress 0x00000000
set_connection_parameter_value cpu.instruction_manager/onchip_ram.s1 baseAddress 0x00000000
lock_avalon_base_address onchip_ram.s1
auto_assign_system_base_addresses

save_system nios_sys.qsys
