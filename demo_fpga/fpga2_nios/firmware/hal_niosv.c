/* Lớp phần cứng trên board DE2-115 (FPGA2), Nios V/m + HAL của Intel.
 * Tên base lấy từ system.h do BSP sinh ra: đặt tên thành phần trong Platform Designer ĐÚNG như dưới,
 * hoặc sửa các #define này cho khớp system.h. */
#include "hal.h"
#include "system.h"
#include "sys/alt_alarm.h"              /* alt_nticks, alt_ticks_per_second */
#include "sys/alt_timestamp.h"          /* alt_timestamp: bộ đếm chu kỳ, để đo tmax */
#include "altera_avalon_pio_regs.h"
#include "altera_avalon_spi_regs.h"
#include "altera_avalon_jtag_uart_regs.h"
#include "spi28.h"

#define SPI_BASE      SPI_0_BASE          /* SPI (3 Wire Serial) master, 8 bit, mode 0, 2,5 MHz, 1 slave */
#define GPIO_IN_BASE  PIO_GPIO_IN_BASE    /* 4 bit vào: tx_done, rx_done, parity_err, irq */
#define LEDR_BASE     PIO_LEDR_BASE       /* 18 bit ra */
#define LEDG_BASE     PIO_LEDG_BASE       /* 9 bit ra */
#define HEX_LO_BASE   PIO_HEX_LO_BASE     /* 28 bit ra: HEX3..HEX0, mỗi số 7 bit */
#define HEX_HI_BASE   PIO_HEX_HI_BASE     /* 28 bit ra: HEX7..HEX4 */
#define SW_BASE       PIO_SW_BASE         /* 18 bit vào */
#define KEY_BASE      PIO_KEY_BASE        /* 4 bit vào, nút nhấn = 0 */
#define JTAG_BASE     JTAG_UART_0_BASE

/* Nios V/m build -march=rv32i: không có lệnh nhân/chia, mỗi phép chia là hàm phần mềm chậm.
 * hal_ms chạy mỗi vòng app_step, nên không được có phép tính nào: tick của HAL đã là 1 ms. */
#if ALT_CPU_TICKS_PER_SEC != 1000
#error "hal_ms giả định tick HAL = 1 ms; sửa hal_ms nếu đổi tần số tick trong BSP"
#endif
uint32_t hal_ms(void) { return (uint32_t)alt_nticks(); }

/* Chu kỳ thô từ bộ đếm timestamp (mtime của CPU), 32 bit: trừ 2 lần đọc vẫn đúng khi tràn.
 * Không đổi ra µs ở đây để vòng lặp không có phép chia; chỉ đổi khi in (hal_cycles_to_us). */
uint32_t hal_cycles(void)
{
    static int started;
    if (!started) { alt_timestamp_start(); started = 1; }
    return (uint32_t)alt_timestamp();
}
/* 1 phép chia, chỉ gọi lúc in dòng ST (việc chậm, hiếm). */
uint32_t hal_cycles_to_us(uint32_t c) { return c / (uint32_t)(alt_timestamp_freq() / 1000000u); }

/* Không dùng alt_avalon_spi_command(): hàm này gửi hết byte ghi RỒI mới đọc, còn khung của IP cần
 * đọc MISO ĐỒNG THỜI với MOSI suốt khung. Vì vậy tự đẩy, bật SSO để giữ cs_n thấp cả khung.
 * Lõi SPI đặt dataWidth = 28 (nios_sys.tcl): khung 56 bit = 2 từ (spi28.h). Từ 1 nạp sẵn vào thanh ghi
 * giữ ngay khi TRDY lên, nên SCLK chạy liền 56 xung; mỗi từ 11,2 µs, đủ lâu để đọc RXDATA trước khi tràn. */
static uint32_t spi_status(void) { return IORD_ALTERA_AVALON_SPI_STATUS(SPI_BASE); }

