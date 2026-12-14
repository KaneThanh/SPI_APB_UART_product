/* Test firmware trên PC theo TESTPLAN.md. In PASS/FAIL từng ca, mã thoát 1 nếu có ca sai. */
#include "mock_hw.h"
#include "../app.h"
#include "../uart_ip.h"
#include "../hal.h"
#include <stdio.h>
#include <string.h>

static int failed;
static void check(const char *id, int ok, const char *what)
{
    printf("%s %-3s %s\n", ok ? "PASS" : "FAIL", id, what);
    if (!ok) failed++;
}

/* Chạy firmware n ms (mỗi ms một app_step). */
static void run(int ms) { for (int i = 0; i < ms; i++) { app_step(); mock_tick(); } }
static void boot(void) { mock_reset(); ip.tx_auto = 1; app_init(); run(5); }
static int has(const char *s) { return strstr(mock_out, s) != NULL; }
static int seg_is(int hex, char c) { return mock_seg[hex] == mock_seg_char(c); }

static void frame_cases(void)
{
    uint8_t tx[7], rx[7] = {0, 0, 0, 0, 0, 0x01, 0};
    const uint8_t f1[7] = {0x85, 0, 0, 0, 0x90, 0x0D, 0};
    const uint8_t f2[7] = {0x04, 0, 0, 0, 0, 0, 0};
    ip_frame(tx, 1, REG_BAUD, 0x900D);
    check("F1", memcmp(tx, f1, 7) == 0, "khung ghi BAUD = 85 00 00 00 90 0D 00 (H-10)");
    ip_frame(tx, 0, REG_STAT, 0);
    check("F2", memcmp(tx, f2, 7) == 0 && ip_frame_data(rx) == 1, "khung đọc STAT, MISO -> 0x00000001 (H-11)");

    mock_reset();
    uint8_t b6a = ip_write(REG_RXDATA, 0);                 /* E2 -> pslverr */
    uint8_t txc[7] = {0x90, 0, 0, 0, 0, 0, 0}, rxc[7];
    hal_spi_xfer7(txc, rxc);                               /* cmd[6:4] != 0 -> cmd_err */
    check("F3", b6a == B6_PSLVERR && rxc[6] == B6_CMD_ERR, "B6: pslverr = bit0, cmd_err = bit1");
}

static void init_echo_cases(void)
{
    boot();
    check("I1", ip.baud == 0x900D && ip.cfg == 0x03 && ip.ier == 0x04 && !(mock_ledr & (1u << 8)) && has("ST "),
          "init: BAUD 900D, CFG 03, IER 4, không fault, có dòng ST");

    mock_pc_send('A', 0, 0); run(10);
    check("E1", ip.nsent == 1 && ip.sent[0] == 'A' && !ip.rx_done && (mock_ledg & 0xFF) == 0x41 && has("n=1/1/0/0/0/0"),
          "echo 'A', đếm nhận 1 echo 1, LEDG = 0x41, rx_done đã xoá");

    boot(); ip.tx_auto = 0;                                 /* TX xong thủ công từng byte */
    for (const char *p = "XYZ"; *p; p++) {
        mock_pc_send((uint8_t)*p, 0, 0); run(3); ip.tx_done = 1; run(3);
    }
    check("E2", ip.nsent == 3 && memcmp(ip.sent, "XYZ", 3) == 0, "echo 3 byte đúng thứ tự");

    boot(); mock_jtag_feed("ECHO 0\n"); run(5);
    mock_pc_send('B', 0, 0); run(10);
    check("E3", ip.nsent == 0 && has("n=1/0/0/0/0/0") && !(mock_ledg & 0x100), "echo tắt: không phát, LEDG8 = 0");
    mock_jtag_feed("ECHO 1\n"); run(5);
    check("L3", (mock_ledg & 0x100) != 0, "echo bật: LEDG8 = 1");
}

