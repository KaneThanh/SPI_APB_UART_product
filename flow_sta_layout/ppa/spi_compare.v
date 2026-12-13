// Compare one 56-bit SPI frame at pclk/10, including an optional early CS release.
// All MOSI bits, APB responses and the abort cycle are symbolic. No APB stalls.
module spi_compare(input clk, mosi, abort_frame, pslverr, input [31:0] prdata,
                   output mismatch);
  reg [9:0] cycle = 0;
  reg [3:0] phase = 0;
  reg aborted = 0;
  wire rst_n = cycle >= 3;
  wire cs_n = (cycle < 10) | (cycle >= 575) | aborted;
  wire sclk = (phase >= 5) & (cycle >= 10) & (cycle < 570);
  always @(posedge clk) begin
    cycle <= cycle + 1;
    phase <= (phase == 9) ? 0 : phase + 1;
    aborted <= aborted | abort_frame;
  end

  wire m0, m1, s0, s1, e0, e1, w0, w1;
  wire [11:0] a0, a1;
  wire [3:0] b0, b1;
  wire [31:0] d0, d1;
  spi_ref u_ref(clk, rst_n, cs_n, sclk, mosi, m0, s0, e0, w0, a0, b0, d0, prdata, 1'b1, pslverr);
  spi2apb u_new(clk, rst_n, cs_n, sclk, mosi, m1, s1, e1, w1, a1, b1, d1, prdata, 1'b1, pslverr);
  assign mismatch = rst_n && (({m0,s0,e0} != {m1,s1,e1}) ||
      (s0 && ({w0,a0,b0} != {w1,a1,b1})) || (s0 && w0 && (d0 != d1)));
endmodule
