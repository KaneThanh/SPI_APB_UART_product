/* Khung SPI 56 bit của IP = 2 từ 28 bit cho lõi Altera SPI đặt dataWidth = 28.
 * Vì sao 28 bit: 7 lần ghi 8 bit để lại 7 khoảng hở (CPU chờ RRDY từng byte), đo được khung 36 µs thay vì 22,4 µs.
 * 2 từ 28 bit chỉ còn 1 khoảng hở, và mỗi từ kéo dài 11,2 µs nên CPU dư thời gian đọc (không tràn nhận ROE).
 * Lõi đẩy MSB trước, nên từ 0 = 28 bit cao của khung (B0, B1, B2, nửa cao B3), từ 1 = 28 bit thấp. */
#ifndef SPI28_H
#define SPI28_H
#include <stdint.h>

static inline void spi28_pack(const uint8_t b[7], uint32_t w[2])
{
    w[0] = (uint32_t)b[0] << 20 | (uint32_t)b[1] << 12 | (uint32_t)b[2] << 4 | (uint32_t)b[3] >> 4;
    w[1] = (uint32_t)(b[3] & 0x0F) << 24 | (uint32_t)b[4] << 16 | (uint32_t)b[5] << 8 | b[6];
}

/* Lõi trả RXDATA 32 bit; chỉ 28 bit thấp là dữ liệu nên bỏ 4 bit cao. */
static inline void spi28_unpack(const uint32_t w[2], uint8_t b[7])
{
    uint32_t hi = w[0] & 0x0FFFFFFFu, lo = w[1] & 0x0FFFFFFFu;
    b[0] = (uint8_t)(hi >> 20); b[1] = (uint8_t)(hi >> 12); b[2] = (uint8_t)(hi >> 4);
    b[3] = (uint8_t)((hi & 0x0F) << 4 | lo >> 24);
    b[4] = (uint8_t)(lo >> 16); b[5] = (uint8_t)(lo >> 8); b[6] = (uint8_t)lo;
}

#endif
