/* Mô hình IP apb_uart + cầu SPI, viết theo spec (không theo RTL), đủ cho test firmware. */
#include "mock_hw.h"
#include "../hal.h"
#include <string.h>

mock_ip_t ip;
uint32_t mock_sw, mock_key, mock_ledr, mock_ledg;
uint8_t mock_seg[8];
char mock_out[8192];
int mock_jtag_full;
int mock_pins_broken;
uint32_t mock_pin_stuck0;
uint8_t mock_last_mosi[7], mock_last_miso[7];
uint64_t mock_t;
uint32_t mock_frame_t, mock_tx_t, mock_cpu_t;
void (*mock_advance_hook)(void);
void (*mock_after_gpio)(void);
int mock_nrd[16], mock_nwr[16];
uint8_t mock_log[4096]; int mock_nlog;
static char jtag_in[256];
static int jtag_pos;
static const uint8_t *st_buf;               /* lịch PC gửi liên tục (mock_stream) */
static int st_n, st_i;
static uint64_t st_t0, tx_end;
static uint32_t st_char;

void mock_count_reset(void) { memset(mock_nrd, 0, sizeof mock_nrd); memset(mock_nwr, 0, sizeof mock_nwr); mock_nlog = 0; }

void mock_reset(void)
{
    memset(&ip, 0, sizeof ip);
    ip.baud = 0x900D; ip.tx_done = 1;
    mock_sw = mock_key = mock_ledr = mock_ledg = 0;
    memset(mock_seg, 0, sizeof mock_seg); mock_out[0] = 0; jtag_in[0] = 0; jtag_pos = 0; mock_jtag_full = 0; mock_pins_broken = 0;
    mock_after_gpio = 0; mock_pin_stuck0 = 0; mock_t = 0; mock_frame_t = 224; mock_tx_t = 0; mock_cpu_t = 0; st_n = st_i = 0;
    mock_count_reset();
}

/* Bộ đệm 1 byte: đang có byte chưa đọc thì khung mới bị bỏ và bật overrun (spec, H-17). */
void mock_pc_send(uint8_t b, int parity_err, int frame_err)
{
    if (ip.rx_done) { ip.overrun = 1; ip.overrun_count++; return; }
    ip.rxdata = b; ip.rx_done = 1; ip.parity_err = parity_err; ip.frame_err = frame_err;
}

/* Firmware đọc hết thì dồn bộ đệm về đầu, để nhận lệnh mãi (trước đây đầy sau 256 ký tự tổng). */
void mock_jtag_feed(const char *s)
{
    if (!jtag_in[jtag_pos]) { jtag_in[0] = 0; jtag_pos = 0; }
    strncat(jtag_in, s, sizeof jtag_in - strlen(jtag_in) - 1);
}
int mock_jtag_idle(void) { return !jtag_in[jtag_pos]; }

void mock_stream(const uint8_t *buf, int n, uint32_t char_t)
{
    st_buf = buf; st_n = n; st_i = 0; st_t0 = mock_t; st_char = char_t;
}

/* Thời gian trôi: byte đến hạn thì vào IP (có thể đè byte chưa đọc), TX hết thời gian thì xong. */
void mock_advance(uint32_t dt)
{
    mock_t += dt;
    while (st_i < st_n && mock_t >= st_t0 + (uint64_t)(st_i + 1) * st_char) { mock_pc_send(st_buf[st_i], 0, 0); st_i++; }
    if (mock_tx_t && !ip.tx_done && !ip.tx_hold && mock_t >= tx_end) ip.tx_done = 1;
    if (mock_advance_hook) mock_advance_hook();      /* board_sim: đường RS-232 chạy theo cùng đồng hồ */
}

void mock_tick(void)
{
    mock_advance(10000);
    if (ip.tx_auto && !ip.tx_hold && !ip.tx_done) ip.tx_done = 1;
}

static uint32_t stat_value(void)
{
    return (uint32_t)(ip.tx_done | ip.rx_done << 1 | ip.parity_err << 2 | ip.rx_busy << 3 |
                      ((ip.cfg >> 5) & 1) << 4 | ((ip.cfg >> 6) & 1) << 5 | ip.frame_err << 6 | ip.overrun << 7);
}

/* Trả 1 nếu IP chấp nhận lệnh ghi, 0 nếu từ chối (pslverr). Lỗi theo spec: E1..E5. */
static int ip_write_reg(int idx, uint32_t d)
{
    int busy = !ip.tx_done || ip.rx_busy;
    switch (idx) {
    case 0: if (!ip.tx_done) return 0; ip.txdata = d & 0xFF; return 1;                       /* E3 */
    case 2: if (busy) return 0; ip.cfg = d & 0x7F; return 1;                                   /* E4 */
    case 3: if (!(d & 1)) return 1; if (!ip.tx_done) return 0;                                 /* E3 */
            ip.tx_done = 0; tx_end = mock_t + mock_tx_t;
            if (ip.nsent < (int)sizeof ip.sent) ip.sent[ip.nsent++] = (uint8_t)ip.txdata;
            return 1;
    case 5: if (busy || (d & 0xFFF) == 0) return 0; ip.baud = d & 0xFFFF; return 1;           /* E4, E5 */
    case 6: ip.ier = d & 7; return 1;
    default: return 0;                                                                         /* E1, E2 */
    }
}

