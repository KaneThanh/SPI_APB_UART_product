/* Engine SPI: chạy khung 56 bit bằng DMA, tự đọc RX / phát TX theo sched_next, giữ bộ đếm.
 * Mọi hàm engine_* (trừ ghi chú khác) chạy trong ngắt ưu tiên 0; vòng lặp chính chỉ dùng các hàm eng_* dưới đây. */
#ifndef ENGINE_H
#define ENGINE_H
#include <stdbool.h>
#include <stdint.h>

#define TXQ_SIZE   1024u      /* hàng đợi byte chờ phát (lũy thừa 2) */
#define RXR_SIZE   2048u      /* ring byte đã đọc từ IP (lũy thừa 2) */
#define ERRQ_SIZE  16u        /* ring báo lỗi RX_ERROR */

#define MODE_AUTO_RX 0x01u
#define MODE_PC_RTS  0x02u

/* Bộ đếm gửi trong STATS (mục 2.4), đúng thứ tự các trường u32. */
typedef struct {
    uint32_t now_us, rx_bytes, tx_bytes, parity_cnt, frame_cnt, overrun_cnt,
             spi_frames, spi_err, rx_drop, irq_edges,
             rx_first_us, rx_last_us, tx_first_us, tx_last_us;
    uint16_t rx_lat_max_us;
} eng_stats_t;

typedef struct { uint32_t index; uint8_t stat; } eng_err_t;

void     spi_frame_start(const uint8_t mosi[7]);   /* task S1; chỉ engine gọi, kết quả trong ngắt DMA */
void     eng_init(void);                 /* gọi một lần sau HAL_Init và clock */
uint32_t eng_now_us(void);               /* đồng hồ µs 32 bit (TIM2 + TIM3), gọi được ở mọi ngữ cảnh */
void     eng_kick(void);                 /* báo engine có việc mới: chạy engine trong ngắt EXTI0 */

/* Cấu hình chế độ (MODE). */
void     eng_set_mode(uint8_t flags);
uint8_t  eng_mode(void);

/* Hàng đợi TX (vòng chính ghi, engine đọc). */
uint16_t eng_txq_free(void);
uint16_t eng_txq_used(void);
bool     eng_txq_push(const uint8_t *p, uint16_t n);   /* cả gói hoặc không gì */
void     eng_txq_flush(void);
bool     eng_tx_half(void);                            /* đã ghi TXDATA, chưa ghi CTRL */

/* Ring RX (engine ghi, vòng chính đọc). Trả số byte chép được, *first = chỉ số byte đầu. */
uint16_t eng_rx_avail(void);
uint16_t eng_rx_read(uint8_t *dst, uint16_t max, uint32_t *first);
bool     eng_err_pop(eng_err_t *e);

/* Một khung SPI_XFER của PC. post trả false nếu khung trước chưa xong. */
bool     eng_xfer_post(const uint8_t mosi[7]);
bool     eng_xfer_done(uint8_t miso[7]);               /* true một lần khi khung đã chạy */

void     eng_stats(eng_stats_t *out);    /* chụp bộ đếm, now_us điền sẵn */
void     eng_stats_reset(void);
uint8_t  eng_pins(void);                 /* bit 0 rx_done, 1 tx_done, 2 irq, 3 parity_err */

#endif
