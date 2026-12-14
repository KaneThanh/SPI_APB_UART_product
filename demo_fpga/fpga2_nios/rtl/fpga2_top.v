// FPGA2 của demo: Nios V (hệ Platform Designer nios_sys) điều khiển IP UART trên FPGA1 qua SPI.
// File này chỉ là "keo": gán chân board, reset, và kéo dài xung 4 dây SPI để nhìn được trên LED.
module fpga2_top #(
  parameter STRETCH_CYCLES = 2_500_000   // 50 ms ở 50 MHz: xung SPI chỉ dài µs, mắt không thấy
) (
  input  wire        CLOCK_50,
  input  wire [3:0]  KEY,        // KEY3 = reset Nios; KEY0 do firmware dùng (xoá số byte nhận)
  input  wire [17:0] SW,
  output wire [2:0]  GPIO_OUT,   // GPIO[0..2] tới FPGA1: cs_n, sclk, mosi
  input  wire [7:3]  GPIO_IN,    // GPIO[3..7] từ FPGA1: miso, tx_done, rx_done, parity_err, irq
  inout  wire [35:8] GPIO_NC,    // không dùng, thả nổi
  output wire [17:0] LEDR,
  output wire [8:0]  LEDG,
  output wire [6:0]  HEX0, HEX1, HEX2, HEX3, HEX4, HEX5, HEX6, HEX7
);
  // ---------- Reset Nios: KEY3, nhả đồng bộ theo clock ----------
  reg [1:0] rst_sync;
  always @(posedge CLOCK_50 or negedge KEY[3])
    if (!KEY[3]) rst_sync <= 2'b00;
    else         rst_sync <= {rst_sync[0], 1'b1};

  // ---------- Hệ Nios V ----------
  wire        ss_n, sclk, mosi;
  wire [17:0] ledr_pio;
  wire [27:0] hex_lo, hex_hi;
  nios_sys u_sys (
    .clk_clk        (CLOCK_50),
    .reset_reset_n  (rst_sync[1]),
    .spi_MISO       (GPIO_IN[3]),
    .spi_MOSI       (mosi),
    .spi_SCLK       (sclk),
    .spi_SS_n       (ss_n),
    .gpio_in_export (GPIO_IN[7:4]),   // [0] tx_done, [1] rx_done, [2] parity_err, [3] irq (hal.h)
    .ledr_export    (ledr_pio),
    .ledg_export    (LEDG),
    .hex_lo_export  (hex_lo),
    .hex_hi_export  (hex_hi),
    .sw_export      (SW),
    .key_export     (KEY)
  );

  assign GPIO_OUT = {mosi, sclk, ss_n};
  assign GPIO_NC  = {28{1'bz}};

  // ---------- LED: PIO cho mọi bit trừ LEDR[12:9] (hoạt động 4 dây SPI) ----------
  wire [3:0] spi_seen;   // [3] cs_n thấp, [2] sclk, [1] mosi, [0] miso
  wire rst_n = rst_sync[1];
  pulse_stretch #(STRETCH_CYCLES) s_cs   (.clk(CLOCK_50), .rst_n(rst_n), .in(~ss_n),      .out(spi_seen[3]));
  pulse_stretch #(STRETCH_CYCLES) s_sclk (.clk(CLOCK_50), .rst_n(rst_n), .in(sclk),       .out(spi_seen[2]));
  pulse_stretch #(STRETCH_CYCLES) s_mosi (.clk(CLOCK_50), .rst_n(rst_n), .in(mosi),       .out(spi_seen[1]));
  pulse_stretch #(STRETCH_CYCLES) s_miso (.clk(CLOCK_50), .rst_n(rst_n), .in(GPIO_IN[3]), .out(spi_seen[0]));
  assign LEDR = {ledr_pio[17:13], spi_seen, ledr_pio[8:0]};

  // ---------- HEX: firmware đã đảo mức (đoạn sáng = 0), nối thẳng ----------
  assign {HEX3, HEX2, HEX1, HEX0} = hex_lo;
  assign {HEX7, HEX6, HEX5, HEX4} = hex_hi;

  wire unused = &{1'b0, ledr_pio[12:9]};   // 4 bit này do pulse_stretch lái, không lấy từ PIO
endmodule

// Giữ out = 1 trong N chu kỳ sau lần cuối in = 1. in có thể đến từ board khác (miso) nên qua 2 FF trước.
// Reset (KEY3) đưa đèn về tắt rõ ràng khi bật nguồn.
module pulse_stretch #(parameter N = 2_500_000) (input wire clk, input wire rst_n, input wire in, output wire out);
  reg [1:0]  sync;
  reg [31:0] cnt;
  always @(posedge clk or negedge rst_n)
    if (!rst_n) begin
      sync <= 2'b00;
      cnt  <= 32'd0;
    end else begin
      sync <= {sync[0], in};
      cnt  <= sync[1] ? N : (cnt != 0 ? cnt - 1 : 0);
    end
  assign out = (cnt != 0);
endmodule
