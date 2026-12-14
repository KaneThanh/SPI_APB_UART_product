/* Lõi giả lập 2 board. Đọc theo thứ tự: sim_init -> sim_run_until -> line_tick (đường RS-232) -> các hàm nhỏ.
 * Board 2 (Nios) = app.c thật. Board 1 (IP) = mô hình theo spec trong test/mock_hw.c.
 * Cáp RS-232 + CH340 = line_tick: nhịp truyền từng ký tự, khung lệch, RTS/CTS trễ 1 byte. */
#include "sim_core.h"
#include "../test/mock_hw.h"
#include "../app.h"
#include <string.h>

#define PCLK      25000000.0
#define CFG_RXDIS 0x40u

uint32_t sim_cpu_t = 50;          /* 5 µs/vòng: chưa đo trên Nios thật, đổi được bằng board_sim.ini */
uint64_t sim_rx_t_last;

/* Khung của một đầu dây, cùng định dạng CFG của IP: [1:0] số bit - 5, [2] 2 stop, [3] có parity, [4] parity chẵn. */
typedef struct { uint32_t baud; uint8_t cfg; } frame_t;

static struct {
    frame_t pc; int flow, rts;                    /* phía PC, do app gửi gói F, R */
    uint8_t q[8192]; int qh, qn;                  /* byte PC chờ phát (TCP tới gộp, dây phát từng ký tự) */
    int busy; uint8_t cur; uint64_t t_end;        /* byte đang trên dây PC -> IP */
    uint64_t free_at, avail_at, cts_at;           /* dây rảnh lúc nào; hàng đợi có byte lúc nào; CTS bật lúc nào */
    int lag;                                      /* CH340: còn được phát lố 1 byte sau khi CTS tắt */
    int cts;                                      /* CTS phía PC đã báo cho app */
    int tx_seen;                                  /* số byte IP đã phát mà đã chuyển cho app */
    uint8_t out[8192]; int on;                    /* gói sim -> app */
    uint8_t pk[8]; int pn;                        /* gói app -> sim đang ghép dở */
    char lines[16384]; int ln;                    /* lệnh JTAG chờ, firmware đọc chậm hơn app gửi */
} L;

static void out2(uint8_t a, uint8_t b) { if (L.on + 2 <= (int)sizeof L.out) { L.out[L.on++] = a; L.out[L.on++] = b; } }

static double rate(const frame_t *f)
{
    return f->baud;
}
static double ip_rate(void)
{
    uint32_t div = ip.baud & 0xFFF, frac = ip.baud >> 12 & 0xF;
    return div ? PCLK / (16.0 * div + frac) : 0;
}
static int nbits(uint8_t cfg) { return 5 + (cfg & 3); }
static int has_par(uint8_t cfg) { return (cfg & 8) != 0; }
static int frame_len(uint8_t cfg) { return 1 + nbits(cfg) + has_par(cfg) + ((cfg & 4) ? 2 : 1); }
/* Bit parity bên phát sẽ gửi cho byte b (chẵn: tổng số bit 1 kể cả bit parity là chẵn). */
static int par_bit(uint8_t b, uint8_t cfg)
{
    int ones = 0;
    for (int i = 0; i < nbits(cfg); i++) ones += b >> i & 1;
    return (cfg & 16) ? ones & 1 : !(ones & 1);
}

/* Bên nhận (khung rx) lấy mẫu một byte do bên phát (khung tx) gửi. Trả byte nhận được, đặt cờ lỗi.
 * Lấy mẫu theo đúng vị trí bit của bên nhận: lệch baud > 3 % hoặc khác số bit -> lệch hẳn vị trí, coi là rác. */
