// PLL 50 MHz -> 25 MHz cho IP (spec tính BAUD ở pclk 25 MHz: 0x900D = 115200).
// Viết tay bằng altpll (Cyclone IV E) thay vì IP Wizard để project chỉ có file văn bản.
module fpga1_pll (
  input  wire inclk,    // CLOCK_50
  output wire clk25,
  output wire locked    // = 1 khi xung ra đã ổn định; dùng giữ IP trong reset trước đó
);
  wire [4:0] clk;
  assign clk25 = clk[0];

  altpll #(
    .intended_device_family ("Cyclone IV E"),
    .lpm_type               ("altpll"),
    .operation_mode         ("NORMAL"),
    .pll_type               ("AUTO"),
    .bandwidth_type         ("AUTO"),
    .compensate_clock       ("CLK0"),
    .inclk0_input_frequency (20000),     // ps: 50 MHz
    .clk0_multiply_by       (1),
    .clk0_divide_by         (2),         // 50 / 2 = 25 MHz
    .clk0_duty_cycle        (50),
    .clk0_phase_shift       ("0"),
    .port_clk0              ("PORT_USED"),
    .port_locked            ("PORT_USED"),
    .port_inclk0            ("PORT_USED"),
    .port_areset            ("PORT_UNUSED"),
    .width_clock            (5)
  ) u_altpll (
    .inclk  ({1'b0, inclk}),
    .clk    (clk),
    .locked (locked)
  );
endmodule