static uint32_t ip_read_reg(int idx, int *ok)
{
    uint32_t v = 0; *ok = 1;
    switch (idx) {
    case 0: v = ip.txdata; break;
    case 1: v = ip.rxdata; ip.rx_done = ip.parity_err = ip.frame_err = ip.overrun = 0; break; /* REQ-RX-08 */
    case 2: v = ip.cfg; break;
    case 3: v = 0; break;
    case 4: v = stat_value(); break;
    case 5: v = ip.baud; break;
    case 6: v = ip.ier; break;
    default: *ok = 0;
    }
    return v;
}

void hal_spi_xfer7(const uint8_t tx[7], uint8_t rx[7])
{
    int write = tx[0] >> 7, idx = tx[0] & 0xF, ok = 1;
    uint32_t d = (uint32_t)tx[2] << 24 | (uint32_t)tx[3] << 16 | (uint32_t)tx[4] << 8 | tx[5];
    memcpy(mock_last_mosi, tx, 7);
    memset(rx, 0, 7);
    if ((tx[0] >> 4) & 7) { rx[6] = 0x02; }                          /* cmd_err, không có APB */
    else if (write) { ok = ip_write_reg(idx, d); }
    else { uint32_t v = ip_read_reg(idx, &ok); rx[2] = v >> 24; rx[3] = v >> 16; rx[4] = v >> 8; rx[5] = (uint8_t)v; }
    if (!ok) { rx[6] |= 0x01; ip.pslverr_count++; }
    memcpy(mock_last_miso, rx, 7);
    if (write) mock_nwr[idx]++; else mock_nrd[idx]++;
    if (mock_nlog < (int)sizeof mock_log) mock_log[mock_nlog++] = (uint8_t)(write << 4 | idx);
    mock_advance(mock_frame_t);              /* thao tác lấy mẫu ở đầu khung, rồi khung chiếm thời gian */
}

/* app_step gọi hal_ms đúng 1 lần ở đầu vòng (sau hal_cycles): tính thời gian CPU giả ở đây để tmax đo được nó.
 * shortcut: CPU tính gộp 1 lần/vòng, không theo từng lệnh; đủ để giả lập Nios chậm. */
uint32_t hal_ms(void) { if (mock_cpu_t) mock_advance(mock_cpu_t); return (uint32_t)(mock_t / 10000); }
/* Mock: 1 "chu kỳ" = 0,1 µs. */
uint32_t hal_cycles(void) { return (uint32_t)mock_t; }
uint32_t hal_cycles_to_us(uint32_t c) { return c / 10; }
uint32_t hal_gpio_in(void)
{
    if (mock_pins_broken) return 0;
    int err = ip.parity_err | ip.frame_err | ip.overrun;
    int irq = ((ip.ier & 1) && ip.tx_done) || ((ip.ier & 2) && ip.rx_done) || ((ip.ier & 4) && err);
    uint32_t v = ((ip.tx_done ? PIN_TX_DONE : 0) | (ip.rx_done ? PIN_RX_DONE : 0) |
                  (ip.parity_err ? PIN_PARITY_ERR : 0) | (irq ? PIN_IRQ : 0)) & ~mock_pin_stuck0;
    if (mock_after_gpio) mock_after_gpio();       /* test: sự kiện xảy ra ngay sau khi firmware đọc dây */
    return v;
}
uint32_t hal_sw(void) { return mock_sw; }
uint32_t hal_key(void) { return mock_key; }
void hal_ledr(uint32_t v) { mock_ledr = v; }
void hal_ledg(uint32_t v) { mock_ledg = v; }
void hal_hex(const uint8_t seg[8]) { memcpy(mock_seg, seg, 8); }
int hal_jtag_getc(void) { return jtag_in[jtag_pos] ? (unsigned char)jtag_in[jtag_pos++] : -1; }
int hal_jtag_try_putc(char c)
{
    size_t n = strlen(mock_out);
    if (mock_jtag_full || n + 1 >= sizeof mock_out) return 0;
    mock_out[n] = c; mock_out[n + 1] = 0; return 1;
}

/* Mã 7 đoạn chuẩn (a = bit0 ... g = bit6), viết độc lập với display.c để test không chép code. */
uint8_t mock_seg_char(char c)
{
    switch (c) {
    case '0': return 0x3F; case '1': return 0x06; case '2': return 0x5B; case '3': return 0x4F;
    case '4': return 0x66; case '5': return 0x6D; case '6': return 0x7D; case '7': return 0x07;
    case '8': return 0x7F; case '9': return 0x6F; case 'A': return 0x77; case 'b': return 0x7C;
    case 'C': return 0x39; case 'd': return 0x5E; case 'E': return 0x79; case 'F': return 0x71;
    case 'n': return 0x54; case 'o': return 0x5C; case 'H': return 0x76; default: return 0x00;
    }
}
