#include "uart_ip.h"
#include "hal.h"

/* B0 = lệnh: bit 7 = ghi, [6:4] phải 000 (khác 000 -> cmd_err), [3:0] = chỉ số thanh ghi.
 * B1 = turnaround (0x00). B2..B5 = dữ liệu 32 bit, MSB trước. B6 = 0x00 (IP trả trạng thái ở MISO). */
void ip_frame(uint8_t tx[7], int write, int idx, uint32_t data)
{
    tx[0] = (uint8_t)((write ? 0x80 : 0x00) | (idx & 0x0F));
    tx[1] = 0;
    tx[2] = (uint8_t)(data >> 24); tx[3] = (uint8_t)(data >> 16);
    tx[4] = (uint8_t)(data >> 8);  tx[5] = (uint8_t)data;
    tx[6] = 0;
}

/* Với lệnh đọc, IP đặt giá trị thanh ghi vào B2..B5 trên MISO. */
uint32_t ip_frame_data(const uint8_t rx[7])
{
    return (uint32_t)rx[2] << 24 | (uint32_t)rx[3] << 16 | (uint32_t)rx[4] << 8 | rx[5];
}

uint8_t ip_read(int idx, uint32_t *val)
{
    uint8_t tx[7], rx[7];
    ip_frame(tx, 0, idx, 0);
    hal_spi_xfer7(tx, rx);
    *val = ip_frame_data(rx);
    return rx[6] & (B6_PSLVERR | B6_CMD_ERR);
}

uint8_t ip_write(int idx, uint32_t val)
{
    uint8_t tx[7], rx[7];
    ip_frame(tx, 1, idx, val);
    hal_spi_xfer7(tx, rx);
    return rx[6] & (B6_PSLVERR | B6_CMD_ERR);
}
