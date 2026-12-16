// C-17: phát, nhận UART qua SPI ở 115200–921600 baud và đo số byte mất khi bên phát bỏ qua rts_n
module tb_c_17;
  timeunit 1ns;
  timeprecision 1ps;
  spi_env env();
  localparam logic [15:0] BAUD [4] = '{16'h900d, 16'hd006, 16'h6003, 16'hb001};
  localparam int RATE [4] = '{115200, 230400, 460800, 921600};
  localparam int CYCLES [4] = '{217, 109, 54, 27};
  localparam logic [4:0] CFG = 5'h03;  // 8N1
  localparam logic [3:0] TXDATA = 0, RXDATA = 1, CFG_REG = 2, CTRL = 3, STAT = 4, BAUD_REG = 5;
  // Một lệnh của env.exchange: 5 chu kỳ trước SCLK + 56 bit x 10 chu kỳ + 5 chu kỳ cs_n = 1
  localparam int SPI_CYCLES = 570;
  localparam int N_FLOW = 16, N_STREAM = 64;
  logic [7:0] received[$];  // các byte host đọc được trong lần gọi stream gần nhất
  string summary[$];        // các dòng của bảng tổng hợp cuối log

  function automatic logic [7:0] payload(int i);
    return 8'(37 * i + 'h55);  // 37 lẻ nên 256 byte liên tiếp đều khác nhau
  endfunction

  // Tối đa 8 byte đầu, dạng hex, để in log
  function automatic string sent_bytes(int n);
    string text;
    for (int i = 0; i < n && i < 8; i++) text = {text, $sformatf(" %02h", payload(i))};
    return n > 8 ? {text, " ..."} : text;
  endfunction

  function automatic string received_bytes();
    string text;
    for (int i = 0; i < received.size() && i < 8; i++) text = {text, $sformatf(" %02h", received[i])};
    return received.size() > 8 ? {text, " ..."} : text;
  endfunction

  // Chuỗi in không dấu vì QuestaSim 10.7c ghi hỏng tiếng Việt UTF-8 vào log
  // In một lần gửi liên tục và thêm một dòng vào bảng tổng hợp
  task automatic report_stream(input int rate, input bit obey_rts, input bit read_stat, input int n,
                               input int got, input int flagged, input int first_lost);
    string lost, host, seen, rts;
    if (read_stat) host = "STAT + RXDATA"; else host = "RXDATA";
    if (got == n) lost = "-"; else lost = $sformatf("%0d", first_lost + 1);
    if (read_stat) seen = $sformatf("%0d lan", flagged); else seen = "khong doc STAT";
    if (obey_rts) rts = "co"; else rts = "khong";
    $display("    Vao    : rx nhan %0d khung:%s", n, sent_bytes(n));
    $display("    Ra     : host doc duoc %0d/%0d byte:%s", got, n, received_bytes());
    if (got == n) $display("    Ket qua: du byte, dung thu tu");
    else $display("    Ket qua: mat %0d byte, mat dau tien la byte thu %s (0x%02h); STAT bao overrun: %s",
                  n - got, lost, payload(first_lost), seen);
    summary.push_back($sformatf("%6d | %-5s | %-13s | %3d | %4d | %3d | %8s | %s", rate, rts,
                                host, n, got, n - got, lost, seen));
  endtask

  task automatic spi_read(input logic [3:0] index, output logic [31:0] data);
    logic [55:0] response;
    env.exchange({4'h0, index, 48'h0}, response);
    env.check({response[55:40], response[7:0]} === 24'h0, $sformatf("SPI read status %014h", response));
    data = response[39:8];
  endtask

  // Bên phát gửi n khung 8N1. obey_rts = 0: khung liền nhau, bỏ qua rts_n.
  // Host đọc ngay khi chân rx_done = 1. read_stat = 1: đọc STAT rồi RXDATA; 0: chỉ đọc RXDATA.
  // Mọi byte đọc được phải là byte đã gửi, đúng thứ tự; byte bị bỏ qua tính là mất.
  task automatic stream(input int cycles, input bit obey_rts, input bit read_stat, input int n,
                        output int got, output int flagged, output int first_lost);
    bit sent;
    int next;
    logic [31:0] stat, data;
    sent = 0;
    next = 0;
    got = 0;
    flagged = 0;
    first_lost = -1;
    received.delete();
    fork
      begin
        for (int i = 0; i < n; i++) begin
          if (obey_rts) wait (env.rts_n === 1'b0);
          env.send_rx(payload(i), CFG, cycles * env.CLK_NS);
        end
        sent = 1;
      end
      while (!sent || env.rx_done !== 1'b0) begin
        if (env.rx_done !== 1'b1) @(negedge env.clk);
        else begin
          if (read_stat) begin
            spi_read(STAT, stat);
            env.check({stat[6], stat[2:0]} === 4'b0011, $sformatf("STAT=%02h", stat[7:0]));
            flagged += int'(stat[7]);
          end
          spi_read(RXDATA, data);
          while (next < n && payload(next) !== data[7:0]) begin
            if (first_lost < 0) first_lost = next;
            next++;
          end
          env.check(next < n && data[31:8] === 24'h0, $sformatf("RXDATA=%08h sai byte hoac sai thu tu", data));
          received.push_back(data[7:0]);
          next++;
          got++;
        end
      end
    join
    if (got < n && first_lost < 0) first_lost = next;
  endtask

  initial begin
    static real deltas [3] = '{0.0, 2.0, -2.0};
    int got, flagged, first_lost, host_cycles;
    $display("C-17: UART qua SPI o muc chip, khung 8N1, SPI 2,5 MHz, 1 lenh SPI = %0.1f us", SPI_CYCLES * 0.04);
    $display("Vao = kich thich testbench dua vao; Ra = gia tri DUT tra ve, da kiem. Byte ghi o dang hex.");
    foreach (BAUD[b]) begin
      $display("");
      $display("======== BAUD %0d (BAUD = 0x%04h, 1 khung = %0.1f us) ========", RATE[b], BAUD[b], 10 * CYCLES[b] * 0.04);
      env.reset();
      env.write_reg(CFG_REG, CFG);
      env.write_reg(BAUD_REG, BAUD[b]);
      env.read_reg(BAUD_REG, BAUD[b]);

      // Phát: expect_tx kiểm từng chu kỳ của khung
      foreach (deltas[i]) begin
        env.write_reg(TXDATA, payload(i));
        fork
          env.expect_tx(payload(i), CFG, CYCLES[b]);
          env.write_reg(CTRL, 1);
        join
        env.read_reg(STAT, 1);
      end
      $display("[1] PHAT, cts_n = 0");
      $display("    Vao    : host ghi TXDATA =%s, moi byte mot lan start_tx", sent_bytes(3));
      $display("    Ra     : chan tx phat dung 3 khung, kiem tung chu ky; STAT = 01 sau moi khung");

      // Nhận khung rời, bên phát lệch 0, +2 %, -2 %
      foreach (deltas[i]) begin
        env.send_rx(payload(i), CFG, CYCLES[b] * env.CLK_NS / (1.0 + deltas[i] / 100.0));
        env.read_reg(STAT, 3);
        env.read_reg(RXDATA, payload(i));
        env.read_reg(STAT, 1);
      end
      $display("[2] NHAN KHUNG ROI, host doc xong moi gui khung ke");
      $display("    Vao    : rx =%s, toc do ben phat lech 0 %%, +2 %%, -2 %%", sent_bytes(3));
      $display("    Ra     : RXDATA =%s, STAT = 03 truoc khi doc, 01 sau khi doc", sent_bytes(3));

      // Bên phát tuân theo rts_n: không được mất byte ở mọi tốc độ
      stream(CYCLES[b], 1, 1, N_FLOW, got, flagged, first_lost);
      env.check(got == N_FLOW && flagged == 0, $sformatf("rts_n: nhan %0d/%0d overrun=%0d", got, N_FLOW, flagged));
      $display("[3] NHAN LIEN TUC, CO RTS (ben phat cho rts_n = 0), moi byte 2 lenh SPI: doc STAT roi RXDATA, %0.1f us", 2 * SPI_CYCLES * 0.04);
      report_stream(RATE[b], 1, 1, N_FLOW, got, flagged, first_lost);

      // Bên phát bỏ qua rts_n: mất byte khi và chỉ khi host chậm hơn một khung
      for (int cmds = 1; cmds <= 2; cmds++) begin
        host_cycles = cmds * SPI_CYCLES;
        stream(CYCLES[b], 0, cmds == 2, N_STREAM, got, flagged, first_lost);
        env.check((got < N_STREAM) == (host_cycles > 10 * CYCLES[b]), "Mat byte khac du doan theo thoi gian");
        // Chiều ngược lại không đúng: overrun xảy ra giữa lệnh đọc STAT và RXDATA bị chính lệnh đọc RXDATA xóa
        env.check(flagged == 0 || got < N_STREAM, "Bao overrun khi khong mat byte");
        if (cmds == 1) $display("[4] NHAN LIEN TUC, KHONG RTS (ben phat bo qua rts_n), moi byte 1 lenh SPI: chi doc RXDATA, %0.1f us", host_cycles * 0.04);
        else $display("[5] NHAN LIEN TUC, KHONG RTS (ben phat bo qua rts_n), moi byte 2 lenh SPI: doc STAT roi RXDATA, %0.1f us", host_cycles * 0.04);
        report_stream(RATE[b], 0, cmds == 2, N_STREAM, got, flagged, first_lost);
        env.read_reg(STAT, 1);
      end

      // Ba khung liền nhau, host chưa đọc: giữ byte đầu, báo overrun; sau đó nhận lại bình thường
      for (int i = 0; i < 3; i++) env.send_rx(payload(i), CFG, CYCLES[b] * env.CLK_NS);
      env.read_reg(STAT, 'h83);
      env.read_reg(RXDATA, payload(0));
      env.read_reg(STAT, 1);
      env.send_rx('h33, CFG, CYCLES[b] * env.CLK_NS);
      env.read_reg(STAT, 3);
      env.read_reg(RXDATA, 'h33);
      $display("[6] OVERRUN, host chua doc");
      $display("    Vao    : rx nhan 3 khung lien nhau:%s, sau do host moi doc", sent_bytes(3));
      $display("    Ra     : STAT = 83 (overrun, rx_done, tx_done), RXDATA = %02h (giu byte dau)", payload(0));
      $display("    Ket qua: doc xong STAT = 01; gui tiep 33 thi RXDATA = 33");
    end
    $display("");
    $display("======== TONG HOP NHAN LIEN TUC ========");
    $display("  Baud | RTS   | Host doc/byte | Gui | Nhan | Mat | Mat dau# | STAT bao overrun");
    foreach (summary[i]) $display("%s", summary[i]);
    $display("");
    $display("PASS C-17");
    $finish;
  end
endmodule
