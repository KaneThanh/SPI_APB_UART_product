/* Firmware Nios V: điều khiển IP UART trên FPGA1 qua SPI, echo, hiển thị, nói chuyện với app PC qua JTAG UART.
 * Đọc theo thứ tự: app_init -> app_step -> từng hàm service_* -> các hàm nhỏ ở trên cùng. */
#include "app.h"
#include "hal.h"
#include "uart_ip.h"
#include "display.h"
#include <stdlib.h>
#include <string.h>

/* Hàng đợi echo: byte nhận rồi, chờ TX rảnh để gửi lại. Echo luôn chậm hơn nhận (IP không có FIFO phát:
 * giữa 2 byte phát có >= 2 khung SPI), nên chuỗi dài làm hàng đợi dài dần. 8192 byte (nửa SRAM còn lại của STM32F103, 20 KB)
 * đủ cho chuỗi ~8000 byte lúc echo bị hoãn; dài hơn thì bỏ echo và đếm drop. */
#define QSIZE        8192
#define T_MARGIN_US  5      /* biên của ngân sách echo: 3 khung SPI + 5 µs phải <= 1 ký tự */
#define T_NET_MS     50     /* lưới STAT: đọc STAT để bù khi dây trạng thái chập chờn */
#define T_SLOW_MS    5      /* việc chậm (dòng ST, LED/HEX, đổi cấu hình) tối đa mỗi 5 ms khi RX yên */
#define T_QUIET_MS   2      /* việc chậm chờ đường RX yên 2 ms: vẽ LED/HEX, ghép dòng ST vẫn tốn vài chục µs */
#define T_FORCE_MS   500    /* nhưng không hoãn quá 500 ms, để lệnh PC vẫn chạy khi đang nhận chuỗi dài */
#define IER_ERR      0x4u   /* chỉ err_ie: dây irq = 1 nghĩa là byte đang chờ có lỗi (tx/rx đã có dây riêng) */
#define T_FAULT_MS   2000   /* chờ đổi cấu hình quá lâu -> fault; TX chờ quá lâu -> chỉ EV */
#define T_SPIERR_MS  500    /* LEDR17 sáng sau mỗi lỗi SPI */
#define T_DEBOUNCE   20
#define T_DISPLAY    100
#define OUT_SIZE     1024   /* bộ đệm chữ gửi PC: JTAG chậm, firmware không được đứng chờ */
#define SW_HOLD      4u     /* SW2 = 1: tạm dừng đọc RXDATA (demo overrun) */

/* n[]: thứ tự đúng giao thức "n=a/b/c/d/e/f". */
enum { N_RX, N_ECHO, N_PARITY, N_FRAME, N_OVERRUN, N_PSLVERR };

static struct {
    int echo, fault, dirty;                       /* dirty: có thay đổi cần gửi dòng ST */
    int hold_cmd, hold_last;                      /* lệnh HOLD 1 từ PC; HOLD thật = hold_cmd hoặc SW2 */
    uint32_t stat, rx, cfg, baud, ier, b6;        /* giá trị đọc lại gần nhất từ IP */
    uint32_t n[6];
    uint8_t rx_count;                             /* số byte nhận trên HEX, KEY0 xoá */
    uint8_t q[QSIZE]; int qh, qn;
    uint8_t log[256];                             /* 256 byte nhận gần nhất, cho lệnh LOG (xem payload không qua echo) */
    int log_on; uint32_t log_pos, log_end;        /* LOG đang in: byte tuyệt đối kế tiếp, và N_RX lúc nhận lệnh */
    uint32_t tspi, sum;                      /* 1 lần đọc/ghi IP lâu nhất (chu kỳ); tổng mọi byte RXDATA đã đọc (mod 2^32) */
    uint32_t mis, drop, tmax, tslow;              /* dây lệch STAT; echo bỏ vì đầy; vòng nhanh / vòng chậm lâu nhất (chu kỳ) */
    uint32_t last_net, last_slow, last_rx;
    int echo_inline;                              /* 1: echo ngay trong vòng nhận; 0: chỉ echo khi RX yên */
    uint32_t spi_err_until, tx_since, cfg_since, last_disp;
    int tx_waiting;
    int cfg_pending, want_cfg_on, want_baud_on; uint32_t want_cfg, want_baud;
    int key_cand, key_stable; uint32_t key_since;
    char line[40]; int len;
    char out[OUT_SIZE]; int oh, on;               /* hàng đợi chữ gửi JTAG (vòng) */
} s;