static void error_cases(void)
{
    boot(); mock_jtag_feed("ECHO 0\n"); run(5);
    mock_pc_send('C', 1, 0); run(100);
    check("P1", has("n=1/0/1/0/0/0"), "parity_err được đếm");

    boot(); mock_jtag_feed("ECHO 0\n"); run(5);
    mock_pc_send('D', 0, 1); mock_pc_send('E', 0, 0);       /* frame_err + byte thứ hai làm overrun */
    run(10);
    check("P2", has("n=1/0/0/1/1/0"), "frame_err và overrun được đếm");
}

static void config_cases(void)
{
    boot(); mock_out[0] = 0; mock_jtag_feed("CFG 1B\n"); run(20);
    check("C1", ip.cfg == 0x1B && has("cfg=1B"), "CFG 1B khi rảnh -> IP có 0x1B, ST báo cfg=1B");

    boot(); ip.tx_done = 0; ip.tx_auto = 0;                 /* IP đang phát */
    mock_jtag_feed("BAUD C0A2\n"); run(500);
    int waited = ip.baud == 0x900D;
    ip.tx_done = 1; run(20);
    check("C2", waited && ip.baud == 0xC0A2 && !(mock_ledr & (1u << 8)), "BAUD chờ IP rảnh rồi mới ghi, không fault");

    boot(); ip.rx_busy = 1; mock_jtag_feed("CFG 1B\n"); run(2100);
    check("C3", ip.cfg == 0x03 && (mock_ledr & (1u << 8)), "IP bận quá 2 s -> fault (LEDR8)");

    boot(); mock_jtag_feed("BAUD 9000\n"); run(20);
    check("C4", ip.baud == 0x900D && (mock_ledr & (1u << 8)) && (mock_ledr & (1u << 17)) && ip.pslverr_count >= 1,
          "BAUD div_int = 0 bị từ chối -> fault, LEDR17");

    boot(); mock_out[0] = 0; mock_jtag_feed("CFG ZZ\nABC\n"); run(10);
    check("C5", ip.cfg == 0x03 && has("EV "), "lệnh sai -> dòng EV, không ghi IP");
}

static void misc_cases(void)
{
    boot(); ip.tx_auto = 0; mock_pc_send('F', 0, 0); run(5);  /* echo đang chờ, TX không xong */
    ip.tx_hold = 1; mock_out[0] = 0; run(4500);
    const char *e1 = strstr(mock_out, "EV TX"), *e2 = e1 ? strstr(e1 + 1, "EV TX") : NULL;
    check("T1", e1 && !e2 && !(mock_ledr & (1u << 8)), "TX chờ > 2 s -> đúng 1 dòng EV, không fault");

    boot(); mock_out[0] = 0; mock_jtag_feed("DUMP\n"); run(5);
    unsigned st, rx, cfg, baud, ier, b6, n[6]; char pin[5];
    const char *line = strstr(mock_out, "ST ");
    int got = line ? sscanf(line, "ST stat=%2x rx=%2x cfg=%2x baud=%4x ier=%1x pin=%4[01] b6=%2x n=%x/%x/%x/%x/%x/%x",
                            &st, &rx, &cfg, &baud, &ier, pin, &b6, &n[0], &n[1], &n[2], &n[3], &n[4], &n[5]) : 0;
    check("S1", got == 13 && cfg == 0x03 && baud == 0x900D && ier == 4, "DUMP -> đúng định dạng dòng ST");

    boot(); mock_jtag_feed("BAUD 9000\n"); run(20);
    int on = (mock_ledr >> 17) & 1;
    run(600);
    check("L1", on && !((mock_ledr >> 17) & 1), "LEDR17 sáng khi lỗi SPI, tắt sau ~500 ms");

    boot(); ip.tx_done = 1; ip.rx_done = 0; ip.ier = 1; run(110);   /* irq = tx_done & tx_done_ie */
    check("L2", ((mock_ledr >> 16) & 1) && !((mock_ledr >> 15) & 1) && !((mock_ledr >> 14) & 1) && ((mock_ledr >> 13) & 1),
          "LEDR16 tx_done, 15 rx_done, 14 parity_err, 13 irq");

    boot(); run(110);
    check("H1", seg_is(7, '1') && seg_is(6, '1') && seg_is(5, '5') && seg_is(4, '2') && mock_seg[3] == 0 &&
                seg_is(2, '8') && seg_is(1, 'n') && seg_is(0, '1'), "SW1 = 0: 1152 _ 8n1");

    boot(); mock_pc_send('a', 0, 0); run(10); mock_pc_send('o', 0, 0); run(10);
    mock_sw = 2; run(110);
    check("H2", seg_is(7, '0') && seg_is(6, '2') && seg_is(1, '6') && seg_is(0, 'F'), "SW1 = 1: 02 ... 6F");

    mock_key = 1; run(10); mock_key = 0; run(30);
    check("K2", seg_is(7, '0') && seg_is(6, '2'), "KEY0 dội < 20 ms không xoá");
    mock_key = 1; run(30); mock_key = 0; run(110);
    check("K1", seg_is(7, '0') && seg_is(6, '0'), "KEY0 giữ > 20 ms -> số byte nhận = 00");
}

