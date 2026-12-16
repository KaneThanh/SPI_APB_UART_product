/* Luật lập lịch SPI (kế hoạch mục 3.2): mỗi lần SPI rảnh chọn đúng một khung. */
#include "sched.h"

/* Việc ngoài RX theo thứ tự ưu tiên 3, 4, 5. Tách riêng vì luật 2 cần biết "có việc khác chờ không". */
static op_t other_work(const sched_in_t *s)
{
    if (s->tx_half) return OP_TX_START;                       /* đã ghi TXDATA: ghi CTRL ngay */
    if (s->xfer)    return OP_XFER;                           /* lệnh thanh ghi của PC */
    if (s->txq && s->tx_done && !s->tx_dis) return OP_TX_DATA; /* IP rảnh và còn byte để phát */
    return OP_NONE;
}

RAMFUNC op_t sched_next(const sched_in_t *s)
{
    /* 1. Đã đọc STAT cho byte lỗi: đọc nốt RXDATA của chính byte đó (đọc sẽ xoá cờ lỗi). */
    if (s->stat_read) return OP_RX_DATA;

    op_t other = other_work(s);
    if (s->auto_rx && s->rx_done) {
        /* 2. Không RTS thì RX được xét sau từng khung, nếu không sẽ overrun.
         * Có RTS thì PC tự chờ, nên nhường một khung khi vừa đọc RX và có việc khác. */
        /* Khung RX vừa lỗi (dây MISO hở, đọc toàn 1...): nhường một lượt, nếu không sẽ đọc lại mãi
         * và lệnh của PC không bao giờ được chạy. */
        bool yield = (s->pc_rts && s->last_rx) || s->rx_backoff;
        if (!(yield && other != OP_NONE))
            return (s->irq && s->err_irq) ? OP_RX_STAT : OP_RX_DATA;
    }
    return other;
}
