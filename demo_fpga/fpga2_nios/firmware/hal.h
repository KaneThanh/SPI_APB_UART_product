/* Lớp phần cứng: mọi thứ phụ thuộc board / Platform Designer đi qua các hàm này.
 * Trên board: hal_niosv.c. Khi test trên PC: test/mock_hw.c (IP giả).
 * Nhờ tách lớp này, logic trong app.c test được bằng gcc mà không cần FPGA. */
#ifndef HAL_H
#define HAL_H
#include <stdint.h>

/* 4 dây GPIO từ FPGA1 (bit trả về của hal_gpio_in). */
#define PIN_TX_DONE    0x1u
#define PIN_RX_DONE    0x2u
#define PIN_PARITY_ERR 0x4u
#define PIN_IRQ        0x8u

uint32_t hal_ms(void);                                   /* đồng hồ ms, chạy liên tục */
uint32_t hal_cycles(void);                               /* bộ đếm chu kỳ thô 32 bit (đo tmax, không phép chia) */
uint32_t hal_cycles_to_us(uint32_t c);                   /* đổi chu kỳ ra µs; có phép chia, chỉ dùng lúc in */
void     hal_spi_xfer7(const uint8_t tx[7], uint8_t rx[7]); /* 1 khung SPI 56 bit, cs_n thấp suốt khung */
uint32_t hal_gpio_in(void);                              /* PIN_* ở trên */
uint32_t hal_sw(void);                                   /* SW[17:0], bit = 1 khi gạt lên */
uint32_t hal_key(void);                                  /* KEY[3:0], bit = 1 khi ĐANG NHẤN (đã đảo mức) */
void     hal_ledr(uint32_t v);                           /* LEDR[17:0] */
void     hal_ledg(uint32_t v);                           /* LEDG[8:0] */
void     hal_hex(const uint8_t seg[8]);                  /* seg[i] cho HEXi; bit0 = a ... bit6 = g, 1 = sáng */
int      hal_jtag_getc(void);                            /* 1 ký tự từ PC, -1 nếu chưa có (không chặn) */
int      hal_jtag_try_putc(char c);                      /* gửi 1 ký tự lên PC; 0 nếu FIFO đầy (không chặn) */

#endif