/* Lỗi thấy trên board: in JTAG đứng chờ làm mất byte UART. Ở đây PC "không rút" JTAG (FIFO đầy). */
static void jtag_cases(void)
{
    boot(); mock_jtag_full = 1;
    for (const char *p = "hello"; *p; p++) { mock_pc_send((uint8_t)*p, 0, 0); run(1); }
    run(20);
    check("J1", ip.nsent == 5 && memcmp(ip.sent, "hello", 5) == 0 && !ip.overrun,
          "FIFO JTAG đầy: vẫn echo đủ 5 byte, không overrun");
    mock_out[0] = 0; mock_jtag_full = 0; run(50);
    check("J2", has("n=5/5/"), "PC rút JTAG lại: nhận dòng ST mới nhất n=5/5");
}

static void hold_cases(void)
{
    boot(); ip.tx_auto = 1; mock_jtag_feed("HOLD 1\n"); run(5);
    mock_pc_send('A', 0, 0); run(10);
    check("HD1", ip.rx_done == 1 && !has("n=1/"), "HOLD 1: không đọc RXDATA, IP giữ byte");
    mock_pc_send('B', 0, 0); run(10);
    check("HD2", ip.overrun == 1 && ip.rxdata == 'A', "đang HOLD, byte thứ 2 -> overrun, IP giữ 'A'");
    mock_out[0] = 0; mock_jtag_feed("HOLD 0\n"); run(20);
    check("HD3", has("rx=41") && has("n=1/") && has("/1/0 hold=0"), "HOLD 0: đọc ra 'A', đếm nhận 1, overrun 1");

    boot(); mock_out[0] = 0; mock_sw = 4; run(110);
    mock_pc_send('C', 0, 0); run(10);
    check("HD4", ip.rx_done == 1 && seg_is(3, 'H') && has("hold=1"), "SW2 = 1: như HOLD, HEX3 = H, ST có hold=1");
}

/* Dây trạng thái hở trên breadboard. Thiết kế mới tin dây (đường nhanh), nên W1 cũ (dây hở + byte dày,
 * không overrun) bị thay bằng N4; còn lại W2: đèn phải theo dây thật. */
static void wire_cases(void)
{
    boot(); mock_pins_broken = 1; run(110);
    check("W2", !((mock_ledr >> 16) & 1), "dây hở: LEDR16 tắt (đèn theo dây thật)");
}

/* ---------- Bổ sung 3: thời gian thật (đơn vị 0,1 µs), dây là đường nhanh, lưới STAT ---------- */
#define T_115200 868u               /* 1 ký tự 8N1 = 10 bit */
#define CPU_STEP 10u                /* mỗi app_step tốn tối thiểu 1 µs (CPU), ngoài thời gian khung SPI */

