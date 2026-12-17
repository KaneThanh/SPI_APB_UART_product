# 50 MHz từ board; PLL tự sinh ràng buộc cho clk25.
create_clock -name CLOCK_50 -period 20.000 [get_ports CLOCK_50]
derive_pll_clocks
derive_clock_uncertainty
# Chân ngoài đều không đồng bộ (UART, SPI, nút, công tắc): IP đã đồng bộ bằng 2 FF.
set_false_path -from [get_ports {KEY0 SW0 FT_TXD SPI_CS_N SPI_SCLK SPI_MOSI}]
set_false_path -to   [get_ports {FT_RXD FT_CTS SPI_MISO TX_DONE RX_DONE PARITY_ERR IRQ LEDG[*] LEDR[*]}]
