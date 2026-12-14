// Fractional tick generator: k-th tick after clr is k*div_int + floor(k*div_frac/16) cycles later.
// div_int must be >= 1 (rejected upstream). clr must come before the first en.
module baud_gen
  (input pclk,
   input clr,
   input en,
   input [11:0] div_int, input [3:0] div_frac,
   output tick);
  reg [11:0] cnt_q;
  reg [3:0]  acc_q;
  wire [4:0]  acc_sum = {1'b0, acc_q} + {1'b0, div_frac};
  wire        carry   = acc_sum[4];                    // acc + div_frac >= 16
  wire [11:0] next_cnt = cnt_q + 12'd1;
  // Compare in parallel. The zero guard preserves the old 13-bit underflow case.
  assign tick = en & (carry ? (cnt_q == div_int)
                            : ((cnt_q == (div_int - 12'd1)) & (|div_int)));

  // no reset: every user asserts clr before en (TX at the start bit, RX at the start edge), and tick is 0 while en = 0
  always @(posedge pclk)
    if (clr) begin
      cnt_q <= 12'd0;
      acc_q <= 4'd0;
    end else if (en) begin
      if (tick) begin
        cnt_q <= 12'd0;
        acc_q <= acc_sum[3:0];
      end else
        cnt_q <= next_cnt;
    end
endmodule
