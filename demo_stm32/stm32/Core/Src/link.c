/* Đóng gói và giải mã bản tin USB (kế hoạch mục 2.1). */
#include <string.h>
#include "link.h"

/* CRC-16/CCITT-FALSE: poly 0x1021, khởi tạo 0xFFFF, không đảo bit.
 * Tính từng bit thay vì bảng 512 byte: bản tin ngắn, tiết kiệm flash, đủ nhanh cho USB FS. */
uint16_t crc16(const uint8_t *p, uint32_t n)
{
    uint16_t crc = 0xFFFFu;
    while (n--) {
        crc ^= (uint16_t)(*p++ << 8);
        for (int i = 0; i < 8; i++)
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
    }
    return crc;
}

uint32_t link_encode(uint8_t *out, uint8_t type, uint8_t seq, const uint8_t *pl, uint8_t len)
{
    out[0] = LINK_SOF;
    out[1] = type;
    out[2] = seq;
    out[3] = len;
    if (len) memcpy(out + 4, pl, len);
    uint16_t crc = crc16(out + 1, 3u + len);       /* từ TYPE đến hết PAYLOAD */
    out[4 + len] = (uint8_t)crc;                   /* byte thấp trước */
    out[5 + len] = (uint8_t)(crc >> 8);
    return LINK_OVERHEAD + len;
}

/* Bỏ byte A5 đầu bộ đệm rồi dời tới A5 kế tiếp (luật đồng bộ lại ở mục 2.1). */
static void resync(link_rx_t *rx)
{
    uint16_t i = 1;
    while (i < rx->n && rx->buf[i] != LINK_SOF) i++;
    rx->n -= i;
    memmove(rx->buf, rx->buf + i, rx->n);
}

/* Thử lấy một bản tin từ đầu bộ đệm. Lặp vì sau khi đồng bộ lại, các byte còn giữ
 * có thể đã chứa đủ một bản tin khác (ví dụ LEN hỏng nuốt cả bản tin sau). */
static bool parse(link_rx_t *rx, link_msg_t *msg)
{
    while (rx->n >= 4) {
        uint8_t len = rx->buf[3];
        if (len > LINK_MAX_LEN) { resync(rx); continue; }
        uint16_t total = (uint16_t)(LINK_OVERHEAD + len);
        if (rx->n < total) return false;           /* chưa đủ byte */
        uint16_t crc = (uint16_t)(rx->buf[4 + len] | rx->buf[5 + len] << 8);
        if (crc16(rx->buf + 1, 3u + len) != crc) { resync(rx); continue; }
        msg->type = rx->buf[1];
        msg->seq  = rx->buf[2];
        msg->len  = len;
        memcpy(msg->pl, rx->buf + 4, len);
        rx->n -= total;                            /* giữ phần còn lại cho lần sau */
        memmove(rx->buf, rx->buf + total, rx->n);
        return true;
    }
    return false;
}

bool link_feed(link_rx_t *rx, uint8_t byte, link_msg_t *msg)
{
    if (rx->n == 0 && byte != LINK_SOF) return false;   /* ngoài bản tin: chỉ chờ A5 */
    rx->buf[rx->n++] = byte;                            /* n < sizeof buf: parse luôn cắt khi đủ một bản tin */
    return parse(rx, msg);
}