/* Chạy firmware trong `us` µs theo thời gian thật: mỗi vòng tốn thời gian các khung SPI nó gửi + CPU_STEP. */
static void run_us(uint32_t us)
{
    uint64_t end = mock_t + us * 10;
    while (mock_t < end) { app_step(); mock_advance(CPU_STEP); }
}

static int count_st(void) { int k = 0; for (const char *p = mock_out; (p = strstr(p, "ST ")); p++) k++; return k; }

static uint8_t pattern[4096];
static void make_pattern(int n) { for (int i = 0; i < n; i++) pattern[i] = (uint8_t)('0' + i % 75); }

/* Bật chế độ thời gian: TX phát 1 byte mất đúng 1 ký tự, giống phía nhận. */
static void boot_timed(uint32_t char_t)
{
    boot(); ip.tx_auto = 0; mock_tx_t = char_t; mock_count_reset(); mock_out[0] = 0;
}

/* Gửi n byte liên tục ở tốc độ char_t; trả 1 nếu echo đủ, đúng thứ tự và IP không overrun lần nào. */
static int stream_ok(int n, uint32_t char_t)
{
    make_pattern(n);
    mock_stream(pattern, n, char_t);
    /* Echo chậm hơn nhận: giữa 2 byte phát luôn có >= 2 khung (TXDATA, CTRL) vì IP không có FIFO phát.
     * Chờ thêm 60 µs mỗi byte + 2 ms để hàng đợi echo xả hết. */
    run_us((uint32_t)n * (char_t + 600) / 10 + 2000);
    return ip.nsent == n && memcmp(ip.sent, pattern, n) == 0 && ip.overrun_count == 0;
}

static void speed_cases(void)
{
    boot_timed(T_115200);
    int ok = stream_ok(200, T_115200);
    int sts = count_st(), dur_ms = 200 * (T_115200 + 600) / 10000 + 2;
    check("R1", ok, "115200: 200 byte liên tục, echo đủ, không overrun");
    check("R2", mock_nrd[REG_RXDATA] == 200 && mock_nwr[REG_TXDATA] == 200 && mock_nwr[REG_CTRL] == 200 &&
                mock_nrd[REG_STAT] <= dur_ms / 50 + 2, "mỗi byte đúng 3 khung, STAT chỉ do lưới 50 ms");
    check("D1", sts <= dur_ms / 20 + 2, "dòng ST tối đa mỗi 20 ms, không theo từng byte");
    run(50);
    check("R1b", has("n=C8/C8/0/0/0/0"), "dòng ST báo n=C8/C8/0/0/0/0 (200, hex)");

    static const uint32_t tch[] = {10417, 5208, 2604, 1736};   /* 9600, 19200, 38400, 57600 */
    static const char *name[] = {"9600", "19200", "38400", "57600"};
    for (int i = 0; i < 4; i++) {
        char what[64];
        boot_timed(tch[i]);
        snprintf(what, sizeof what, "%s: 100 byte liên tục, echo đủ, không overrun", name[i]);
        check("R3", stream_ok(100, tch[i]), what);
    }

    /* Đối chứng: vòng lặp đọc STAT mỗi lần (4 khung/byte) phải overrun ở 115200 -> mô hình thời gian bắt được lỗi. */
    boot_timed(T_115200); make_pattern(200); mock_stream(pattern, 200, T_115200);
    uint8_t q[512]; int qh = 0, qn = 0; uint64_t end = mock_t + 200 * T_115200 + 20000; uint32_t v;
    while (mock_t < end) {
        ip_read(REG_STAT, &v);
        if (v & STAT_RX_DONE) { ip_read(REG_RXDATA, &v); q[(qh + qn++) % 512] = (uint8_t)v; }
        if ((v = 0, ip_read(REG_STAT, &v), v & STAT_TX_DONE) && qn) { ip_write(REG_TXDATA, q[qh]); ip_write(REG_CTRL, 1); qh = (qh + 1) % 512; qn--; }
        mock_advance(CPU_STEP);
    }
    check("R4", ip.overrun_count > 0, "đối chứng: đọc STAT mỗi byte ở 115200 -> có overrun");

    boot(); mock_count_reset(); run_us(1000000);
    int frames = 0; for (int i = 0; i < 16; i++) frames += mock_nrd[i] + mock_nwr[i];
    check("R5", frames <= 25, "IP rảnh 1 s: chỉ ~20 khung (lưới STAT 50 ms), không polling SPI");

    /* Chuỗi dài hơn sức chứa hàng đợi echo: nhận vẫn đủ, echo bỏ bớt và đếm được, firmware không treo. */
    boot_timed(T_115200); make_pattern(4000); mock_stream(pattern, 4000, T_115200);
    run_us(4000u * (T_115200 + 600) / 10 + 2000); run(50);
    unsigned drop = 0; const char *d = strstr(mock_out, "drop="), *dn;
    while (d && (dn = strstr(d + 1, "drop="))) d = dn;                 /* giá trị mới nhất */
    if (d) sscanf(d, "drop=%x", &drop);
    check("R6", ip.overrun_count == 0 && has("n=FA0/") && drop > 0, "4000 byte ở 115200: nhận đủ, echo bỏ bớt và đếm drop>0");
}

