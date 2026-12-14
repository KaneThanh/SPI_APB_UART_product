/* Test board_sim theo sim/TESTPLAN.md, chạy trong thời gian ảo (không socket, không thời gian thật). */
#include "sim_core.h"
#include "../test/mock_hw.h"
#include "../hal.h"
#include <stdio.h>
#include <string.h>

static int failed;
static void check(const char *id, int ok, const char *what)
{
    printf("%s %-3s %s\n", ok ? "PASS" : "FAIL", id, what);
    if (!ok) failed++;
}

/* Phía "app": gom chữ JTAG và byte PC nhận, nhớ CTS mới nhất. */
static char jt[65536]; static int jn;
static char pc[4096]; static int pn;
static int cts = -1;

static void pump(void)
{
    uint8_t b[512]; int n;
    while ((n = sim_take_to_app(b, sizeof b)) > 0)
        for (int i = 0; i + 1 < n; i += 2) {
            if (b[i] == 'D' && pn < (int)sizeof pc - 1) pc[pn++] = (char)b[i + 1];
            if (b[i] == 'C') cts = b[i + 1];
        }
    pc[pn] = 0;
    while ((n = sim_take_jtag(jt + jn, (int)sizeof jt - 1 - jn)) > 0) jn += n;
    jt[jn] = 0;
}
static void run_ms(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) { sim_run_until(mock_t + 10000); pump(); } }
static int has(const char *s) { return strstr(jt, s) != NULL; }
static const char *last_st(void) { const char *p = NULL, *q = jt; while ((q = strstr(q, "ST "))) p = q++; return p ? p : ""; }
static unsigned field(const char *key)   /* giá trị (hex) của key= trong dòng ST mới nhất */
{
    const char *p = strstr(last_st(), key); unsigned v = 0;
    if (p) sscanf(p + strlen(key), "%x", &v);   /* mọi số trong dòng ST là hex */
    return v;
}

/* Gói app -> sim. cfg theo định dạng thanh ghi CFG của IP. */
static void pc_frame(uint32_t baud, uint8_t cfg, int flow)
{
    uint8_t f[7] = {'F', (uint8_t)baud, (uint8_t)(baud >> 8), (uint8_t)(baud >> 16), (uint8_t)(baud >> 24), cfg, (uint8_t)flow};
    sim_from_app(f, 7);
}
static void pc_send(const char *s) { uint8_t d[2] = {'D', 0}; for (; *s; s++) { d[1] = (uint8_t)*s; sim_from_app(d, 2); } }
static void pc_rts(int on) { uint8_t r[2] = {'R', (uint8_t)on}; sim_from_app(r, 2); }

static void start(uint32_t baud, uint8_t cfg, int flow)
{
    sim_cpu_t = 50; sim_init(); jn = pn = 0; jt[0] = pc[0] = 0; cts = -1;
    pc_frame(baud, cfg, flow); pc_rts(1); run_ms(10);
}

