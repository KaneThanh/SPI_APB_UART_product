/* Dựng nội dung 8 LED 7 đoạn (HEX7..HEX0). Không chạm phần cứng: chỉ điền mảng seg[8]. */
#ifndef DISPLAY_H
#define DISPLAY_H
#include <stdint.h>

/* Baud thật IP đang chạy, ở pclk 25 MHz: 25e6 / (16*div_int + div_frac). 0 nếu div_int = 0. */
uint32_t baud_rate(uint32_t baud_reg);

/* SW1 = 0: HEX7-4 baud / 100 (115200 -> 1152), HEX3 trống, HEX2-0 khung (8n1, 8E1, 7o2).
 * SW1 = 1: HEX7-6 số byte nhận (hex), HEX5-2 trống, HEX1-0 byte cuối (hex). */
void display_render(uint8_t seg[8], int sw1, uint32_t baud_reg, uint32_t cfg, uint8_t rx_count, uint8_t last_byte);

#endif
