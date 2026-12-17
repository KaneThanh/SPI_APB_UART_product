/* Khung bản tin USB giữa app PC và STM32 (kế hoạch mục 2.1).
 * A5 | TYPE | SEQ | LEN (<= 200) | PAYLOAD | CRC16 (byte thấp trước)
 * C thuần, không phụ thuộc HAL: kiểm được bằng gcc trên PC (test/test_host.c). */
#ifndef LINK_H
#define LINK_H
#include <stdbool.h>
#include <stdint.h>

#define LINK_SOF      0xA5u
#define LINK_MAX_LEN  200u
#define LINK_OVERHEAD 6u                     /* A5, TYPE, SEQ, LEN, CRC 2 byte */

typedef struct {
    uint8_t type, seq, len;
    uint8_t pl[LINK_MAX_LEN];
} link_msg_t;

/* Bộ giải mã: giữ các byte của một bản tin đang nhận dở. Khởi tạo bằng {0}. */
typedef struct {
    uint8_t  buf[LINK_MAX_LEN + LINK_OVERHEAD];
    uint16_t n;
} link_rx_t;

uint16_t crc16(const uint8_t *p, uint32_t n);
/* Ghi bản tin vào out (cần len + 6 byte), trả về số byte đã ghi. */
uint32_t link_encode(uint8_t *out, uint8_t type, uint8_t seq, const uint8_t *pl, uint8_t len);
/* Nạp 1 byte; trả true và điền msg khi vừa có một bản tin đúng CRC. */
bool link_feed(link_rx_t *rx, uint8_t byte, link_msg_t *msg);

#endif