void hal_spi_xfer7(const uint8_t tx[7], uint8_t rx[7])
{
    uint32_t w[2], r[2];
    spi28_pack(tx, w);
    IOWR_ALTERA_AVALON_SPI_SLAVE_SEL(SPI_BASE, 1);
    IOWR_ALTERA_AVALON_SPI_CONTROL(SPI_BASE, ALTERA_AVALON_SPI_CONTROL_SSO_MSK);
    (void)IORD_ALTERA_AVALON_SPI_RXDATA(SPI_BASE);             /* bỏ từ cũ nếu còn */
    IOWR_ALTERA_AVALON_SPI_TXDATA(SPI_BASE, w[0]);             /* lõi rảnh: từ 0 vào thanh ghi dịch ngay */
    while (!(spi_status() & ALTERA_AVALON_SPI_STATUS_TRDY_MSK)) {}
    IOWR_ALTERA_AVALON_SPI_TXDATA(SPI_BASE, w[1]);             /* nạp sẵn từ 1: không hở giữa 2 từ */
    for (int i = 0; i < 2; i++) {
        while (!(spi_status() & ALTERA_AVALON_SPI_STATUS_RRDY_MSK)) {}
        r[i] = IORD_ALTERA_AVALON_SPI_RXDATA(SPI_BASE);
    }
    while (!(spi_status() & ALTERA_AVALON_SPI_STATUS_TMT_MSK)) {}
    IOWR_ALTERA_AVALON_SPI_CONTROL(SPI_BASE, 0);                /* thả SSO -> cs_n lên: hết khung */
    spi28_unpack(r, rx);
}

uint32_t hal_gpio_in(void) { return IORD_ALTERA_AVALON_PIO_DATA(GPIO_IN_BASE) & 0xF; }
uint32_t hal_sw(void)      { return IORD_ALTERA_AVALON_PIO_DATA(SW_BASE) & 0x3FFFF; }
uint32_t hal_key(void)     { return ~IORD_ALTERA_AVALON_PIO_DATA(KEY_BASE) & 0xF; }   /* DE2-115: nhấn = 0 */
void hal_ledr(uint32_t v)  { IOWR_ALTERA_AVALON_PIO_DATA(LEDR_BASE, v & 0x3FFFF); }
void hal_ledg(uint32_t v)  { IOWR_ALTERA_AVALON_PIO_DATA(LEDG_BASE, v & 0x1FF); }

/* DE2-115: đoạn sáng khi chân = 0, nên đảo. Board không nối dấu chấm, chỉ dùng 7 bit. */
void hal_hex(const uint8_t seg[8])
{
    uint32_t lo = 0, hi = 0;
    for (int i = 0; i < 4; i++) {
        lo |= (uint32_t)(~seg[i] & 0x7F) << (7 * i);
        hi |= (uint32_t)(~seg[i + 4] & 0x7F) << (7 * i);
    }
    IOWR_ALTERA_AVALON_PIO_DATA(HEX_LO_BASE, lo);
    IOWR_ALTERA_AVALON_PIO_DATA(HEX_HI_BASE, hi);
}

/* JTAG UART đọc thẳng thanh ghi: không chặn, không cần stdio. */
int hal_jtag_getc(void)
{
    uint32_t d = IORD_ALTERA_AVALON_JTAG_UART_DATA(JTAG_BASE);
    return (d & ALTERA_AVALON_JTAG_UART_DATA_RVALID_MSK) ? (int)(d & 0xFF) : -1;
}

/* Không chờ: FIFO JTAG đầy thì trả 0, firmware giữ chữ trong bộ đệm của nó và thử lại sau.
 * (Bản cũ đứng chờ vài ms mỗi dòng ST, làm Nios không kịp đọc byte UART -> overrun.) */
int hal_jtag_try_putc(char c)
{
    if (!(IORD_ALTERA_AVALON_JTAG_UART_CONTROL(JTAG_BASE) & ALTERA_AVALON_JTAG_UART_CONTROL_WSPACE_MSK)) return 0;
    IOWR_ALTERA_AVALON_JTAG_UART_DATA(JTAG_BASE, (uint8_t)c);
    return 1;
}
