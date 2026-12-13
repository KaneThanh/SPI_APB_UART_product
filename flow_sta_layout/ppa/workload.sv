`timescale 1ns/1ps
// Fixed 25 MHz loopback workload for mapped TT netlists. Sample SPI at 2.5 MHz.
module workload;
  reg clk = 0, rst_n = 0, cs_n = 1, sclk = 0, mosi = 0;
  wire [7:0] pins, uio_out, uio_oe;
  wire [7:0] inputs = {3'd0, mosi, sclk, cs_n, 1'b0, pins[0]};
  tt_um_hust_apb_uart dut(inputs, pins, 8'd0, uio_out, uio_oe, 1'b1, clk, rst_n);
  always #20 clk = ~clk;

  task automatic frame(input [7:0] cmd, input [31:0] data, input [31:0] reply,
                       input [7:0] status, input integer count);
    reg [55:0] stream, result;
    integer i;
    begin
      stream = {cmd, 8'd0, data, 8'd0};
      result = 0;
      cs_n = 0;
      for (i = 0; i < count; i = i + 1) begin
        mosi = stream[55-i];
        repeat (5) @(negedge clk);
        result[55-i] = pins[2];
        sclk = 1;
        repeat (5) @(negedge clk);
        sclk = 0;
      end
      repeat (5) @(negedge clk);
      cs_n = 1;
      mosi = 0;
      repeat (10) @(negedge clk);
      if (result !== {16'd0, reply, status} || pins[2] !== 0)
        $fatal(1, "cmd %h got %h expected %h", cmd, result, {16'd0, reply, status});
    end
  endtask

  task automatic loopback(input [7:0] value);
    begin
      frame(8'h80, {24'hc3a501, value}, 0, 0, 56);
      frame(8'h83, 1, 0, 0, 56);
      repeat (2200) @(negedge clk);
      frame(4, 0, 3, 0, 56);
      frame(1, 0, value, 0, 56);
      if (pins[4] !== 0) $fatal(1, "RXDATA read did not clear rx_done");
    end
  endtask

  initial begin
    $dumpfile("activity.vcd");
    $dumpvars(0, dut);
    repeat (10) @(negedge clk);
    rst_n = 1;
    repeat (10) @(negedge clk);
    frame(8'h85, 32'hdeadbeef, 0, 0, 47); // abort before write
    frame(8'h95, 32'hdeadbeef, 0, 2, 56); // invalid command
    frame(7, 0, 0, 1, 56);                // invalid register
    frame(8'h85, 32'hf000, 0, 1, 56);     // E5
    frame(5, 0, 32'h900d, 0, 56);
    frame(8'h82, 3, 0, 0, 56);           // 8N1
    loopback(8'ha5);
    loopback(8'h00);
    loopback(8'hff);
    loopback(8'h3c);
    $display("PASS");
    $finish;
  end
endmodule