/* Đưa cả chuỗi vào hàng đợi, hoặc không đưa gì (tránh nửa dòng). Trả 0 nếu không đủ chỗ. */
static int out_put(const char *str)
{
    int len = (int)strlen(str);
    if (len > OUT_SIZE - s.on) return 0;
    for (int i = 0; i < len; i++) s.out[(s.oh + s.on + i) % OUT_SIZE] = str[i];
    s.on += len;
    return 1;
}

/* Mỗi bước đẩy chữ ra JTAG đến khi FIFO đầy; không bao giờ đứng chờ. */
static void service_out(void)
{
    while (s.on && hal_jtag_try_putc(s.out[s.oh])) { s.oh = (s.oh + 1) % OUT_SIZE; s.on--; }
}

static int hold_on(void) { return s.hold_cmd || (hal_sw() & SW_HOLD); }

/* Ghép chuỗi bằng tay thay snprintf: Nios V/m (rv32i) không có lệnh chia, snprintf in thập phân phải chia
 * 10 cho từng chữ số (~1-2 ms mỗi dòng ST). Hex chỉ cần dịch bit. p là con trỏ ghi, trả con trỏ mới. */
static char *put_str(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *put_hex(char *p, uint32_t v, int min_digits)
{
    int n = 8;
    while (n > min_digits && !(v >> (4 * (n - 1)))) n--;       /* bỏ số 0 đầu, giữ tối thiểu min_digits */
    while (n--) *p++ = "0123456789ABCDEF"[v >> (4 * n) & 0xF];
    return p;
}

static void ev(const char *msg)
{
    char buf[64], *p = put_str(buf, "EV ");
    int len = 0;
    while (msg[len] && len < (int)sizeof buf - 5) len++;
    memcpy(p, msg, len); p += len; *p++ = '\n'; *p = 0;
    out_put(buf);                                 /* đầy thì bỏ sự kiện: không được làm chậm nhận byte */
}

static void set_fault(const char *why) { s.fault = 1; ev(why); s.dirty = 1; }

/* Mọi truy cập IP đi qua 2 hàm này để đếm lỗi SPI (B6) ở một chỗ. */
static void note_b6(uint8_t b6)
{
    s.b6 = b6;
    if (b6) { s.n[N_PSLVERR]++; s.spi_err_until = hal_ms() + T_SPIERR_MS; s.dirty = 1; }
}
/* Đo thời gian 1 khung SPI (max): cho biết SPI thật chạy bao lâu, tách khỏi thời gian vòng lặp. */
static void note_tspi(uint32_t t0)
{
    uint32_t dt = hal_cycles() - t0;
    if (dt > s.tspi) s.tspi = dt;
}
static uint32_t rd(int idx)
{
    uint32_t v, t0 = hal_cycles();
    note_b6(ip_read(idx, &v)); note_tspi(t0);
    return v;
}
static void wr(int idx, uint32_t v)
{
    uint32_t t0 = hal_cycles();
    note_b6(ip_write(idx, v)); note_tspi(t0);
}

/* Thời gian 1 ký tự (µs) theo CFG/BAUD, pclk 25 MHz: số bit × (16·div_int + div_frac) / 25. Có phép chia: chỉ gọi lúc chậm. */
static uint32_t char_time_us(uint32_t cfg, uint32_t baud)
{
    uint32_t nbits = 1 + (5 + (cfg & 3)) + ((cfg >> 3) & 1) + ((cfg & 4) ? 2 : 1);   /* start + data + parity + stop */
    return nbits * (16 * (baud & 0xFFF) + (baud >> 12)) / 25;
}

/* Echo trong vòng nhận cần 3 khung SPI (RXDATA, TXDATA, CTRL) gọn trong 1 ký tự, nếu không byte sau đè byte trước (overrun).
 * Không đủ ngân sách thì hoãn echo đến lúc RX yên. tspi lấy từ phép đo thật nên SPI chậm cũng tự được tính. */
static void update_budget(void)
{
    s.echo_inline = 3 * hal_cycles_to_us(s.tspi) + T_MARGIN_US <= char_time_us(s.cfg, s.baud);
}

/* Đọc lại cấu hình sau khi ghi: IP có thể từ chối (E4, E5) mà không báo gì khác ngoài pslverr. */
static void read_config(void)
{
    s.cfg = rd(REG_CFG) & 0x7F;
    s.baud = rd(REG_BAUD) & 0xFFFF;
    s.ier = rd(REG_IER) & 7;
    update_budget();                              /* đổi BAUD/CFG là đổi độ dài ký tự: tính lại ngay */
}

/* Trả 1 nếu đã đưa được dòng ST vào hàng đợi. Không đủ chỗ: giữ dirty, lần sau gửi bản mới nhất. */
static int print_st(uint32_t pins)
{
    /* Mọi số đều hex (app PC đọc hex). Thứ tự trường giữ như cũ: "ST stat= rx= cfg= baud= ier= pin= b6= n=a/b/c/d/e/f hold= mis= tmax= drop= tslow= tspi= sum=". */
    /* Tệ nhất: 8 chữ số hex cho 6 bộ đếm n + mis/tmax/drop/tslow/tspi/sum, tổng ~202 byte kể cả "\n\0". */
    char buf[208], *p = buf;
    p = put_str(p, "ST stat="); p = put_hex(p, s.stat, 2);
    p = put_str(p, " rx=");     p = put_hex(p, s.rx, 2);
    p = put_str(p, " cfg=");    p = put_hex(p, s.cfg, 2);
    p = put_str(p, " baud=");   p = put_hex(p, s.baud, 4);
    p = put_str(p, " ier=");    p = put_hex(p, s.ier, 1);
    p = put_str(p, " pin=");
    *p++ = pins & PIN_TX_DONE ? '1' : '0'; *p++ = pins & PIN_RX_DONE ? '1' : '0';
    *p++ = pins & PIN_PARITY_ERR ? '1' : '0'; *p++ = pins & PIN_IRQ ? '1' : '0';
    p = put_str(p, " b6=");     p = put_hex(p, s.b6, 2);
    p = put_str(p, " n=");
    for (int i = 0; i < 6; i++) { if (i) *p++ = '/'; p = put_hex(p, s.n[i], 1); }
    p = put_str(p, " hold=");   *p++ = hold_on() ? '1' : '0';
    p = put_str(p, " mis=");    p = put_hex(p, s.mis, 1);
    p = put_str(p, " tmax=");   p = put_hex(p, hal_cycles_to_us(s.tmax), 1);   /* phép chia duy nhất, chỉ khi in */
    p = put_str(p, " drop=");   p = put_hex(p, s.drop, 1);
    p = put_str(p, " tslow=");  p = put_hex(p, hal_cycles_to_us(s.tslow), 1);
    p = put_str(p, " tspi=");   p = put_hex(p, hal_cycles_to_us(s.tspi), 1);
    p = put_str(p, " sum=");    p = put_hex(p, s.sum, 1);
    *p++ = '\n'; *p = 0;
    return out_put(buf);
}

void app_init(void)
{
    memset(&s, 0, sizeof s);
    s.echo = 1;
    s.last_slow = (uint32_t)-T_SLOW_MS;          /* việc chậm (dòng ST đầu tiên) chạy ngay vòng đầu */
    s.last_rx = (uint32_t)-T_QUIET_MS;
    /* Sau reset IP là 5N1 (CFG = 0); đặt 8N1 115200. IER chỉ bật err_ie: nếu bật cả tx_done_ie thì
     * dây irq = 1 suốt lúc IP rảnh và mất nghĩa "byte có lỗi". */
    wr(REG_BAUD, 0x900D);
    wr(REG_CFG, 0x03);
    wr(REG_IER, IER_ERR);
    read_config();
    s.stat = rd(REG_STAT) & 0xFF;
    if (s.cfg != 0x03 || s.baud != 0x900D || s.ier != IER_ERR) set_fault("init: doc lai CFG/BAUD/IER sai");
    ev("boot");
    s.dirty = 1;
}

/* Trạng thái để điều khiển: 4 dây GPIO là đường nhanh (không tốn khung SPI nào). Đọc STAT qua SPI mỗi
 * vòng tốn 22,4 µs -> 4 khung/byte = 89,6 µs > 86,8 µs ở 115200 (overrun). Dây breadboard từng chập chờn,
 * nên cứ 50 ms đọc STAT một lần ("lưới"): lệch thì đếm mis, và bit dây bỏ sót vẫn được xử lý.
 * Trả về dạng PIN_*; *stat_ok = 1 nếu *stat là STAT vừa đọc trong vòng này. */
static uint32_t ctl_flags(uint32_t now, uint32_t pins, uint32_t *stat, int *stat_ok)
{
    *stat_ok = 0;
    if (now - s.last_net < T_NET_MS) return pins;
    s.last_net = now;
    *stat = rd(REG_STAT) & 0xFF; *stat_ok = 1;
    s.stat = *stat;
    uint32_t from_stat = (*stat & STAT_TX_DONE ? PIN_TX_DONE : 0) | (*stat & STAT_RX_DONE ? PIN_RX_DONE : 0);
    /* STAT đọc sau dây ~1 khung SPI: cờ có thể đổi trong khoảng đó. Lấy mẫu dây lần nữa ngay sau STAT;
     * chỉ khi CẢ HAI mẫu đều lệch STAT mới là dây hỏng (cờ đổi giữa chừng thì một mẫu sẽ khớp). */
    uint32_t pins2 = hal_gpio_in(), m = PIN_TX_DONE | PIN_RX_DONE;
    if ((from_stat ^ pins) & (from_stat ^ pins2) & m) { s.mis++; s.dirty = 1; }
    return pins | from_stat;
}

/* ---------- Nhận byte: khi dây (hoặc lưới) báo rx_done. Trả 1 nếu đã đọc một byte ---------- */
static int service_rx(uint32_t now, uint32_t flags, uint32_t stat, int stat_ok)
{
    if (!(flags & PIN_RX_DONE) || hold_on()) return 0;   /* HOLD: để byte nằm trong IP, byte sau sẽ overrun */
    /* Byte không lỗi: bỏ qua STAT để chỉ tốn 1 khung. Dây irq (IER = err_ie) báo lỗi: phải đọc STAT
     * TRƯỚC RXDATA, vì đọc RXDATA xoá cờ lỗi. Đọc dây LẠI ngay đây, không dùng giá trị đầu vòng: byte sau
     * có thể tới giữa vòng (overrun) và cờ sẽ mất khi đọc RXDATA (thấy trên board: mất byte mà overrun = 0). */
    if (!stat_ok) stat = (hal_gpio_in() & (PIN_IRQ | PIN_PARITY_ERR)) ? rd(REG_STAT) & 0xFF : STAT_RX_DONE;
    s.stat = stat;
    s.rx = rd(REG_RXDATA) & 0xFF;
    s.sum += s.rx;                                    /* app PC so với số byte nó gửi: tách mất ở chặng IP hay chặng USB */
    s.log[s.n[N_RX] & 0xFF] = (uint8_t)s.rx;     /* & 0xFF: vòng 256, không phép chia trong vòng nhanh */
    s.n[N_RX]++; s.rx_count++; s.last_rx = now;
    if (s.stat & STAT_PARITY_ERR) s.n[N_PARITY]++;
    if (s.stat & STAT_FRAME_ERR)  s.n[N_FRAME]++;
    if (s.stat & STAT_OVERRUN)    s.n[N_OVERRUN]++;
    if (s.echo) {
        if (s.qn < QSIZE) { s.q[(s.qh + s.qn) % QSIZE] = (uint8_t)s.rx; s.qn++; }
        else s.drop++;                                    /* hàng đợi đầy: bỏ byte echo, vẫn đếm nhận */
    }
    s.dirty = 1;
    return 1;
}

/* ---------- Echo: mỗi bước gửi tối đa 1 byte, chỉ khi TX rảnh (tránh E3) ---------- */
static void service_tx(uint32_t now, uint32_t pins)
{
    /* tx_done = 0 quá 2 s: thường là IP cố ý chờ cts_n (demo bắt tay luồng), nên chỉ báo 1 dòng EV,
     * không bật fault. tx_waiting: 1 = đang đếm, 2 = đã báo (để không báo lặp). */
    if (pins & PIN_TX_DONE) s.tx_waiting = 0;
    else if (!s.tx_waiting) { s.tx_waiting = 1; s.tx_since = now; }
    else if (s.tx_waiting == 1 && now - s.tx_since > T_FAULT_MS) { s.tx_waiting = 2; ev("TX cho qua 2 s (cts_n = 1?)"); }

    if (!s.echo_inline && now - s.last_rx < T_QUIET_MS) return;   /* hết ngân sách: không để echo chen vào lúc đang nhận */
    if (s.qn == 0 || !(pins & PIN_TX_DONE)) return;
    wr(REG_TXDATA, s.q[s.qh]);
    wr(REG_CTRL, CTRL_START_TX);
    s.qh = (s.qh + 1) % QSIZE; s.qn--;
    s.n[N_ECHO]++; s.dirty = 1;
}

/* ---------- Đổi cấu hình: chờ IP rảnh -> ghi BAUD, CFG -> đọc lại; quá 2 s -> fault ---------- */
static void service_config(uint32_t now, uint32_t pins)
{
    if (!s.cfg_pending) return;
    if (now - s.cfg_since > T_FAULT_MS) { s.cfg_pending = 0; set_fault("doi cau hinh: IP ban qua 2 s"); return; }
    if (!(pins & PIN_TX_DONE)) return;                     /* đang phát: chưa cần đọc SPI */
    if (rd(REG_STAT) & STAT_RX_BUSY) return;               /* đang nhận */
    if (s.want_baud_on) wr(REG_BAUD, s.want_baud);
    if (s.want_cfg_on)  wr(REG_CFG, s.want_cfg);
    read_config();
    if ((s.want_baud_on && s.baud != s.want_baud) || (s.want_cfg_on && s.cfg != s.want_cfg))
        set_fault("doi cau hinh: doc lai khong khop (IP tu choi)");
    s.cfg_pending = s.want_cfg_on = s.want_baud_on = 0;
    s.dirty = 1;
}

/* ---------- Lệnh từ PC: CFG HH, BAUD HHHH, IER H, ECHO 0|1, HOLD 0|1, DUMP ---------- */
static int parse_hex(const char *p, uint32_t max, uint32_t *out)
{
    char *end;
    if (!*p) return 0;
    unsigned long v = strtoul(p, &end, 16);
    if (*end || v > max) return 0;
    *out = (uint32_t)v; return 1;
}

/* In dần các dòng LOG trong việc chậm: mỗi dòng 32 byte "LG <idx> <hex>", cuối cùng "LG END <n>".
 * out_put từ chối khi hàng đợi chữ đầy thì dừng, lần việc chậm sau in tiếp: không mất dòng, không đứng chờ JTAG.
 * shortcut: byte mới tới trong lúc in có thể đè ô chưa in (vòng 256); chạy LOG khi PC đã ngừng gửi. */
static void service_log(void)
{
    while (s.log_on) {
        char buf[96], *p;
        if (s.log_pos >= s.log_end) {
            p = put_hex(put_str(buf, "LG END "), s.log_end, 1); *p++ = '\n'; *p = 0;
            if (out_put(buf)) s.log_on = 0;
            return;
        }
        uint32_t n = s.log_end - s.log_pos < 32 ? s.log_end - s.log_pos : 32;
        p = put_hex(put_str(buf, "LG "), s.log_pos, 1); *p++ = ' ';
        for (uint32_t i = 0; i < n; i++) p = put_hex(p, s.log[(s.log_pos + i) & 0xFF], 2);
        *p++ = '\n'; *p = 0;
        if (!out_put(buf)) return;
        s.log_pos += n;
    }
}

static void handle_command(const char *c, uint32_t now)
{
    uint32_t v;
    if (!strncmp(c, "CFG ", 4) && parse_hex(c + 4, 0x7F, &v))         { s.want_cfg = v; s.want_cfg_on = 1; }
    else if (!strncmp(c, "BAUD ", 5) && parse_hex(c + 5, 0xFFFF, &v))  { s.want_baud = v; s.want_baud_on = 1; }
    else if (!strncmp(c, "IER ", 4) && parse_hex(c + 4, 7, &v))        { wr(REG_IER, v); s.ier = rd(REG_IER) & 7; s.dirty = 1; return; }
    else if (!strcmp(c, "ECHO 0") || !strcmp(c, "ECHO 1"))             { s.echo = c[5] == '1'; s.dirty = 1; return; }
    else if (!strcmp(c, "HOLD 0") || !strcmp(c, "HOLD 1"))             { s.hold_cmd = c[5] == '1'; s.dirty = 1; return; }
    /* DUMP không đọc RXDATA: đọc RXDATA sẽ xoá cờ rx mà người dùng đang muốn xem. */
    else if (!strcmp(c, "LOG"))                                         { s.log_end = s.n[N_RX]; s.log_pos = s.log_end > 256 ? s.log_end - 256 : 0; s.log_on = 1; return; }
    else if (!strcmp(c, "DUMP"))                                        { read_config(); s.stat = rd(REG_STAT) & 0xFF; s.dirty = 1; return; }
    else { ev("lenh khong hieu"); return; }
    if (!s.cfg_pending) { s.cfg_pending = 1; s.cfg_since = now; }      /* CFG / BAUD: để FSM ghi khi rảnh */
}

/* Trả 1 nếu đã chạy một lệnh (lệnh có thể đọc/ghi IP qua SPI: vòng này tính vào tslow, không vào tmax). */
static int service_jtag(uint32_t now)
{
    int ch, ran = 0;
    while ((ch = hal_jtag_getc()) >= 0) {
        if (ch == '\r') continue;
        if (ch == '\n') { s.line[s.len] = 0; if (s.len) { handle_command(s.line, now); ran = 1; } s.len = 0; }
        else if (s.len < (int)sizeof s.line - 1) s.line[s.len++] = (char)ch;
    }
    return ran;
}

/* ---------- KEY0: chống dội 20 ms, xoá số byte nhận khi nhấn ---------- */
static void service_key(uint32_t now)
{
    int raw = hal_key() & 1;
    if (raw != s.key_cand) { s.key_cand = raw; s.key_since = now; return; }
    if (raw != s.key_stable && now - s.key_since >= T_DEBOUNCE) {
        s.key_stable = raw;
        if (raw) s.rx_count = 0;
    }
}

/* ---------- LED, HEX: cập nhật mỗi 100 ms ---------- */
static void service_display(uint32_t now, uint32_t pins)
{
    if (!s.dirty && now - s.last_disp < T_DISPLAY) return;   /* đổi trạng thái thì hiện ngay, còn lại 100 ms/lần */
    s.last_disp = now;
    uint32_t r = (s.stat & 0xFF) | (uint32_t)s.fault << 8
               | (uint32_t)!!(pins & PIN_IRQ) << 13 | (uint32_t)!!(pins & PIN_PARITY_ERR) << 14
               | (uint32_t)!!(pins & PIN_RX_DONE) << 15 | (uint32_t)!!(pins & PIN_TX_DONE) << 16
               | (uint32_t)((int32_t)(s.spi_err_until - now) > 0) << 17;
    hal_ledr(r);                                 /* LEDR12..9 (chân SPI) do RTL kéo dài xung, không qua CPU */
    hal_ledg((s.rx & 0xFF) | (uint32_t)s.echo << 8);
    uint8_t seg[8];
    display_render(seg, (hal_sw() >> 1) & 1, s.baud, s.cfg, s.rx_count, (uint8_t)s.rx);
    if (hold_on()) seg[3] = 0x76;                /* HEX3 = H: đang HOLD (ô này trống ở cả hai màn) */
    hal_hex(seg);
}

/* Việc chậm chỉ chạy khi đường RX yên (không có byte chờ, không nhận gì trong 2 ms), tối đa mỗi 5 ms,
 * và không hoãn quá 500 ms. Việc chậm gom lại một chỗ để vòng nhận byte luôn ngắn. */
static int slow_due(uint32_t now, uint32_t flags)
{
    if (now - s.last_slow < T_SLOW_MS) return 0;
    int quiet = (!(flags & PIN_RX_DONE) || hold_on()) && now - s.last_rx >= T_QUIET_MS;
    return quiet || now - s.last_slow >= T_FORCE_MS;
}

void app_step(void)
{
    uint32_t t0 = hal_cycles(), now = hal_ms();
    uint32_t pins = hal_gpio_in(), stat = 0;
    int stat_ok;
    uint32_t flags = ctl_flags(now, pins, &stat, &stat_ok);
    /* Đường nhanh: mỗi vòng tối đa 1 byte nhận + 1 byte echo. Sau RXDATA/CTRL, dây sẽ đổi ở vòng sau. */
    service_rx(now, flags, stat, stat_ok);
    service_tx(now, flags);
    service_key(now);                            /* 1 lần đọc PIO, rẻ; chống dội cần mẫu dày */
    int busy = service_jtag(now);                /* thường chỉ 1 lần đọc PIO (FIFO rỗng); lệnh PC chạy ngay */
    if (slow_due(now, flags)) {
        busy = 1;
        s.last_slow = now;
        service_config(now, flags);
        update_budget();                         /* tspi có thể đã lớn thêm kể từ lần đọc cấu hình */
        service_display(now, pins);
        if (hold_on() != s.hold_last) { s.hold_last = hold_on(); s.dirty = 1; }   /* gạt SW2: báo app */
        if (s.dirty && print_st(hal_gpio_in())) s.dirty = 0;
        service_log();
    }
    service_out();
    uint32_t dt = hal_cycles() - t0;             /* chu kỳ; đổi ra µs lúc in, để vòng lặp không có phép chia */
    /* tmax = vòng nhanh (quyết định overrun, so với 1 ký tự); tslow = vòng có lệnh PC hoặc việc chậm,
     * vốn chỉ chạy khi RX yên nên dài cũng không mất byte. */
    if (busy) { if (dt > s.tslow) s.tslow = dt; }
    else if (dt > s.tmax) s.tmax = dt;
}