static uint8_t sample(uint8_t b, frame_t tx, uint32_t rx_baud, uint8_t rx_cfg, int *perr, int *ferr)
{
    uint8_t mask = (uint8_t)((1u << nbits(rx_cfg)) - 1);
    *perr = *ferr = 0;
    double d = rx_baud > rate(&tx) ? rx_baud - rate(&tx) : rate(&tx) - rx_baud;
    if (d > 0.03 * rate(&tx) || nbits(tx.cfg) != nbits(rx_cfg)) { *ferr = 1; return (uint8_t)((b >> 1 | 0x80) & mask); }
    if (has_par(tx.cfg) && !has_par(rx_cfg)) *ferr = !par_bit(b, tx.cfg);              /* bit parity rơi vào chỗ stop */
    else if (!has_par(tx.cfg) && has_par(rx_cfg)) *perr = par_bit(b, rx_cfg) != 1;     /* bit stop (1) bị đọc làm parity */
    else if (has_par(tx.cfg) && ((tx.cfg ^ rx_cfg) & 16)) *perr = 1;                    /* chẵn / lẻ khác nhau */
    return b & mask;
}

static double char_t(uint32_t baud, uint8_t cfg) { return baud ? frame_len(cfg) * 1e7 / baud : 1e9; }   /* 0,1 µs */
static int ip_ready(void) { return !ip.rx_done && !(ip.cfg & CFG_RXDIS); }   /* rts_n = 0 */

/* Đường RS-232, chạy sau mỗi lần đồng hồ ảo trôi (kể cả giữa khung SPI). */
static void line_tick(void)
{
    /* Đồng hồ có thể nhảy cả 100 µs một lần (CPU giả), nên lặp: mọi byte đã tới hạn đều vào IP, theo đúng
     * thứ tự; 2 byte tới trong lúc firmware chưa đọc thì byte sau đè -> overrun, đúng như phần cứng. */
    for (;;) {
        /* 1. Byte PC -> IP phát xong: IP lấy mẫu theo khung của nó. */
        if (L.busy) {
            if (mock_t < L.t_end) break;
            int perr, ferr;
            frame_t ipf = {(uint32_t)(ip_rate() + 0.5), (uint8_t)ip.cfg};
            uint8_t b = sample(L.cur, L.pc, ipf.baud, ipf.cfg, &perr, &ferr);
            L.busy = 0; L.free_at = L.t_end;
            if (!(ip.cfg & CFG_RXDIS)) { mock_pc_send(b, perr, ferr); sim_rx_t_last = L.t_end; }
        }
        /* 2. CTS cho PC = rts_n đảo; báo app khi đổi. CTS bật lại thì CH340 có lại 1 byte "lố". */
        int c = ip_ready();
        if (c != L.cts) { L.cts = c; out2('C', (uint8_t)c); if (c) L.cts_at = mock_t; }
        if (c) L.lag = 1;
        /* 3. Byte kế: PC phát nối đuôi byte trước (không chờ firmware). Bắt tay mà CTS tắt: CH340 dừng sau 1 byte. */
        if (!L.qn || (L.flow && !c && !L.lag)) break;
        if (L.flow && !c) L.lag = 0;
        uint64_t start = L.free_at;
        if (L.avail_at > start) start = L.avail_at;
        if (L.flow && L.cts_at > start) start = L.cts_at;
        L.cur = L.q[L.qh]; L.qh = (L.qh + 1) % (int)sizeof L.q; L.qn--;
        L.busy = 1; L.t_end = start + (uint64_t)char_t(L.pc.baud, L.pc.cfg);
    }
    /* 4. IP -> PC: cts_n của IP = PC RTS tắt (không bắt tay); byte tới PC khi phát xong. */
    ip.tx_hold = !L.flow && !L.rts;
    mock_tx_t = (uint32_t)char_t((uint32_t)(ip_rate() + 0.5), (uint8_t)ip.cfg);
    int done = ip.nsent - (ip.tx_done ? 0 : 1);   /* byte cuối đang phát thì chưa tính */
    while (L.tx_seen < done) {
        int perr, ferr;
        frame_t ipf = {(uint32_t)(ip_rate() + 0.5), (uint8_t)ip.cfg};
        uint8_t b = sample(ip.sent[L.tx_seen++], ipf, L.pc.baud, L.pc.cfg, &perr, &ferr);
        out2('D', (perr || ferr) ? '?' : b);       /* SerialPort.ParityReplace mặc định '?' */
    }
    if (L.tx_seen == ip.nsent && ip.tx_done) ip.nsent = L.tx_seen = 0;   /* tránh đầy mảng sent[] khi chạy lâu */
}

