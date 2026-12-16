/* Chọn khung SPI kế tiếp (kế hoạch mục 3.2). C thuần, kiểm bằng gcc trên PC. */
#ifndef SCHED_H
#define SCHED_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { OP_NONE, OP_RX_STAT, OP_RX_DATA, OP_XFER, OP_TX_DATA, OP_TX_START } op_t;

typedef struct {
    bool rx_done, tx_done, irq;              /* mức chân */
    bool auto_rx, pc_rts, tx_dis, err_irq;   /* err_irq: bản sao IER == 0x04 */
    bool stat_read, last_rx, tx_half, xfer;  /* trạng thái engine */
    bool rx_backoff;                         /* khung RX vừa rồi lỗi: nhường một lượt cho việc khác */
    uint16_t txq;                            /* số byte chờ phát */
} sched_in_t;

/* Hàm đường nóng chạy từ RAM trên STM32 (không chờ flash 2 chu kỳ). Trên PC (test) để trống. */
#if defined(__arm__)
#define RAMFUNC __attribute__((section(".RamFunc"), noinline))
#else
#define RAMFUNC
#endif

op_t sched_next(const sched_in_t *s);

#endif