/* Lỗi đi qua dây irq (IER = 4): byte lỗi -> đọc STAT ngay trước RXDATA để đếm đúng loại lỗi. */
static int stat_before_rxdata(void)
{
    for (int i = 1; i < mock_nlog; i++) if (mock_log[i] == REG_RXDATA) return mock_log[i - 1] == REG_STAT;
    return 0;
}

static void irq_err_cases(void)
{
    boot();
    check("Q3", ip.ier == 4, "init: IER = 4 (chỉ err_ie)");

    boot(); mock_count_reset(); mock_pc_send('C', 1, 0); run(30);
    check("Q1", stat_before_rxdata() && has("n=1/1/1/0/0/0"), "parity_err: đọc STAT trước RXDATA, đếm parity 1");

    boot(); mock_pc_send('D', 0, 1); run(30);
    mock_pc_send('E', 0, 0); mock_pc_send('F', 0, 0); run(30);   /* 'F' đè 'E' -> overrun */
    check("Q2", has("n=2/2/0/1/1/0"), "frame_err rồi overrun: đếm frame 1, overrun 1");
}

/* Lưới STAT: dây kẹt thì vẫn không treo, và đếm mis để biết dây hỏng. */
static unsigned mis_value(void)
{
    const char *p = NULL, *q = mock_out; unsigned v = 0;
    while ((q = strstr(q, "mis="))) p = q++;           /* lấy giá trị mới nhất */
    return p && sscanf(p, "mis=%x", &v) == 1 ? v : 0;
}

static void net_cases(void)
{
    boot(); mock_pin_stuck0 = PIN_RX_DONE; mock_pc_send('A', 0, 0); run(60);
    int got = ip.nsent == 1 && ip.sent[0] == 'A';
    run(30);
    check("N1", got && mis_value() >= 1, "dây rx_done kẹt 0: trong 60 ms vẫn echo 'A', mis >= 1");

    boot(); ip.tx_auto = 1; mock_pin_stuck0 = PIN_TX_DONE;
    mock_pc_send('A', 0, 0); run(60); int a = ip.nsent == 1;
    mock_pc_send('B', 0, 0); run(60);
    check("N2", a && ip.nsent == 2 && memcmp(ip.sent, "AB", 2) == 0, "dây tx_done kẹt 0: mỗi byte echo trong 60 ms");

    boot(); run(1000);
    check("N3", has("mis=0 ") || has("mis=0\n"), "dây tốt 1 s: mis=0");

    boot(); mock_pin_stuck0 = 0xF;
    mock_pc_send('A', 0, 0); run(100); mock_pc_send('B', 0, 0); run(100);
    check("N4", ip.nsent == 2 && memcmp(ip.sent, "AB", 2) == 0 && ip.overrun_count == 0, "cả 4 dây kẹt, byte thưa: echo đủ, không treo");
}

