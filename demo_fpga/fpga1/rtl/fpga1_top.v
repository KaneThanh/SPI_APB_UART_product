// FPGA1 của demo: board DE2-115 chỉ đóng vai con chip tt_um_hust_apb_uart.
// FPGA2 (Nios V) điều khiển IP qua SPI trên GPIO[2:0]; PC nối qua cổng RS-232.
module fpga1_top #(
  // Mức chân UART_RTS khi PC bật RTS. Qua chip ZT3232 mức bị đảo nên dự kiến 0;
  // đo trên board, nếu ngược thì đổi thành 1 (không phải sửa logic).
  parameter RTS_ASSERTED_LEVEL = 1'b0
) (
  input  wire        CLOCK_50,
  input  wire [3:0]  KEY,        // KEY[0] = reset (nhấn = 0)
  input  wire [17:0] SW,         // SW[0] = chặn phát (cts_n = 1)
  input  wire        UART_RXD,
  output wire        UART_TXD,
  input  wire        UART_RTS,   // từ PC
  output wire        UART_CTS,   // tới PC
  // JP5 tách 3 cổng (một bus inout chung làm lint báo vòng tổ hợp giả); .qsf gán từng bit vào chân GPIO[x].
  input  wire [2:0]  GPIO_IN,    // GPIO[2:0]  từ FPGA2: cs_n, sclk, mosi
  output wire [7:3]  GPIO_OUT,   // GPIO[7:3]  tới FPGA2: miso, tx_done, rx_done, parity_err, irq
  inout  wire [35:8] GPIO_NC,    // GPIO[35:8] không dùng, thả nổi
  output wire [8:0]  LEDG,
  output wire [17:0] LEDR
);
  // ---------- Clock và reset ----------
  wire clk25, locked;
  fpga1_pll u_pll (.inclk(CLOCK_50), .clk25(clk25), .locked(locked));

  // Reset vào IP: xuống ngay khi nhấn KEY0 hoặc PLL chưa khoá, lên đồng bộ theo clk25
  // (2 flip-flop) để mọi flip-flop của IP thoát reset cùng một sườn.
  wire       rst_req_n = KEY[0] & locked;
  reg  [1:0] rst_sync;
  always @(posedge clk25 or negedge rst_req_n)
    if (!rst_req_n) rst_sync <= 2'b00;
    else            rst_sync <= {rst_sync[0], 1'b1};
  wire rst_n = rst_sync[1];

  // ---------- Cho phép phát (cts_n) ----------
  // Cách C: IP chỉ phát khi SW0 = 0 VÀ PC đang bật RTS. IP tự đồng bộ cts_n bằng 2 FF.
  wire pc_rts_on = (UART_RTS == RTS_ASSERTED_LEVEL);
  wire cts_n     = SW[0] | ~pc_rts_on;

  // ---------- IP ----------
  wire [7:0] uo_out, uio_out, uio_oe;
  tt_um_hust_apb_uart u_ip (
    .ui_in  ({3'b000, GPIO_IN[2], GPIO_IN[1], GPIO_IN[0], cts_n, UART_RXD}),   // mosi, sclk, cs_n, cts_n, rx
    .uo_out (uo_out),
    .uio_in (8'h00), .uio_out(uio_out), .uio_oe(uio_oe),
    .ena    (1'b1), .clk(clk25), .rst_n(rst_n)
  );
  // uo_out = {0, irq, parity_err, rx_done, tx_done, spi_miso, rts_n, tx}
  wire tx = uo_out[0], rts_n = uo_out[1], miso = uo_out[2];
  wire tx_done = uo_out[3], rx_done = uo_out[4], parity_err = uo_out[5], irq = uo_out[6];

  // ---------- Ra chân ----------
  assign UART_TXD = tx;
  assign UART_CTS = rts_n;   // rts_n = 0 (còn chỗ) -> qua ZT3232 thành CTS bật trên PC

  assign GPIO_OUT = {irq, parity_err, rx_done, tx_done, miso};
  assign GPIO_NC  = {28{1'bz}};                                // không dùng: thả nổi, tránh chập dây

  assign LEDG = {6'd0, irq, rx_done, tx_done};
  assign LEDR = {15'd0, cts_n, rts_n, parity_err};

  // Chân không dùng của wrapper (scan, uio) để tránh cảnh báo lint "unused".
  wire unused = &{1'b0, uo_out[7], uio_out, uio_oe, KEY[3:1], SW[17:1]};
endmodule
