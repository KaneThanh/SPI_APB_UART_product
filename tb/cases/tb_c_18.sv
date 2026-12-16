// C-18: host ghi TXDATA, CTRL qua SPI, kiểm khung trên tx ở 115200–921600 baud và đo tốc độ phát
module tb_c_18;
  timeunit 1ns;
  timeprecision 1ps;
  spi_env env();
  localparam logic [15:0] BAUD [4] = '{16'h900d, 16'hd006, 16'h6003, 16'hb001};
  localparam int RATE [4] = '{115200, 230400, 460800, 921600};
  localparam int CYCLES [4] = '{217, 109, 54, 27};
  localparam logic [3:0] TXDATA = 0, CFG_REG = 2, CTRL = 3, STAT = 4, BAUD_REG = 5;
  // Một lệnh của env.exchange: 5 chu kỳ trước SCLK + 56 bit x 10 chu kỳ + 5 chu kỳ cs_n = 1
  localparam int SPI_CYCLES = 570;
  localparam int N_FLOW = 16, N_STREAM = 64;
  typedef enum {WAIT_PIN, WAIT_STAT, NO_WAIT} host_t;

  int cycles;               // số chu kỳ clk mỗi bit ở baud đang chạy
  logic [7:0] accepted[$];  // byte phải xuất hiện trên tx: TXDATA hợp lệ gần nhất tại mỗi start_tx được nhận
  logic [7:0] sent[$];      // byte đọc được từ chân tx
  realtime started[$];      // thời điểm start bit của từng khung
  realtime cts_low_at = 0;
  int commands, rejected;
  string summary[$];

  function automatic logic [7:0] payload(int i);
    return 8'(37 * i + 'h55);  // 37 lẻ nên 256 byte liên tiếp đều khác nhau
  endfunction

  function automatic string bytes(logic [7:0] list[$]);
    string text;
    for (int i = 0; i < list.size() && i < 8; i++) text = {text, $sformatf(" %02h", list[i])};
    return list.size() > 8 ? {text, " ..."} : text;
  endfunction

  always @(negedge env.cts_n) cts_low_at = $realtime;

  // Giải mã mọi khung 8N1 trên tx, độc lập với host; mỗi bit phải giữ nguyên đủ số chu kỳ
  initial forever begin
    logic [9:0] frame;
    @(negedge env.tx);
    if (env.reset_seen && env.rst_n) begin
      env.check(env.cts_n === 1'b0 && $realtime - cts_low_at >= 2 * env.CLK_NS, "Start bit khi cts_n chua cho phep");
      started.push_back($realtime);
      #(env.CLK_NS / 2);
      for (int i = 0; i < 10; i++) begin
        frame[i] = env.tx;
        repeat (cycles) begin
          env.check(env.tx === frame[i] && env.tx_done === 1'b0, $sformatf("tx doi giua bit %0d hoac tx_done som", i));
          #(env.CLK_NS);
        end
      end
      env.check(frame[9] === 1'b1 && frame[0] === 1'b0, $sformatf("Khung tx sai: %010b", frame));
      sent.push_back(frame[8:1]);
    end
  end

  task automatic spi(input logic [7:0] cmd, input logic [31:0] data, output logic [31:0] value, output logic error);
    logic [55:0] response;
    env.exchange({cmd, 8'h00, data, 8'h00}, response);
    env.check(response[55:40] === 16'h0 && response[7:1] === 7'h0, $sformatf("MISO=%014h", response));
    value = response[39:8];
    error = response[0];
    commands++;
    rejected += int'(error);
  endtask

  // Host gửi n byte qua SPI. Mô hình chỉ dựa vào bit pslverr mà SPI trả về.
  task automatic host_send(input int n, input host_t host);
    logic [7:0] model;
    logic [31:0] value;
    logic error;
    accepted.delete(); sent.delete(); started.delete();
    commands = 0;
    rejected = 0;
    model = 'x;
    for (int i = 0; i < n; i++) begin
      if (host == WAIT_PIN) wait (env.tx_done === 1'b1);
      if (host == WAIT_STAT)
        do begin
          spi({4'h0, STAT}, 0, value, error);
          env.check(!error && value[31:1] === 0, $sformatf("STAT=%08h", value));
        end while (!value[0]);
      spi({4'h8, TXDATA}, payload(i), value, error);
      if (!error) model = payload(i);
      spi({4'h8, CTRL}, 1, value, error);
      if (!error) accepted.push_back(model);
    end
    wait (env.tx_done === 1'b1);
    #(4 * env.CLK_NS);
  endtask

  task automatic report(input int rate, input int n, input host_t host, input string cts, input string how);
    bit seen[256];
    int distinct;
    real period;
    logic [7:0] source[$];
    foreach (sent[i]) if (!seen[sent[i]]) begin
      seen[sent[i]] = 1;
      distinct++;
    end
    for (int i = 0; i < n; i++) source.push_back(payload(i));
    period = (started[$] - started[0]) / (started.size() - 1);
    $display("    Vao    : SPI ghi %0d byte vao TXDATA:%s", n, bytes(source));
    $display("    Ra     : tx phat %0d khung:%s", sent.size(), bytes(sent));
    if (sent == source) $display("    Ket qua: du byte, dung thu tu; %0.1f lenh SPI/byte, %0.1f us/byte, %0.0f byte/s (%0.0f %% toi da)",
                                 real'(commands) / n, period / 1000.0, 1.0e9 / period, 1000.0 * cycles * env.CLK_NS / period);
    else $display("    Ket qua: %0d byte khong duoc phat, %0d khung lap byte cu; SPI bao loi (B6 = 01) %0d/%0d lenh",
                  n - distinct, sent.size() - distinct, rejected, commands);
    summary.push_back($sformatf("%6d | %-9s | %-12s | %3d | %8d | %3d | %3d | %8d | %0.0f", rate, cts, how, n,
                                sent.size(), n - distinct, sent.size() - distinct, rejected, 1.0e9 / period));
  endtask

  // Mọi khung trên tx phải đúng byte mà SPI đã nhận, không thừa, không thiếu
  task automatic check_all(input int n, input host_t host);
    logic [7:0] source[$];
    env.check(sent == accepted, $sformatf("tx phat%s, mong doi%s", bytes(sent), bytes(accepted)));
    if (host != NO_WAIT) begin
      for (int i = 0; i < n; i++) source.push_back(payload(i));
      env.check(sent == source && rejected == 0, "Host cho tx_done ma van mat byte hoac bi bao loi");
    end
    env.read_reg(STAT, 1);
  endtask

  initial begin
    $display("C-18: host ghi qua SPI, IP phat tren tx; muc chip, khung 8N1, SPI 2,5 MHz, 1 lenh SPI = %0.1f us", SPI_CYCLES * 0.04);
    $display("Moi byte can 2 lenh ghi: TXDATA roi CTRL (start_tx). Vao = byte host ghi; Ra = byte giai ma tu chan tx, dang hex.");
    foreach (BAUD[b]) begin
      cycles = CYCLES[b];
      $display("");
      $display("======== BAUD %0d (BAUD = 0x%04h, 1 khung = %0.1f us) ========", RATE[b], BAUD[b], 10 * cycles * 0.04);
      env.reset();
      env.write_reg(CFG_REG, 3);
      env.write_reg(BAUD_REG, BAUD[b]);
      env.read_reg(BAUD_REG, BAUD[b]);

      host_send(N_STREAM, WAIT_PIN);
      check_all(N_STREAM, WAIT_PIN);
      $display("[1] cts_n = 0, host cho chan tx_done = 1 roi ghi TXDATA, CTRL");
      report(RATE[b], N_STREAM, WAIT_PIN, "0", "chan tx_done");

      host_send(N_STREAM, WAIT_STAT);
      check_all(N_STREAM, WAIT_STAT);
      $display("[2] cts_n = 0, host doc STAT qua SPI den khi tx_done = 1 roi ghi TXDATA, CTRL");
      report(RATE[b], N_STREAM, WAIT_STAT, "0", "doc STAT");

      // Bên nhận kéo cts_n = 1 giữa khung, giữ thêm 100 us sau khung; khung sau phải chờ
      fork
        host_send(N_FLOW, WAIT_PIN);
        for (int i = 0; i < N_FLOW; i++) begin
          @(negedge env.tx);
          #(3.3 * cycles * env.CLK_NS);
          env.cts_n = 1;
          wait (env.tx_done === 1'b1);
          #100us;
          env.check(env.tx === 1'b1 && env.tx_done === (i == N_FLOW - 1), "Khung sau phai dang cho cts_n");
          env.cts_n = 0;
        end
      join
      check_all(N_FLOW, WAIT_PIN);
      $display("[3] CO CTS: ben nhan keo cts_n = 1 giua moi khung, giu them 100 us sau khung; host cho chan tx_done");
      report(RATE[b], N_FLOW, WAIT_PIN, "bat/tat", "chan tx_done");

      host_send(N_STREAM, NO_WAIT);
      check_all(N_STREAM, NO_WAIT);
      // Lệnh ghi TXDATA tới sau start_tx đúng một lệnh SPI: bị từ chối khi và chỉ khi khung dài hơn
      env.check((rejected > 0) == (10 * cycles > SPI_CYCLES), "So lenh bi tu choi khac du doan theo thoi gian");
      $display("[4] cts_n = 0, host KHONG cho tx_done: ghi TXDATA, CTRL lien tuc");
      report(RATE[b], N_STREAM, NO_WAIT, "0", "khong cho");
    end
    $display("");
    $display("======== TONG HOP PHAT QUA SPI ========");
    $display("  Baud | cts_n     | Host cho     | Ghi | tx phat  | Mat | Lap | SPI loi  | Khung/s");
    foreach (summary[i]) $display("%s", summary[i]);
    $display("");
    $display("PASS C-18");
    $finish;
  end
endmodule
