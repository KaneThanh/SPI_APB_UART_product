/* Test chạy trên PC cho link.c và sched.c. Số liệu lấy từ kế hoạch (mục 2.3, task S3), không từ code.
 * Chạy trong thư mục Core:
 *   gcc -Wall -I Inc test/test_host.c Src/link.c Src/sched.c -o t && ./t */
#include <stdio.h>
#include <string.h>
#include "link.h"
#include "sched.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

/* ---------- link ---------- */
typedef struct { uint8_t type, seq, len; uint8_t pl[8]; uint8_t wire[16]; uint8_t n; } sample_t;

/* 5 bản tin mẫu ở mục 2.3 */
static const sample_t samples[] = {
    {0x01, 0, 0, {0}, {0xA5,0x01,0x00,0x00,0xAC,0xFB}, 6},
    {0x02, 1, 1, {0x03}, {0xA5,0x02,0x01,0x01,0x03,0xCA,0x5D}, 7},
    {0x03, 2, 7, {0x85,0,0,0,0xD0,0x06,0}, {0xA5,0x03,0x02,0x07,0x85,0,0,0,0xD0,0x06,0,0xE5,0x4C}, 13},
    {0x03, 2, 7, {0x04,0,0,0,0,0,0}, {0xA5,0x03,0x02,0x07,0x04,0,0,0,0,0,0,0x4F,0x90}, 13},
    {0x04, 3, 2, {0x48,0x69}, {0xA5,0x04,0x03,0x02,0x48,0x69,0x5C,0x14}, 8},
};
#define NSAMPLES (int)(sizeof samples / sizeof samples[0])

/* Nạp n byte, đếm số bản tin nhận được, ghi bản tin cuối vào last. */
static int feed_all(link_rx_t *rx, const uint8_t *p, int n, link_msg_t *last)
{
    int got = 0;
    link_msg_t m;
    for (int i = 0; i < n; i++)
        if (link_feed(rx, p[i], &m)) { got++; if (last) *last = m; }
    return got;
}

static void test_link(void)
{
    CHECK(crc16((const uint8_t *)"123456789", 9) == 0x29B1);

    for (int i = 0; i < NSAMPLES; i++) {
        uint8_t out[LINK_MAX_LEN + LINK_OVERHEAD];
        uint32_t n = link_encode(out, samples[i].type, samples[i].seq, samples[i].pl, samples[i].len);
        CHECK(n == samples[i].n && memcmp(out, samples[i].wire, n) == 0);

        link_rx_t rx = {0};
        link_msg_t m;
        CHECK(feed_all(&rx, samples[i].wire, samples[i].n, &m) == 1);
        CHECK(m.type == samples[i].type && m.seq == samples[i].seq && m.len == samples[i].len
              && memcmp(m.pl, samples[i].pl, m.len) == 0);
    }

    /* Bản tin hỏng CRC đứng trước ba bản tin đúng: cả ba vẫn được nhận. */
    {
        uint8_t s[64]; int n = 0;
        memcpy(s + n, samples[4].wire, 8); s[n + 6] ^= 0xFF; n += 8;   /* CRC sai */
        for (int i = 1; i <= 3; i++) { memcpy(s + n, samples[i].wire, samples[i].n); n += samples[i].n; }
        link_rx_t rx = {0};
        link_msg_t m;
        CHECK(feed_all(&rx, s, n, &m) == 3);
        CHECK(m.type == 0x03 && m.pl[0] == 0x04);
    }

    /* LEN = 201 bị bỏ, bản tin đúng theo sau vẫn nhận. */
    {
        uint8_t s[32] = {0xA5, 0x04, 0x00, 201};
        int n = 4;
        memcpy(s + n, samples[0].wire, 6); n += 6;
        link_rx_t rx = {0};
        link_msg_t m;
        CHECK(feed_all(&rx, s, n, &m) == 1);
        CHECK(m.type == 0x01);
    }

    /* Rác (có cả A5) trước bản tin đúng. */
    {
        uint8_t s[32] = {0x00, 0xA5, 0x13, 0xA5};
        int n = 4;
        memcpy(s + n, samples[1].wire, 7); n += 7;
        link_rx_t rx = {0};
        CHECK(feed_all(&rx, s, n, NULL) == 1);
    }
}

/* ---------- sched (bảng task S3) ---------- */
static sched_in_t base(void)
{
    sched_in_t s;
    memset(&s, 0, sizeof s);
    s.auto_rx = true; s.tx_done = true; s.err_irq = true;
    return s;
}

static void test_sched(void)
{
    sched_in_t s;
    s = base();                                                      CHECK(sched_next(&s) == OP_NONE);
    s = base(); s.rx_done = 1;                                       CHECK(sched_next(&s) == OP_RX_DATA);
    s = base(); s.rx_done = 1; s.irq = 1;                            CHECK(sched_next(&s) == OP_RX_STAT);
    s = base(); s.rx_done = 1; s.irq = 1; s.stat_read = 1;           CHECK(sched_next(&s) == OP_RX_DATA);
    s = base(); s.rx_done = 1; s.irq = 1; s.err_irq = 0;             CHECK(sched_next(&s) == OP_RX_DATA);
    s = base(); s.rx_done = 1; s.tx_half = 1; s.txq = 5;             CHECK(sched_next(&s) == OP_RX_DATA);
    s = base(); s.rx_done = 1; s.tx_half = 1; s.pc_rts = 1; s.last_rx = 1;
                                                                     CHECK(sched_next(&s) == OP_TX_START);
    s = base(); s.rx_done = 1; s.pc_rts = 1; s.last_rx = 1;          CHECK(sched_next(&s) == OP_RX_DATA);
    s = base(); s.rx_done = 1; s.pc_rts = 1; s.last_rx = 1; s.txq = 5; s.tx_done = 0;
                                                                     CHECK(sched_next(&s) == OP_RX_DATA);
    s = base(); s.rx_done = 1; s.auto_rx = 0; s.txq = 5;             CHECK(sched_next(&s) == OP_TX_DATA);
    s = base(); s.tx_half = 1; s.xfer = 1;                           CHECK(sched_next(&s) == OP_TX_START);
    s = base(); s.xfer = 1; s.txq = 5;                               CHECK(sched_next(&s) == OP_XFER);
    s = base(); s.txq = 5; s.tx_done = 0;                            CHECK(sched_next(&s) == OP_NONE);
    s = base(); s.txq = 5; s.tx_dis = 1;                             CHECK(sched_next(&s) == OP_NONE);

    /* Khung RX vừa lỗi (vd MISO hở, đọc toàn 1): nhường một lượt cho việc khác, không đọc lại mãi
     * làm treo lệnh của PC. Không có việc khác thì vẫn thử lại RX. */
    s = base(); s.rx_done = 1; s.irq = 1; s.rx_backoff = 1; s.xfer = 1;   CHECK(sched_next(&s) == OP_XFER);
    s = base(); s.rx_done = 1; s.rx_backoff = 1; s.txq = 5;             CHECK(sched_next(&s) == OP_TX_DATA);
    s = base(); s.rx_done = 1; s.irq = 1; s.rx_backoff = 1;              CHECK(sched_next(&s) == OP_RX_STAT);
}

int main(void)
{
    test_link();
    test_sched();
    printf(fails ? "%d FAIL\n" : "ALL PASS\n", fails);
    return fails != 0;
}
