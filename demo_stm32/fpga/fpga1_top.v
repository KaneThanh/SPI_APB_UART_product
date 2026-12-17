// Demo STM32: DE2-115 chỉ đóng vai con chip tt_um_hust_apb_uart.
// STM32F103 là SPI master (GPIO[7:0]); PC nối UART qua FT232RL (GPIO[13:11]).
// Không sửa RTL của IP: file này chỉ tạo clock, reset, nối chân và LED.
module fpga1_top (
  input  wire CLOCK_50,
  input  wire KEY0,        // nhấn = 0: reset IP
  input  wire SW0,         // 1 = chặn IP phát (cts_n = 1)
  // UART tới FT232RL (đặt jumper 3,3 V)
  input  wire FT_TXD,      // GPIO[11]: FT232RL TX -> rx của IP (pull-up yếu trong .qsf)
  output wire FT_RXD,      // GPIO[12]: tx của IP -> FT232RL RX
  output wire FT_CTS,      // GPIO[13]: rts_n của IP -> FT232RL CTS
  // SPI và chân trạng thái tới STM32
  input  wire SPI_CS_N,    // GPIO[0] (pull-up yếu: rút dây thì CS nghỉ ở 1)
  input  wire SPI_SCLK,    // GPIO[1]
  input  wire SPI_MOSI,    // GPIO[2]
  output wire SPI_MISO,    // GPIO[3]
  output wire TX_DONE,     // GPIO[4]
  output wire RX_DONE,     // GPIO[5]
  output wire PARITY_ERR,  // GPIO[6]
  output wire IRQ,         // GPIO[7]
  output wire [2:0] LEDG,  // tx_done, rx_done, irq
  output wire [2:0] LEDR   // parity_err, rts_n, cts_n
);
  // ---------- Clock 25 MHz và reset ----------
  wire clk25, locked;
  fpga1_pll u_pll (.inclk(CLOCK_50), .clk25(clk25), .locked(locked));

  // Reset xuống ngay khi nhấn KEY0 hoặc PLL chưa khoá; nhả đồng bộ theo clk25 (2 FF)
  // để mọi FF của IP thoát reset cùng một sườn.
  wire       rst_req_n = KEY0 & locked;
  reg  [1:0] rst_sync;
  always @(posedge clk25 or negedge rst_req_n)
    if (!rst_req_n) rst_sync <= 2'b00;
    else            rst_sync <= {rst_sync[0], 1'b1};
  wire rst_n = rst_sync[1];

  // ---------- IP ----------
  // cts_n chỉ do SW0: STM32 và PC không điều khiển chân này (demo "chờ CTS").
  wire       cts_n = SW0;
  wire [7:0] uo_out, uio_out, uio_oe;
  tt_um_hust_apb_uart u_ip (
    .ui_in  ({3'b000, SPI_MOSI, SPI_SCLK, SPI_CS_N, cts_n, FT_TXD}),   // spec 13.2
    .uo_out (uo_out),
    .uio_in (8'h00), .uio_out(uio_out), .uio_oe(uio_oe),
    .ena    (1'b1), .clk(clk25), .rst_n(rst_n)
  );
  // uo_out = {0, irq, parity_err, rx_done, tx_done, spi_miso, rts_n, tx}
  wire rts_n = uo_out[1];

  // ---------- Ra chân ----------
  assign FT_RXD     = uo_out[0];
  assign FT_CTS     = rts_n;      // FT232RL CTS# tích cực thấp: rts_n = 0 cho phép PC gửi
  assign SPI_MISO   = uo_out[2];
  assign TX_DONE    = uo_out[3];
  assign RX_DONE    = uo_out[4];
  assign PARITY_ERR = uo_out[5];
  assign IRQ        = uo_out[6];

  assign LEDG = {uo_out[6], uo_out[4], uo_out[3]};   // LEDG2 irq, LEDG1 rx_done, LEDG0 tx_done
  assign LEDR = {cts_n, rts_n, uo_out[5]};           // LEDR2 cts_n, LEDR1 rts_n, LEDR0 parity_err

  wire unused = &{1'b0, uo_out[7], uio_out, uio_oe};
endmodule
