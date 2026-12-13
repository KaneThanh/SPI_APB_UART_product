// SVA A-06…A-11 (TESTPLAN mục 5.5), gắn bằng bind nên mọi ca có DUT RTL đều kiểm.
// Chỉ đọc cổng của module đích; trạng thái không có ở cổng (IER, tx_dis, frame_err, overrun) suy từ giao dịch APB.

// Gắn vào uart_regs: A-06 (irq), A-07 (rts_n), A-08 (tx_done sau start_tx).
module regs_sva
  (input pclk, input presetn,
   input psel, input penable, input pwrite, input [11:0] paddr, input [3:0] pstrb, input [31:0] pwdata,
   input pslverr, input srst, input tx_done, input rx_valid, input rx_ferr, input rx_dis,
   input rx_done, input parity_err, input rts_n, input irq);
  bit reset_seen = 0;
  always @(negedge presetn) reset_seen = 1;

  logic [2:0] ier;
  logic tx_dis, ferr, ovr;
  wire wr       = psel && penable && pwrite && !pslverr;
  wire rd_rx    = psel && penable && !pwrite && paddr == 12'h004;
  wire soft_wr  = wr && paddr == 12'h00c && pstrb[1] && pwdata[8];
  wire in_srst     = soft_wr || srst;
  wire start_ok = wr && paddr == 12'h00c && pstrb[0] && pwdata[0] && !soft_wr && !tx_dis && tx_done;

  always @(posedge pclk or negedge presetn)
    if (!presetn)
      {ier, tx_dis, ferr, ovr} <= '0;
    else if (in_srst)
      {ier, tx_dis, ferr, ovr} <= '0;
    else begin
      if (wr && pstrb[0] && paddr == 12'h018) ier <= pwdata[2:0];
      if (wr && pstrb[0] && paddr == 12'h008) tx_dis <= pwdata[5];
      if (rx_valid && rx_done && !rd_rx) ovr <= 1'b1;
      else if (rx_valid) {ferr, ovr} <= {rx_ferr, 1'b0};
      else if (rd_rx) {ferr, ovr} <= '0;
    end

  wire want_irq = (ier[0] && tx_done) || (ier[1] && rx_done) || (ier[2] && (parity_err || ferr || ovr));
  wire want_rts = rx_dis || rx_done;

  // "trong ≤ 2 chu kỳ": chỉ xét khi giá trị mong đợi đã đứng yên qua 3 mẫu liên tiếp
  wire irq_settled = reset_seen && presetn && $past(presetn, 2, , @(posedge pclk)) &&
                     want_irq == $past(want_irq, 1, , @(posedge pclk)) &&
                     want_irq == $past(want_irq, 2, , @(posedge pclk));
  wire rts_settled = reset_seen && presetn && $past(presetn, 2, , @(posedge pclk)) && !in_srst &&
                     !$past(in_srst, 1, , @(posedge pclk)) && !$past(in_srst, 2, , @(posedge pclk)) &&
                     want_rts == $past(want_rts, 1, , @(posedge pclk)) &&
                     want_rts == $past(want_rts, 2, , @(posedge pclk));

  a06: assert property (@(posedge pclk) disable iff (!presetn) irq_settled |-> irq === want_irq)
    else $fatal(1, "%m A-06 irq=%b expected=%b", $sampled(irq), $sampled(want_irq));
  a07: assert property (@(posedge pclk) disable iff (!presetn) rts_settled |-> rts_n === want_rts)
    else $fatal(1, "%m A-07 rts_n=%b expected=%b", $sampled(rts_n), $sampled(want_rts));
  a08: assert property (@(posedge pclk) disable iff (!presetn) reset_seen && start_ok |=> !tx_done)
    else $fatal(1, "%m A-08 tx_done=1 after accepted start_tx");

  a06_active: cover property (@(posedge pclk) disable iff (!presetn) irq_settled && want_irq);
  a07_active: cover property (@(posedge pclk) disable iff (!presetn) rts_settled && want_rts);
  a08_active: cover property (@(posedge pclk) disable iff (!presetn) reset_seen && start_ok);
endmodule

// Gắn vào apb_uart_core: A-09, A-10 (chờ cts_n), A-11 (rts_n trong reset mềm).
module core_sva
  (input pclk, input presetn,
   input psel, input penable, input pwrite, input [11:0] paddr, input [3:0] pstrb, input [31:0] pwdata,
   input pslverr, input cts_n, input tx, input rts_n, input stat_tx_done);
  bit reset_seen = 0;
  always @(negedge presetn) reset_seen = 1;

  int cts_high;          // số sườn liên tiếp đã thấy cts_n = 1 (bão hoà ở 3, qua được 2 FF đồng bộ)
  logic done_q, blocked_q;
  wire soft_wr = psel && penable && pwrite && !pslverr && paddr == 12'h00c && pstrb[1] && pwdata[8];
  // blocked: khung được nhận khi cts_n đã cao đủ lâu và vẫn cao, nên bộ phát phải còn đang chờ
  wire blocked = !stat_tx_done && cts_n && (blocked_q || (done_q && cts_high == 3));

  always @(posedge pclk or negedge presetn)
    if (!presetn) begin
      cts_high  <= 0;
      done_q    <= 1'b0;
      blocked_q <= 1'b0;
    end else begin
      cts_high  <= !cts_n ? 0 : (cts_high < 3 ? cts_high + 1 : 3);
      done_q    <= stat_tx_done;
      blocked_q <= blocked;
    end

  a09: assert property (@(posedge pclk) disable iff (!presetn) reset_seen && blocked |-> tx === 1'b1)
    else $fatal(1, "%m A-09 tx moved while waiting for cts_n");
  a10: assert property (@(posedge pclk) disable iff (!presetn)
    reset_seen && blocked_q && !cts_n |-> tx ##1 tx)
    else $fatal(1, "%m A-10 start bit too early after cts_n fell");
  a11: assert property (@(posedge pclk) disable iff (!presetn) reset_seen && soft_wr |=> rts_n ##1 rts_n)
    else $fatal(1, "%m A-11 rts_n low during soft reset");

  a09_active: cover property (@(posedge pclk) disable iff (!presetn) reset_seen && blocked);
  a10_active: cover property (@(posedge pclk) disable iff (!presetn) reset_seen && blocked_q && !cts_n);
  a11_active: cover property (@(posedge pclk) disable iff (!presetn) reset_seen && soft_wr);
endmodule

// Top phụ: run.py nạp cùng top của ca để hai bind có hiệu lực.
module sva_bind;
  bind uart_regs regs_sva sva_regs (.*);
  bind apb_uart_core core_sva sva_core (.*);
endmodule
