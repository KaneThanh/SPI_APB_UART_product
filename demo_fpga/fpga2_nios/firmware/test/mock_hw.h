/* Phần cứng giả để test firmware trên PC: mô hình IP theo spec + GPIO/LED/HEX/SW/KEY/JTAG/đồng hồ. */
#ifndef MOCK_HW_H
#define MOCK_HW_H
#include <stdint.h>

typedef struct {
    uint32_t txdata, rxdata, cfg, baud, ier;
    int tx_done, rx_done, parity_err, frame_err, overrun, rx_busy;
    int tx_hold;               /* 1: TX không bao giờ xong (mô phỏng cts_n = 1 / kẹt) */
    int tx_auto;               /* 1: TX tự xong ở bước mock_tick kế tiếp */
    uint8_t sent[512]; int nsent;  /* byte IP đã phát ra tx */
    int pslverr_count;         /* số lệnh IP từ chối */
    int overrun_count;         /* số byte bị đè do RXDATA chưa đọc (đếm cả khi cờ đã bị xoá) */
} mock_ip_t;

extern mock_ip_t ip;
extern uint32_t mock_sw, mock_key, mock_ledr, mock_ledg;
extern uint8_t mock_seg[8];
extern char mock_out[8192];    /* chữ firmware in lên JTAG */
extern int mock_jtag_full;     /* 1: FIFO JTAG đầy (PC không rút), hal_jtag_try_putc trả 0 */
extern int mock_pins_broken;   /* 1: 4 dây trạng thái hở, hal_gpio_in luôn trả 0 */
extern uint32_t mock_pin_stuck0;  /* mặt nạ PIN_*: dây nào kẹt 0 (hở riêng từng dây) */
extern uint8_t mock_last_mosi[7], mock_last_miso[7];

/* Thời gian tính bằng 0,1 µs để biểu diễn đúng khung 22,4 µs và ký tự 86,8 µs. */
extern uint64_t mock_t;        /* đồng hồ hiện tại (64 bit: board_sim chạy hàng giờ, 32 bit tràn sau ~7 phút) */
extern uint32_t mock_frame_t;  /* thời gian 1 khung SPI (mặc định 224 = 22,4 µs ở 2,5 MHz) */
extern uint32_t mock_tx_t;     /* > 0: TX xong sau đúng chừng này kể từ lệnh CTRL (thay cho tx_auto) */
extern uint32_t mock_cpu_t;    /* thời gian CPU giả mỗi vòng app_step (tính trong hal_ms), 0 = bỏ qua */
extern void (*mock_advance_hook)(void);  /* gọi sau mỗi lần thời gian trôi (board_sim dùng cho đường RS-232) */
extern void (*mock_after_gpio)(void);    /* gọi ngay sau mỗi hal_gpio_in (test chen sự kiện vào giữa vòng) */
extern int mock_nrd[16], mock_nwr[16];  /* số khung đọc / ghi theo chỉ số thanh ghi */
extern uint8_t mock_log[4096]; extern int mock_nlog;  /* thứ tự khung: (ghi << 4) | chỉ số */

void mock_reset(void);                         /* IP như vừa reset: CFG 0, BAUD 0x900D, IER 0, tx_done 1 */
void mock_pc_send(uint8_t b, int parity_err, int frame_err);
void mock_jtag_feed(const char *s);            /* PC gõ lệnh */
int  mock_jtag_idle(void);                     /* 1 khi firmware đã đọc hết lệnh đang chờ */
void mock_tick(void);                          /* 1 ms trôi qua; TX tự xong nếu tx_auto */
void mock_stream(const uint8_t *buf, int n, uint32_t char_t);  /* PC gửi liên tục: byte k xong ở now + (k+1)·char_t */
void mock_advance(uint32_t dt);                /* thời gian trôi dt (0,1 µs): giao byte đến hạn, xong TX */
void mock_count_reset(void);                   /* xoá mock_nrd, mock_nwr, mock_log */
uint8_t mock_seg_char(char c);                 /* mã 7 đoạn mong đợi cho một ký tự, để test so */

#endif
