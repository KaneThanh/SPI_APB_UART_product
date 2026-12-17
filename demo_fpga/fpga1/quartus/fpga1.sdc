# 50 MHz từ board; PLL tự sinh ràng buộc cho clk25.
create_clock -name CLOCK_50 -period 20.000 [get_ports CLOCK_50]
derive_pll_clocks
derive_clock_uncertainty
# Chân ngoài là tín hiệu không đồng bộ (UART, SPI, nút, công tắc): IP đã đồng bộ bằng 2 FF.
set_false_path -from [get_ports {KEY[*] SW[*] UART_RXD UART_RTS GPIO_IN[*]}]
set_false_path -to   [get_ports {UART_TXD UART_CTS GPIO_OUT[*] LEDG[*] LEDR[*]}]
