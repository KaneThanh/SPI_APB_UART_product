/* Lõi giả lập 2 board: firmware thật (app.c) + mô hình IP (test/mock_hw.c) + đường RS-232 giữa PC và IP.
 * Không có socket hay stdin ở đây (board_sim.c lo phần đó) để sim_test.c chạy được trong thời gian ảo.
 * Thời gian tính bằng 0,1 µs (mock_t), giống mock_hw. */
#ifndef SIM_CORE_H
#define SIM_CORE_H
#include <stdint.h>

extern uint32_t sim_cpu_t;        /* thời gian CPU mỗi vòng app_step (0,1 µs), giả lập độ chậm của Nios */
extern uint64_t sim_rx_t_last;    /* lúc byte gần nhất vào IP (để test nhịp truyền) */

void sim_init(void);                              /* board vừa nạp: IP reset, firmware app_init */
void sim_from_app(const uint8_t *buf, int n);     /* gói TCP app -> sim ('D', 'F', 'R'), có thể bị cắt đôi */
void sim_jtag_line(const char *line);             /* 1 dòng lệnh từ app (không cần '\n') */
void sim_run_until(uint64_t t);                   /* chạy firmware tới thời điểm ảo t */
int  sim_take_to_app(uint8_t *buf, int max);      /* lấy gói sim -> app ('D', 'C') */
int  sim_take_jtag(char *buf, int max);           /* lấy chữ firmware in ra JTAG */

#endif