int main(void)
{
    start(115200, 0x03, 0);
    check("G1", has("ier=4") && has("baud=900D") && has("cfg=03"), "khởi động: ST có ier=4, baud=900D, cfg=03");

    pc_send("A"); run_ms(5);
    check("G2", strcmp(pc, "A") == 0, "115200 8N1: gửi A, PC nhận A");

    start(115200, 0x03, 0); pc_send("hello"); run_ms(10);
    check("G3", strcmp(pc, "hello") == 0 && ip.overrun_count == 0, "gửi hello một lần: echo đủ, không overrun");

    start(9600, 0x03, 0); jn = 0; mock_jtag_feed("BAUD C0A2\n"); run_ms(10);   /* IP sang 9600 */
    uint64_t t0 = mock_t; pc_send("0123456789"); run_ms(30);
    check("G4", sim_rx_t_last - t0 >= 10u * 10417u - 10u && strcmp(pc, "0123456789") == 0,
          "9600: byte thứ 10 vào IP không sớm hơn 10 ký tự, echo đủ");

    start(115200, 0x1B, 0); pc_send("A"); run_ms(10);
    check("L1", strstr(last_st(), "n=1/") && strstr(last_st(), "/0/1/0/0") , "PC 8E1, IP 8N1: frame_err");

    start(115200, 0x03, 0); sim_jtag_line("CFG 1B"); run_ms(10); pc_send("A"); run_ms(10);
    check("L2", strstr(last_st(), "n=1/") && strstr(last_st(), "/1/0/0/0"), "PC 8N1, IP 8E1: parity_err");

    start(9600, 0x03, 0); pc_send("A"); run_ms(10);
    check("L3", strstr(last_st(), "/0/1/0/0") != NULL, "PC 9600, IP 115200: frame_err");

    start(115200, 0x1B, 0); pc_send("B"); run_ms(10);   /* 'B' = 0x42: parity chẵn = 0 -> IP 8N1 frame_err, vẫn echo */
    check("L4", strcmp(pc, "?") == 0, "khung lệch: PC nhận '?'");

    start(115200, 0x03, 1); sim_jtag_line("HOLD 1"); run_ms(5);
    pc_send("ABC"); run_ms(10);
    check("H1", ip.rx_done && ip.rxdata == 'A' && ip.overrun_count == 1 && cts == 0 && pn == 0,
          "bắt tay + HOLD: giữ A, B lố gây overrun, C chưa gửi, CTS = 0");
    sim_jtag_line("HOLD 0"); run_ms(10);
    check("H2", cts == 1 && strcmp(pc, "AC") == 0, "HOLD 0: đọc A, CTS = 1, C vào và echo -> PC nhận AC");

    start(115200, 0x03, 0); pc_rts(0); pc_send("A"); run_ms(5);
    int held = pn == 0 && strstr(last_st(), "n=1/") != NULL;
    pc_rts(1); run_ms(5);
    check("H3", held && strcmp(pc, "A") == 0, "PC RTS = 0: IP nhận nhưng giữ echo; RTS = 1 thì PC nhận A");

    start(115200, 0x03, 0); mock_pin_stuck0 = PIN_RX_DONE; pc_send("A"); run_ms(120);
    check("W1", strcmp(pc, "A") == 0 && field("mis=") >= 1, "dây rx_done kẹt: vẫn echo A, mis >= 1");

    char s50[51]; for (int i = 0; i < 50; i++) s50[i] = (char)('a' + i % 26); s50[50] = 0;
    start(115200, 0x03, 0); sim_cpu_t = 1000; pc_send(s50); run_ms(30);
    check("C1", ip.overrun_count > 0 && field("tmax=") > 87, "cpu 100 µs/vòng ở 115200: overrun, tmax > 87");
    start(115200, 0x03, 0); sim_cpu_t = 50; pc_send(s50); run_ms(30);
    check("C2", ip.overrun_count == 0 && strcmp(pc, s50) == 0, "cpu 5 µs/vòng: không overrun, echo đủ");

    start(115200, 0x03, 0);
    for (int i = 0; i < 60; i++) sim_jtag_line("DUMP");
    sim_jtag_line("ECHO 0"); run_ms(10); pc_send("Z"); run_ms(10);
    check("J1", pn == 0, "60 lệnh DUMP rồi ECHO 0: lệnh cuối vẫn chạy (không echo)");

    start(115200, 0x03, 0);
    uint8_t f[7] = {'F', 0x80, 0x25, 0, 0, 0x03, 0};    /* 9600 */
    sim_from_app(f, 3); sim_from_app(f + 3, 4); pc_send("A"); run_ms(10);
    check("P1", strstr(last_st(), "/0/1/0/0") != NULL, "gói F cắt đôi vẫn tách đúng (PC 9600 -> frame_err)");

    printf(failed ? "TONG: FAIL %d ca\n" : "TONG: PASS\n", failed);
    return failed != 0;
}
