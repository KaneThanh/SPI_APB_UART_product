/* Vòng lặp chính (kế hoạch Phần 2, task S2-S4): nhận lệnh USB, gửi RX_DATA, RX_ERROR, STATS.
 * Không chạm SPI: mọi khung SPI do engine chạy trong ngắt. Ở đây chỉ đọc/ghi ring buffer. */
#include <string.h>
#include "main.h"
#include "usbd_cdc_if.h"
#include "link.h"
#include "engine.h"

/* ---------- Mã bản tin (mục 2.2) ---------- */
enum {
    T_HELLO = 0x01, T_MODE = 0x02, T_XFER = 0x03, T_TX_DATA = 0x04, T_TX_FLUSH = 0x05, T_STATS_RESET = 0x06,
    T_RX_DATA = 0x90, T_RX_ERROR = 0x91, T_STATS = 0x92,
};
#define REPLY(t)      ((uint8_t)((t) | 0x80u))
#define PROTO_VER     1u
#define SCLK_KHZ      2250u
#define RX_BATCH      48u        /* gửi RX_DATA khi đủ 48 byte ... */
#define RX_WAIT_US    1000u      /* ... hoặc byte đầu đã chờ 1 ms */
#define RX_MAX_CHUNK  (LINK_MAX_LEN - 4u)   /* payload = first_index (4) + dữ liệu */
#define STATS_US      100000u
#define STATS_LEN     62u

/* ---------- Hàng đợi byte gửi lên USB ----------
 * Gom nhiều bản tin vào một lần truyền USB (tới 256 byte) thay vì một bản tin một lần: ít ngắt, nhanh hơn.
 * Chỉ vòng chính đọc/ghi nên không cần khoá. Bản tin dài bội số 64 được thư viện USB tự gửi kèm ZLP. */
#define OUTQ_SIZE 4096u
static uint8_t  outq[OUTQ_SIZE];
static uint32_t out_head, out_tail;
static uint8_t  auto_seq;                 /* SEQ riêng cho bản tin STM tự gửi */

static uint32_t out_free(void) { return OUTQ_SIZE - (out_head - out_tail); }

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }

/* Đưa một bản tin vào hàng đợi. false = chưa đủ chỗ, người gọi thử lại vòng sau.
 * PC chưa mở cổng thì bỏ bản tin (trả true) để không dồn dữ liệu cũ. */
static bool send_msg(uint8_t type, uint8_t seq, const uint8_t *pl, uint8_t len)
{
    if (!CDC_IsOpen()) return true;
    if (out_free() < LINK_OVERHEAD + len) return false;
    uint8_t tmp[LINK_MAX_LEN + LINK_OVERHEAD];
    uint32_t n = link_encode(tmp, type, seq, pl, len);
    for (uint32_t i = 0; i < n; i++) outq[(out_head + i) & (OUTQ_SIZE - 1u)] = tmp[i];
    out_head += n;
    return true;
}

/* Gửi phần liền mạch đầu hàng đợi nếu USB rảnh. */
static void usb_flush(void)
{
    if (!CDC_IsOpen()) { out_tail = out_head; return; }
    uint32_t used = out_head - out_tail;
    if (!used) return;
    uint32_t off = out_tail & (OUTQ_SIZE - 1u);
    uint32_t n = used;
    if (n > OUTQ_SIZE - off) n = OUTQ_SIZE - off;      /* không vượt cuối mảng */
    if (n > APP_TX_DATA_SIZE) n = APP_TX_DATA_SIZE;
    if (CDC_TrySend(&outq[off], (uint16_t)n)) out_tail += n;
}

/* ---------- Lệnh của PC ---------- */
static uint8_t xfer_seq;
static bool    xfer_wait;                 /* đã giao khung cho engine, chờ kết quả */

/* Từ chối SPI_XFER khi nó phá việc engine đang làm tự động (mục 2.2):
 * đọc RXDATA lúc auto_rx = 1, hoặc ghi TXDATA / start_tx lúc hàng đợi TX chưa rỗng. */
static bool xfer_rejected(const uint8_t m[7])
{
    uint8_t cmd = m[0];
    if (cmd & 0x70u) return false;                     /* cmd_err: để IP tự báo */
    uint8_t idx = cmd & 0x0Fu;
    bool wr = cmd & 0x80u;
    if (!wr && idx == 1u) return eng_mode() & MODE_AUTO_RX;
    bool tx_busy = eng_txq_used() || eng_tx_half();
    if (wr && idx == 0u) return tx_busy;
    bool start = (m[5] & 1u) && !(m[4] & 1u);         /* start_tx không kèm soft_rst */
    if (wr && idx == 3u && start) return tx_busy;
    return false;
}

