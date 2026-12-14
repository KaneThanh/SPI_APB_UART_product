// Chỉ dùng cho verilator lint: altpll là khối của Intel, verilator không có.
module fpga1_pll (input wire inclk, output wire clk25, output wire locked);
  assign clk25 = inclk;
  assign locked = 1'b1;
endmodule
