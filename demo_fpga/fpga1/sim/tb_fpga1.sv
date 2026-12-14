// Testbench FPGA1 theo demo_fpga/fpga1/TESTPLAN.md (T1..T12). Viết trước RTL, từ spec.
// Đóng vai: board (CLOCK_50, KEY, SW), PC (peer UART + dây RTS), FPGA2 (SPI master qua GPIO).
`timescale 1ns/1ps
module tb_fpga1;
  // ---------- Chân board ----------
  logic CLOCK_50 = 0, key0 = 0, sw0 = 0;
  logic uart_rxd = 1, uart_rts = 0;          // RTS = 0 trên chân: PC đang bật RTS (mức mặc định RTS_ASSERTED_LEVEL = 0)
  wire  uart_txd, uart_cts;
  wire [7:3] gpio_out; wire [35:8] gpio_nc;
  wire [8:0] ledg; wire [17:0] ledr;
  logic cs_n = 1, sclk = 0, mosi = 0;


  fpga1_top dut (.CLOCK_50(CLOCK_50), .KEY({3'b111, key0}), .SW({17'd0, sw0}),
                 .UART_RXD(uart_rxd), .UART_TXD(uart_txd), .UART_RTS(uart_rts), .UART_CTS(uart_cts),
                 .GPIO_IN({mosi, sclk, cs_n}), .GPIO_OUT(gpio_out), .GPIO_NC(gpio_nc),   // FPGA2 lái 3 dây vào
                 .LEDG(ledg), .LEDR(ledr));

  always #10 CLOCK_50 = ~CLOCK_50;          // 50 MHz

  // Tên dễ đọc cho các chân ra
  wire miso = gpio_out[3], tx_done = gpio_out[4], rx_done = gpio_out[5], parity_err = gpio_out[6], irq = gpio_out[7];

  // ---------- Đếm kết quả ----------
  int fails = 0;
  task automatic check(string id, bit ok, string what);
    $display("%s %-4s %s", ok ? "PASS" : "FAIL", id, what);
    if (!ok) fails++;
  endtask

  // ---------- Peer UART (vai PC) ----------
  localparam real BIT_NS = 217 * 40.0;       // BAUD 0x900D ở pclk 25 MHz: 217 chu kỳ = 8680 ns

  // Gửi một khung: n bit data LSB trước, parity 'N'/'E'/'O' (bad = đảo bit parity), 1 hoặc 2 stop.
  task automatic uart_send(input [7:0] data, input int n, input byte parity, input int stop, input bit bad = 0);
    bit p = ^(data & ((1 << n) - 1));
    uart_rxd = 0; #(BIT_NS);
    for (int i = 0; i < n; i++) begin uart_rxd = data[i]; #(BIT_NS); end
    if (parity != "N") begin uart_rxd = (parity == "E" ? p : ~p) ^ bad; #(BIT_NS); end
    repeat (stop) begin uart_rxd = 1; #(BIT_NS); end
  endtask

  // Chờ khung 8N1 trên UART_TXD; lấy mẫu giữa bit; frame_ns = thời gian từ sườn xuống start tới giữa stop (9,5 bit).
  task automatic uart_recv(output [7:0] data, output realtime frame_ns, input realtime timeout_ns);
    realtime t0;
    fork : w
      begin @(negedge uart_txd); disable w; end
      begin #(timeout_ns); disable w; end
    join
    if (uart_txd !== 0) begin data = 'x; frame_ns = 0; return; end
    t0 = $realtime; #(BIT_NS / 2);
    for (int i = 0; i < 8; i++) begin #(BIT_NS); data[i] = uart_txd; end
    #(BIT_NS); frame_ns = (uart_txd === 1) ? $realtime - t0 : 0;   // giữa stop bit phải là 1
  endtask

  // ---------- SPI master (vai FPGA2): 7 byte, mode 0, MSB trước, SCLK 2 MHz ----------
  task automatic spi_xfer(input [55:0] tx, output [55:0] rx);
    cs_n = 0; #1000;
    for (int i = 55; i >= 0; i--) begin
      mosi = tx[i]; #250;                     // dữ liệu ổn định trước sườn lên
      sclk = 1; rx[i] = miso; #250;           // master lấy mẫu MISO ở sườn lên
      sclk = 0;
    end
    #1000 cs_n = 1; #2000;
  endtask
  // Lệnh: B0 = {ghi, 000, chỉ số thanh ghi}, B1 = 0, B2..B5 = dữ liệu (MSB trước), B6 = 0.
  function automatic [55:0] cmd(input bit wr, input [3:0] idx, input [31:0] d);
    return {wr, 3'b000, idx, 8'h00, d, 8'h00};
  endfunction
  task automatic reg_write(input [3:0] idx, input [31:0] d, output [7:0] b6);
    logic [55:0] r; spi_xfer(cmd(1, idx, d), r); b6 = r[7:0];
  endtask
  task automatic reg_read(input [3:0] idx, output [31:0] d, output [7:0] b6);
    logic [55:0] r; spi_xfer(cmd(0, idx, 0), r); d = r[39:8]; b6 = r[7:0];
  endtask
  localparam [3:0] TXDATA = 0, RXDATA = 1, CFG = 2, CTRL = 3, STAT = 4, IER = 6;

  // ---------- GPIO[35:8] luôn Z (T11) ----------
  bit gpio_driven = 0;
  always @(gpio_nc) if (gpio_nc !== {28{1'bz}}) gpio_driven = 1;

  // ---------- Kịch bản ----------
  logic [31:0] d; logic [7:0] b6, got; realtime fns; logic [55:0] r;
  initial begin
    // T1: trong reset
    #2000;
    check("T1", uart_txd === 1 && uart_cts === 1 && irq === 0 && ledg[0] === 1,   // tx_done reset = 1 (H-20)
          $sformatf("reset: txd=%b cts(rts_n)=%b irq=%b ledg0=%b", uart_txd, uart_cts, irq, ledg[0]));

    // T2: nhả reset, PLL khoá
    key0 = 1; #20000;
    check("T2", uart_cts === 0 && tx_done === 1 && ledg[0] === 1,
          $sformatf("sau reset: rts_n=%b tx_done=%b ledg0=%b", uart_cts, tx_done, ledg[0]));

    // T3: chưa cấu hình -> CFG reset 5N1, BAUD 115200
    uart_send(8'h15, 5, "N", 1); #(BIT_NS);
    check("T3", rx_done === 1 && ledg[1] === 1 && uart_cts === 1 && ledr[1] === 1,
          $sformatf("nhận 5N1: rx_done=%b ledg1=%b rts_n=%b ledr1=%b", rx_done, ledg[1], uart_cts, ledr[1]));

    // T4: đọc STAT
    reg_read(STAT, d, b6);
    check("T4", d === 32'h03 && b6 === 8'h00, $sformatf("STAT=0x%0h b6=0x%0h", d, b6));

    // T5: đọc RXDATA xoá cờ
    reg_read(RXDATA, d, b6); #1000;
    check("T5", d === 32'h15 && rx_done === 0 && uart_cts === 0,
          $sformatf("RXDATA=0x%0h rx_done=%b rts_n=%b", d, rx_done, uart_cts));

    // T6: cấu hình 8N1, phát 0x41
    reg_write(CFG, 32'h03, b6); reg_write(TXDATA, 32'h41, b6);
    fork reg_write(CTRL, 32'h01, b6); uart_recv(got, fns, 200_000); join
    check("T6", got === 8'h41 && fns > 9.5 * BIT_NS - 80 && fns < 9.5 * BIT_NS + 80,
          $sformatf("phát 0x%0h, start->giữa stop %0.0f ns (mong %0.0f)", got, fns, 9.5 * BIT_NS));
    wait (tx_done === 1); #1000;

    // T7: SW0 = 1 chặn phát
    sw0 = 1; reg_write(TXDATA, 32'h42, b6);
    fork reg_write(CTRL, 32'h01, b6); uart_recv(got, fns, 3 * 10 * BIT_NS); join
    check("T7a", fns == 0 && ledr[2] === 1, $sformatf("SW0=1: có khung=%0d ledr2=%b", fns != 0, ledr[2]));
    sw0 = 0; uart_recv(got, fns, 3 * 10 * BIT_NS);
    check("T7b", got === 8'h42, $sformatf("SW0=0: phát 0x%0h", got));
    wait (tx_done === 1); #1000;

    // T8: PC không bật RTS (chân = 1) chặn phát
    uart_rts = 1; reg_write(TXDATA, 32'h43, b6);
    fork reg_write(CTRL, 32'h01, b6); uart_recv(got, fns, 3 * 10 * BIT_NS); join
    check("T8a", fns == 0, "RTS tắt: không khung");
    uart_rts = 0; uart_recv(got, fns, 3 * 10 * BIT_NS);
    check("T8b", got === 8'h43, $sformatf("RTS bật: phát 0x%0h", got));
    wait (tx_done === 1); #1000;

    // T9: irq theo rx_done
    reg_write(IER, 32'h02, b6);
    uart_send(8'h5A, 8, "N", 1); #(BIT_NS);
    check("T9a", irq === 1 && ledg[2] === 1, $sformatf("irq=%b ledg2=%b", irq, ledg[2]));
    reg_read(RXDATA, d, b6); #1000;
    check("T9b", irq === 0 && d === 32'h5A, $sformatf("sau đọc: irq=%b RXDATA=0x%0h", irq, d));

    // T10: 8E1, peer gửi sai parity
    reg_write(CFG, 32'h1B, b6);
    uart_send(8'h41, 8, "E", 1, 1); #(BIT_NS);
    check("T10a", parity_err === 1 && ledr[0] === 1, $sformatf("parity_err=%b ledr0=%b", parity_err, ledr[0]));
    reg_read(RXDATA, d, b6); #1000;
    check("T10b", parity_err === 0, "đọc RXDATA xoá parity_err");

    // T12: lệnh SPI sai
    spi_xfer({8'h90, 48'h0}, r);
    check("T12", r[7:0] === 8'h02, $sformatf("B6=0x%0h", r[7:0]));

    // T11
    check("T11", !gpio_driven, "GPIO[35:8] luôn Z");

    $display(fails == 0 ? "TONG: PASS" : $sformatf("TONG: FAIL %0d", fails));
    $finish;
  end

  initial begin #20ms; $display("FAIL timeout toàn cục"); $finish; end
endmodule
