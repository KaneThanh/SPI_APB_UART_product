// Testbench phần cứng FPGA2 theo TESTPLAN_HW.md mức A (A1..A8) và B (B1..B3). Viết trước fpga2_top.
// Hai board nối dây như thật: GPIO[0..2] FPGA2 -> FPGA1, GPIO[3..7] FPGA1 -> FPGA2.
// Hệ Nios thay bằng nios_sys_stub.sv; testbench lái thanh ghi của stub (u2.u_sys.*) như CPU.
`timescale 1ns/1ps
module tb_fpga2;
  logic clk = 0; always #10 clk = ~clk;        // CLOCK_50 cho cả 2 board

  // ---------- FPGA1 (IP thật) ----------
  logic key1_0 = 0, uart_rxd = 1;
  wire  uart_txd, uart_cts;
  wire [2:0] link_spi;                         // GPIO[0..2]: cs_n, sclk, mosi
  wire [7:3] link_back;                        // GPIO[3..7]: miso, tx_done, rx_done, parity_err, irq
  wire [35:8] nc1, nc2;
  wire [8:0] ledg1; wire [17:0] ledr1;
  fpga1_top u1 (.CLOCK_50(clk), .KEY({3'b111, key1_0}), .SW(18'd0),
                .UART_RXD(uart_rxd), .UART_TXD(uart_txd), .UART_RTS(1'b0), .UART_CTS(uart_cts),
                .GPIO_IN(link_spi), .GPIO_OUT(link_back), .GPIO_NC(nc1), .LEDG(ledg1), .LEDR(ledr1));

  // ---------- FPGA2 (đang kiểm) ----------
  logic [3:0] key2 = 4'hF; logic [17:0] sw2 = 0;
  wire [17:0] ledr; wire [8:0] ledg;
  wire [6:0] hex0, hex1, hex2, hex3, hex4, hex5, hex6, hex7;
  fpga2_top u2 (.CLOCK_50(clk), .KEY(key2), .SW(sw2),
                .GPIO_OUT(link_spi), .GPIO_IN(link_back), .GPIO_NC(nc2),
                .LEDR(ledr), .LEDG(ledg),
                .HEX0(hex0), .HEX1(hex1), .HEX2(hex2), .HEX3(hex3),
                .HEX4(hex4), .HEX5(hex5), .HEX6(hex6), .HEX7(hex7));

  int fails = 0;
  task automatic check(string id, bit ok, string what);
    $display("%s %-3s %s", ok ? "PASS" : "FAIL", id, what);
    if (!ok) fails++;
  endtask

  // CPU giả: một khung SPI 7 byte qua chân của stub (mode 0, MSB trước, SCLK 2 MHz).
  task automatic spi_xfer(input [55:0] tx, output [55:0] rx);
    u2.u_sys.spi_SS_n = 0; #1000;
    for (int i = 55; i >= 0; i--) begin
      u2.u_sys.spi_MOSI = tx[i]; #250;
      u2.u_sys.spi_SCLK = 1; rx[i] = u2.u_sys.spi_MISO; #250;
      u2.u_sys.spi_SCLK = 0;
    end
    #1000 u2.u_sys.spi_SS_n = 1; #2000;
  endtask

  // Peer UART gửi 5N1 vào FPGA1 (cấu hình sau reset), 1 bit = 8680 ns.
  task automatic uart_send5(input [4:0] d);
    uart_rxd = 0; #8680;
    for (int i = 0; i < 5; i++) begin uart_rxd = d[i]; #8680; end
    uart_rxd = 1; #8680;
  endtask

  bit nc_driven = 0;
  always @(nc2) if (nc2 !== {28{1'bz}}) nc_driven = 1;

  logic [55:0] r; realtime t_on, t_off;
  initial begin
    // A6: KEY3 = reset Nios, đồng bộ theo clock
    key2[3] = 0; #200;
    check("A6a", u2.u_sys.reset_reset_n === 0, "nhấn KEY3 -> reset_n = 0");
    key2[3] = 1; repeat (4) @(posedge clk); #1;
    check("A6b", u2.u_sys.reset_reset_n === 1, "nhả KEY3 -> reset_n = 1 sau <= 3 chu kỳ");

    key1_0 = 1; #20000;                        // FPGA1 ra khỏi reset, PLL khoá

    // A3: PIO LEDR không chạm LEDR[12:9]
    u2.u_sys.ledr_export = 18'h3FFFF; #100;
    check("A3", ledr[17:13] === 5'h1F && ledr[8:0] === 9'h1FF && ledr[12:9] === 4'h0,
          $sformatf("LEDR = %b", ledr));
    u2.u_sys.ledr_export = 0;

    // A7: HEX nối thẳng, không đảo thêm
    u2.u_sys.hex_lo_export = {7'h00, 7'h00, 7'h00, 7'h55};
    u2.u_sys.hex_hi_export = {7'h2A, 7'h00, 7'h00, 7'h00}; #100;
    check("A7", hex0 === 7'h55 && hex7 === 7'h2A, $sformatf("HEX0=%h HEX7=%h", hex0, hex7));

    // A2: thứ tự 4 dây trạng thái (ép dây giữa 2 board thành 1010 cho GPIO[7..4])
    force link_back[7:4] = 4'b1010; #200;
    check("A2", u2.u_sys.gpio_in_export === 4'b1010, $sformatf("gpio_in = %b (bit0 = tx_done = GPIO4)", u2.u_sys.gpio_in_export));
    release link_back[7:4]; #200;

    // A1 + B1: khung đọc STAT đi qua dây sang FPGA1 thật
    spi_xfer(56'h04_00_00000000_00, r);
    check("A1", link_spi === 3'b001, "hết khung: cs_n = 1, sclk = 0, mosi = 0 trên dây");
    check("B1", r === 56'h00_00_00000001_00, $sformatf("MISO = %h (mong 00 00 00000001 00)", r));

    // A5 + A4: LEDR12 (cs_n) và LEDR11 (sclk) sáng ~50 ms sau khung rồi tắt
    check("A5", ledr[12] === 1 && ledr[11] === 1, "ngay sau khung: LEDR12, LEDR11 sáng");
    t_on = $realtime; wait (ledr[11] === 0); t_off = $realtime;
    check("A4", t_off - t_on > 40e6 && t_off - t_on < 60e6, $sformatf("LEDR11 tắt sau %0.1f ms", (t_off - t_on) / 1e6));

    // B2: byte vào FPGA1 -> rx_done về FPGA2 qua GPIO5 (bit 1 của pio_gpio_in)
    uart_send5(5'h15); #8680;
    check("B2", u2.u_sys.gpio_in_export[1] === 1 && u2.u_sys.gpio_in_export[0] === 1,
          $sformatf("gpio_in = %b (tx_done, rx_done = 1)", u2.u_sys.gpio_in_export));

    // B3: ghi BAUD qua dây
    spi_xfer(56'h85_00_0000900D_00, r);
    check("B3", r[7:0] === 8'h00, $sformatf("B6 = %h", r[7:0]));

    check("A8", !nc_driven, "GPIO_NC luôn Z");
    $display(fails == 0 ? "TONG: PASS" : $sformatf("TONG: FAIL %0d", fails));
    $finish;
  end
  initial begin #200ms; $display("FAIL timeout toàn cục"); $finish; end
endmodule
