/* Truy cập thanh ghi IP apb_uart qua cầu SPI của wrapper tt_um_hust_apb_uart.
 * Mỗi lần đọc / ghi một thanh ghi = đúng 1 khung SPI 7 byte (spec mục SPI). */
#ifndef UART_IP_H
#define UART_IP_H
#include <stdint.h>

/* Chỉ số thanh ghi = cmd[3:0] trong byte B0 (địa chỉ APB = chỉ số * 4). */
enum { REG_TXDATA = 0, REG_RXDATA = 1, REG_CFG = 2, REG_CTRL = 3, REG_STAT = 4, REG_BAUD = 5, REG_IER = 6 };

/* Bit STAT. */
#define STAT_TX_DONE    0x01u
#define STAT_RX_DONE    0x02u
#define STAT_PARITY_ERR 0x04u
#define STAT_RX_BUSY    0x08u
#define STAT_FRAME_ERR  0x40u
#define STAT_OVERRUN    0x80u

#define CTRL_START_TX   0x001u

/* Byte B6 trên MISO. */
#define B6_PSLVERR 0x01u
#define B6_CMD_ERR 0x02u

/* Đóng / tách khung (tách riêng để test so byte với H-10, H-11). */
void     ip_frame(uint8_t tx[7], int write, int idx, uint32_t data);
uint32_t ip_frame_data(const uint8_t rx[7]);

/* Trả về byte B6 (0 = thành công). Đọc RXDATA có tác dụng phụ: xoá 4 cờ rx. */
uint8_t ip_read(int idx, uint32_t *val);
uint8_t ip_write(int idx, uint32_t val);

#endif
