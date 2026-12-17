/* Test đóng/tách khung 7 byte <-> 2 từ SPI 28 bit (spi28.h), theo spec khung 56 bit MSB trước.
 * Chạy: gcc -std=c99 -Wall -Wextra -I. test/spi28_test.c -o /tmp/s28 && /tmp/s28 */
#include "../spi28.h"
#include <stdio.h>
#include <string.h>

static int failed;
static void check(const char *id, int ok, const char *what)
{
    printf("%s %-4s %s\n", ok ? "PASS" : "FAIL", id, what);
    if (!ok) failed++;
}

int main(void)
{
    /* Khung ghi BAUD 0x900D (H-10): 85 00 00 00 90 0D 00 -> 56 bit = 0x85000000900D00.
     * Từ 0 = 28 bit cao = 0x8500000, từ 1 = 28 bit thấp = 0x0900D00. */
    const uint8_t f[7] = {0x85, 0, 0, 0, 0x90, 0x0D, 0};
    uint32_t w[2];
    spi28_pack(f, w);
    check("S1", w[0] == 0x8500000u && w[1] == 0x0900D00u, "đóng khung BAUD: 0x8500000, 0x0900D00");

    /* Mọi bit đều đi đúng chỗ: mẫu đủ 56 bit khác nhau, tách lại phải ra nguyên. */
    const uint8_t g[7] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE};
    uint8_t back[7];
    spi28_pack(g, w);
    check("S2", w[0] == 0x1234567u && w[1] == 0x89ABCDEu, "nửa byte B3 chia đôi: 0x1234567, 0x89ABCDE");
    spi28_unpack(w, back);
    check("S3", memcmp(g, back, 7) == 0, "tách lại ra đúng 7 byte");

    /* Bit thừa phía trên 28 bit (rác từ lõi SPI) không được lọt vào byte. */
    uint32_t r[2] = {0xF0000001u, 0xF0000002u};
    spi28_unpack(r, back);
    const uint8_t want[7] = {0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x02};
    check("S4", memcmp(back, want, 7) == 0, "bỏ 4 bit cao của từ 32 bit");

    printf(failed ? "TONG: FAIL %d\n" : "TONG: PASS\n", failed);
    return failed != 0;
}
