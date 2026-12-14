#include "display.h"
#include <string.h>

/* Mã 7 đoạn: bit0 = a ... bit6 = g, 1 = sáng (hal đảo mức nếu board dùng mức thấp). */
static const uint8_t DIGIT[16] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,      /* 0..7 */
    0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71 };    /* 8, 9, A, b, C, d, E, F */
#define SEG_N 0x54   /* chữ n thường: không parity */
#define SEG_O 0x5C   /* chữ o thường: parity lẻ (O hoa trùng số 0) */

uint32_t baud_rate(uint32_t baud_reg)
{
    uint32_t div_int = baud_reg & 0xFFF, div_frac = (baud_reg >> 12) & 0xF;
    uint32_t cycles = 16 * div_int + div_frac;
    return div_int ? (25000000u + cycles / 2) / cycles : 0;   /* làm tròn */
}

/* Số thập phân căn phải vào seg[lo..hi], bỏ số 0 đầu. */
static void put_dec(uint8_t seg[8], int lo, int hi, uint32_t v)
{
    for (int i = lo; i <= hi; i++) {
        seg[i] = (v || i == lo) ? DIGIT[v % 10] : 0;
        v /= 10;
    }
}

static void put_hex8(uint8_t seg[8], int lo, uint8_t v)
{
    seg[lo] = DIGIT[v & 0xF];
    seg[lo + 1] = DIGIT[v >> 4];
}

void display_render(uint8_t seg[8], int sw1, uint32_t baud_reg, uint32_t cfg, uint8_t rx_count, uint8_t last_byte)
{
    memset(seg, 0, 8);
    if (sw1) {
        put_hex8(seg, 6, rx_count);
        put_hex8(seg, 0, last_byte);
        return;
    }
    /* shortcut: DE2-115 không nối dấu chấm của LED 7 đoạn, nên hiện baud/100 (115200 -> 1152) thay cho 115.2.
     * Đổi baud ra thập phân cần ~10 phép chia (rv32i chia bằng phần mềm, ~0,1-0,2 ms), nên chỉ tính khi BAUD đổi. */
    static uint32_t cached_reg = 0xFFFFFFFFu;
    static uint8_t cached[8];
    if (baud_reg != cached_reg) {
        uint32_t r = baud_rate(baud_reg) / 100;
        if (r > 9999) r = 9999;
        memset(cached, 0, sizeof cached);
        put_dec(cached, 4, 7, r);
        cached_reg = baud_reg;
    }
    memcpy(seg + 4, cached + 4, 4);
    seg[2] = DIGIT[5 + (cfg & 3)];                                         /* số bit data */
    seg[1] = !(cfg & 8) ? SEG_N : (cfg & 16) ? DIGIT[0xE] : SEG_O;          /* n / E / o */
    seg[0] = DIGIT[(cfg & 4) ? 2 : 1];                                      /* số stop */
}