void sim_init(void)
{
    memset(&L, 0, sizeof L);
    L.pc.baud = 115200; L.pc.cfg = 0x03; L.rts = 1; L.cts = -1; L.lag = 1;
    mock_reset();
    ip.tx_auto = 0;
    mock_advance_hook = line_tick;
    app_init();
}

/* Gói app -> sim: 'D' b | 'F' baud(4, LE) cfg flow | 'R' on. TCP có thể cắt gói ở bất kỳ đâu. */
void sim_from_app(const uint8_t *buf, int n)
{
    for (int i = 0; i < n; i++) {
        L.pk[L.pn++] = buf[i];
        int need = L.pk[0] == 'F' ? 7 : 2;
        if (L.pk[0] != 'F' && L.pk[0] != 'D' && L.pk[0] != 'R') { L.pn = 0; continue; }   /* byte lạ: bỏ, đồng bộ lại */
        if (L.pn < need) continue;
        if (L.pk[0] == 'D' && !L.qn) L.avail_at = mock_t;   /* PC bắt đầu phát từ lúc app gửi (sau byte cũ) */
        if (L.pk[0] == 'D' && L.qn < (int)sizeof L.q) { L.q[(L.qh + L.qn) % (int)sizeof L.q] = L.pk[1]; L.qn++; }
        if (L.pk[0] == 'R') L.rts = L.pk[1] != 0;
        if (L.pk[0] == 'F') {
            L.pc.baud = (uint32_t)L.pk[1] | (uint32_t)L.pk[2] << 8 | (uint32_t)L.pk[3] << 16 | (uint32_t)L.pk[4] << 24;
            L.pc.cfg = L.pk[5] & 0x1F; L.flow = L.pk[6] != 0;
        }
        L.pn = 0;
    }
}

void sim_jtag_line(const char *line)
{
    int len = (int)strlen(line);
    if (L.ln + len + 2 > (int)sizeof L.lines) return;            /* app gửi quá dồn: bỏ, giống FIFO JTAG đầy */
    memcpy(L.lines + L.ln, line, len); L.ln += len; L.lines[L.ln++] = '\n'; L.lines[L.ln] = 0;
}

/* Đưa lệnh chờ vào FIFO giả của firmware từng dòng, khi firmware đã đọc hết dòng trước. */
static void feed_jtag(void)
{
    if (!L.ln || !mock_jtag_idle()) return;
    char *nl = memchr(L.lines, '\n', L.ln);
    int len = (int)(nl - L.lines) + 1;
    char one[256]; int k = len < 255 ? len : 255;
    memcpy(one, L.lines, k); one[k] = 0;
    mock_jtag_feed(one);
    memmove(L.lines, L.lines + len, L.ln - len + 1); L.ln -= len;
}

void sim_run_until(uint64_t t)
{
    mock_cpu_t = sim_cpu_t ? sim_cpu_t : 1;     /* luôn > 0 để đồng hồ chắc chắn tiến */
    while (mock_t < t) { feed_jtag(); app_step(); }
}

int sim_take_to_app(uint8_t *buf, int max)
{
    int n = L.on < max ? L.on : max;
    memcpy(buf, L.out, n); memmove(L.out, L.out + n, L.on - n); L.on -= n;
    return n;
}

int sim_take_jtag(char *buf, int max)
{
    int n = (int)strlen(mock_out);
    if (n > max) n = max;
    memcpy(buf, mock_out, n); memmove(mock_out, mock_out + n, strlen(mock_out) - n + 1);
    return n;
}