/* Xử lý một lệnh. false = chưa làm được (thiếu chỗ gửi), giữ lệnh để thử lại. */
static bool handle(const link_msg_t *m)
{
    uint8_t r[16];
    if (out_free() < 32u) return false;                /* đủ chỗ cho trả lời dài nhất (21 byte) */
    switch (m->type) {
    case T_HELLO:
        r[0] = PROTO_VER; put16(r + 1, SCLK_KHZ); put16(r + 3, TXQ_SIZE);
        return send_msg(REPLY(T_HELLO), m->seq, r, 5);
    case T_MODE:
        if (m->len >= 1) eng_set_mode(m->pl[0]);
        r[0] = eng_mode();
        return send_msg(REPLY(T_MODE), m->seq, r, 1);
    case T_XFER:
        if (m->len != 7) return true;                  /* sai độ dài: bỏ */
        if (xfer_rejected(m->pl)) {
            r[0] = 1; memcpy(r + 1, m->pl, 7); memset(r + 8, 0, 7);
            return send_msg(REPLY(T_XFER), m->seq, r, 15);
        }
        if (!eng_xfer_post(m->pl)) return false;
        xfer_seq = m->seq;
        xfer_wait = true;
        return true;
    case T_TX_DATA: {
        bool ok = m->len && eng_txq_push(m->pl, m->len);   /* cả gói hoặc không gì */
        r[0] = ok ? m->len : 0; put16(r + 1, eng_txq_free());
        return send_msg(REPLY(T_TX_DATA), m->seq, r, 3);
    }
    case T_TX_FLUSH:
        eng_txq_flush();
        return send_msg(REPLY(T_TX_FLUSH), m->seq, NULL, 0);
    case T_STATS_RESET:
        eng_stats_reset();
        return send_msg(REPLY(T_STATS_RESET), m->seq, NULL, 0);
    default:
        return true;                                   /* lệnh lạ: bỏ */
    }
}

/* Lấy và xử lý lệnh. Lệnh sau SPI_XFER phải chờ trả lời của nó để giữ đúng thứ tự. */
static void service_commands(void)
{
    static link_rx_t  rx;
    static link_msg_t cmd;
    static bool       have_cmd;
    uint8_t miso[7];

    if (xfer_wait) {
        uint8_t r[15];
        /* Kiểm chỗ trước khi lấy kết quả: eng_xfer_done chỉ trả kết quả một lần. */
        if (out_free() < LINK_OVERHEAD + sizeof r || !eng_xfer_done(miso)) return;
        r[0] = 0; memcpy(r + 1, cmd.pl, 7); memcpy(r + 8, miso, 7);
        send_msg(REPLY(T_XFER), xfer_seq, r, sizeof r);
        xfer_wait = false;
        have_cmd = false;
    }
    for (int budget = 256; budget > 0 && !xfer_wait; budget--) {
        if (!have_cmd) {
            int c = CDC_GetChar();
            if (c < 0) break;
            have_cmd = link_feed(&rx, (uint8_t)c, &cmd);
            if (!have_cmd) continue;
        }
        if (!handle(&cmd)) break;                      /* thử lại vòng sau */
        if (!xfer_wait) have_cmd = false;              /* XFER giữ cmd để trả lại MOSI */
    }
    CDC_RxResume();
}

/* ---------- Bản tin STM tự gửi ---------- */
static void service_rx(void)
{
    static uint32_t wait_since;
    static bool     waiting;
    eng_err_t e;
    uint8_t pl[LINK_MAX_LEN];

    /* RX_ERROR trước RX_DATA: app biết byte có lỗi trước khi nhận byte đó. */
    while (out_free() >= LINK_OVERHEAD + 5u && eng_err_pop(&e)) {
        put32(pl, e.index); pl[4] = e.stat;
        send_msg(T_RX_ERROR, auto_seq++, pl, 5);
    }

    uint16_t avail = eng_rx_avail();
    if (!avail) { waiting = false; return; }
    uint32_t now = eng_now_us();
    if (!waiting) { waiting = true; wait_since = now; }
    if (avail < RX_BATCH && now - wait_since < RX_WAIT_US) return;
    if (out_free() < LINK_OVERHEAD + LINK_MAX_LEN) return;   /* USB chậm: để byte trong ring */
    uint32_t first;
    uint16_t n = eng_rx_read(pl + 4, RX_MAX_CHUNK, &first);
    put32(pl, first);
    send_msg(T_RX_DATA, auto_seq++, pl, (uint8_t)(4u + n));
    wait_since = now;
}

static void service_stats(void)
{
    static uint32_t last;
    uint32_t now = eng_now_us();
    if (now - last < STATS_US || out_free() < LINK_OVERHEAD + STATS_LEN) return;
    last = now;
    eng_stats_t s;
    eng_stats(&s);
    uint8_t pl[STATS_LEN];
    const uint32_t f[14] = { s.now_us, s.rx_bytes, s.tx_bytes, s.parity_cnt, s.frame_cnt, s.overrun_cnt,
                             s.spi_frames, s.spi_err, s.rx_drop, s.irq_edges,
                             s.rx_first_us, s.rx_last_us, s.tx_first_us, s.tx_last_us };
    for (int i = 0; i < 14; i++) put32(pl + 4 * i, f[i]);
    put16(pl + 56, s.rx_lat_max_us);
    put16(pl + 58, eng_txq_free());
    pl[60] = eng_pins();
    pl[61] = eng_mode();
    send_msg(T_STATS, auto_seq++, pl, STATS_LEN);
}

void app_loop(void)
{
    for (;;) {
        service_commands();
        service_rx();
        service_stats();
        usb_flush();
    }
}
