// Chỉ dùng mô phỏng: thay hệ Platform Designer nios_sys bằng các thanh ghi testbench lái trực tiếp.
// Cổng đặt tên giống hệt hệ thật (Platform Designer: <tên export>_<tín hiệu>), nên fpga2_top không đổi.
/* verilator lint_off UNUSEDSIGNAL */   // stub chỉ để mô phỏng: cổng vào cố ý không dùng
module nios_sys (
  input  wire        clk_clk,
  input  wire        reset_reset_n,
  input  wire        spi_MISO,
  output reg         spi_MOSI   = 0,
  output reg         spi_SCLK   = 0,
  output reg         spi_SS_n   = 1,
  input  wire [3:0]  gpio_in_export,
  output reg  [17:0] ledr_export   = 0,
  output reg  [8:0]  ledg_export   = 0,
  output reg  [27:0] hex_lo_export = 0,
  output reg  [27:0] hex_hi_export = 0,
  input  wire [17:0] sw_export,
  input  wire [3:0]  key_export
);
endmodule