static void display_rate_cases(void)
{
    boot(); run(100); mock_out[0] = 0;
    mock_pc_send('A', 0, 0); run(20);
    check("D2", has("n=1/1/"), "nhận 1 byte khi rảnh: dòng ST mới trong <= 20 ms");

    boot(); run(30);
    check("M1", has("mis=") && has("tmax="), "dòng ST có mis= và tmax=");
}

/* Cách (a): dòng ST ghép bằng hex (không phép chia), HEX lưu sẵn chữ số baud, chỉ tính lại khi BAUD đổi. */
static void hex_cases(void)
{
    boot();
    for (int i = 0; i < 12; i++) { mock_pc_send((uint8_t)('a' + i), 0, 0); run(2); }
    run(20);
    check("X1", has("n=C/C/0/0/0/0"), "12 byte: dòng ST báo n=C/C (hex)");

    boot(); mock_jtag_feed("BAUD C0A2\n"); run(120);
    int b96 = seg_is(5, '9') && seg_is(4, '6') && mock_seg[6] == 0 && mock_seg[7] == 0;
    mock_jtag_feed("BAUD 900D\n"); run(120);
    check("X2", b96 && seg_is(7, '1') && seg_is(6, '1') && seg_is(5, '5') && seg_is(4, '2'),
          "đổi BAUD: HEX hiện 96 rồi 1152 (chữ số lưu sẵn được tính lại)");

    boot(); mock_out[0] = 0; mock_jtag_feed("DUMP\n"); run(10);
    const char *l = strstr(mock_out, "ST ");
    unsigned mis = 9, tmax = 0, drop = 9, tslow = 0; char end = 0;
    int ok = l && sscanf(strstr(l, " mis="), " mis=%x tmax=%x drop=%x tslow=%x%c", &mis, &tmax, &drop, &tslow, &end) == 5;
    check("X3", ok && mis == 0 && drop == 0 && end == '\n', "đuôi dòng ST: mis=0 tmax=<hex> drop=0 tslow=<hex> rồi xuống dòng");

    /* tmax chỉ tính vòng nhanh; vòng có lệnh PC hoặc việc chậm vào tslow. DUMP đọc 4 thanh ghi = 89,6 µs. */
    boot(); run(20); mock_jtag_feed("DUMP\n"); run(20); mock_out[0] = 0; mock_jtag_feed("DUMP\n"); run(20);
    const char *t = strstr(mock_out, " tmax="), *ts = strstr(mock_out, " tslow=");
    unsigned tm = 999, tsl = 0;
    if (t) sscanf(t, " tmax=%x", &tm);
    if (ts) sscanf(ts, " tslow=%x", &tsl);
    check("X4", t && ts && tm < 87 && tsl >= 89, "DUMP (89,6 µs) vào tslow, tmax vòng nhanh < 87 µs");
}

/* Byte thứ 2 tới SAU lúc đọc dây đầu vòng, TRƯỚC khung RXDATA: overrun vẫn phải được đếm
 * (đọc RXDATA xoá cờ, nên phải đọc STAT trước nếu dây irq lên giữa chừng). */
static int race_sent;
static void race_hook(void) { if (!race_sent) { race_sent = 1; mock_pc_send('B', 0, 0); } }
static void race_cases(void)
{
    boot(); mock_out[0] = 0;
    mock_pc_send('A', 0, 0); race_sent = 0; mock_after_gpio = race_hook;
    run(1); mock_after_gpio = 0; run(30);
    check("Q4", has("n=1/1/0/0/1/0"), "byte 2 tới giữa vòng (sau đọc dây): overrun vẫn được đếm");
}

int main(void)
{
    frame_cases(); init_echo_cases(); error_cases(); config_cases(); misc_cases(); jtag_cases(); hold_cases(); wire_cases();
    speed_cases(); irq_err_cases(); net_cases(); display_rate_cases(); hex_cases(); race_cases();
    printf(failed ? "TONG: FAIL %d ca\n" : "TONG: PASS\n", failed);
    return failed != 0;
}
