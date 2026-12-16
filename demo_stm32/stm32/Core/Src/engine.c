/* Engine SPI (kế hoạch mục 3.1-3.3, task S1, S3, S4).
 *
 * Mô hình ngắt: EXTI0 (rx_done), EXTI1 (tx_done), EXTI15_10 (irq) và DMA1 kênh 2 (SPI1_RX xong)
 * cùng ưu tiên 0, nên không cắt ngang nhau: biến trạng thái engine không cần khoá.
 * Vòng lặp chính chỉ trao đổi qua ring buffer (một bên ghi head, một bên ghi tail) và eng_kick().
 * Ngắt chỉ đánh thức; engine luôn đọc MỨC chân để quyết định, nên cạnh đến lúc SPI bận không mất việc.
 * Chỉ ghi thẳng thanh ghi (không HAL) trong ngắt để khoảng nghỉ giữa hai khung nhỏ (mục tiêu <= 3 µs). */
#include <string.h>
#include "stm32f1xx.h"
#include "engine.h"
#include "sched.h"

/* ---------- Chân (kế hoạch Phần 1) ---------- */
#define CS_PIN      (1u << 4)    /* PA4  -> spi_cs_n */
#define PIN_RX_DONE (1u << 0)    /* PB0  <- rx_done (EXTI0) */
#define PIN_TX_DONE (1u << 1)    /* PB1  <- tx_done (EXTI1) */
#define PIN_IRQ     (1u << 10)   /* PB10 <- irq (EXTI10) */
#define PIN_PERR    (1u << 11)   /* PB11 <- parity_err (chỉ đọc mức) */

/* ---------- Khung SPI: byte 0 = {rw, 000, addr[3:0]}, byte 2..5 = data[31:0], byte 6 = trạng thái ---------- */
enum { R_TXDATA = 0, R_RXDATA = 1, R_CFG = 2, R_CTRL = 3, R_STAT = 4, R_IER = 6 };
#define CMD_WR      0x80u
#define STAT_RXDONE 0x02u
#define STAT_PERR   0x04u
#define STAT_FERR   0x40u
#define STAT_OVR    0x80u
#define IER_ERR     0x04u        /* err_ie: irq = 1 nghĩa là có lỗi RX */

/* ---------- Thời gian CS (72 MHz: 1 chu kỳ = 13,9 ns) ---------- */
#define CS_SETUP_CYC 15u         /* CS xuống trước SCLK đầu >= 200 ns */
#define CS_HIGH_CYC  22u         /* CS = 1 giữa hai khung >= 300 ns */

/* Đo đạc (task S5): đọc qua ST-Link, không gửi lên USB. Đơn vị: chu kỳ 72 MHz.
 * gap = từ lúc vào ngắt DMA tới lúc CS xuống cho khung kế (chỉ khi khung nối tiếp nhau).
 * frame = từ CS xuống tới lúc vào ngắt DMA. bsy = thời gian chờ SPI hết BSY. */
volatile uint32_t dbg_gap_sum, dbg_gap_max, dbg_gap_n, dbg_frame_sum, dbg_frame_n, dbg_bsy_max;
static uint32_t dbg_t_isr, dbg_t_cs;

/* Bộ đệm DMA: mosi đọc bởi kênh 3, miso ghi bởi kênh 2. */
static uint8_t mosi[7], miso[7];
static volatile bool busy;       /* đang có khung trên dây */
static op_t      cur;            /* loại khung đang chạy */
static uint32_t  cs_up_cyc;      /* DWT lúc CS lên, để giữ khoảng CS = 1 tối thiểu */

/* Trạng thái engine: chỉ ngắt ưu tiên 0 đọc/ghi. */
static bool     stat_read, last_rx, tx_half, irq_seen, rx_backoff;
static uint8_t  cfg_copy, ier_copy;          /* bản sao CFG, IER theo các khung không lỗi */
static uint32_t rx_rise_cyc;                 /* DWT lúc thấy cạnh lên rx_done gần nhất */
static bool     rx_edge_new;                 /* có cạnh rx_done mới từ lần đọc trước: rx_rise_us là của byte này */
static eng_stats_t st;
static volatile uint8_t mode = MODE_AUTO_RX; /* sau khi cấp nguồn: auto_rx = 1, pc_rts = 0 */

/* Hàng đợi TX: vòng chính ghi txq_head, engine ghi txq_tail. Đếm tràn tự nhiên, & (SIZE-1) lấy chỉ số. */
static uint8_t txq[TXQ_SIZE];
static volatile uint32_t txq_head, txq_tail;
/* Ring RX: engine ghi rxr_head, vòng chính ghi rxr_tail. */
static uint8_t rxr[RXR_SIZE];
static volatile uint32_t rxr_head, rxr_tail;
static uint32_t rx_read_idx;                 /* số byte vòng chính đã lấy: first_index của RX_DATA */
/* Ring lỗi RX_ERROR. */
static eng_err_t errq[ERRQ_SIZE];
static volatile uint32_t errq_head, errq_tail;
/* Một khung SPI_XFER: 0 rỗng, 1 chờ chạy, 2 đã chạy (vòng chính lấy kết quả). */
static uint8_t xfer_mosi[7], xfer_miso[7];
static volatile uint8_t xfer_state;

/* ===================================================================== */
/* Đồng hồ µs 32 bit: TIM2 đếm 1 MHz, mỗi lần tràn kích TIM3 đếm lên 1 (nối timer). */
RAMFUNC uint32_t eng_now_us(void)
{
    uint16_t hi, lo;
    /* Đọc hi hai lần: nếu TIM2 vừa tràn giữa hai lần đọc thì đọc lại.
     * Ba lần đọc thanh ghi APB1 lâu hơn độ trễ đồng bộ TRGO -> TIM3 (~2 chu kỳ), nên không lọt. */
    do { hi = (uint16_t)TIM3->CNT; lo = (uint16_t)TIM2->CNT; } while (hi != (uint16_t)TIM3->CNT);
    return (uint32_t)hi << 16 | lo;
}

static inline void wait_cyc(uint32_t since, uint32_t n)
{
    while (DWT->CYCCNT - since < n) {}
}

/* Task S1: bắt đầu một khung 56 bit. Kết quả có trong miso khi ngắt DMA1 kênh 2 chạy. */
RAMFUNC void spi_frame_start(const uint8_t m[7])
{
    if (m != mosi) for (int i = 0; i < 7; i++) mosi[i] = m[i];   /* không gọi memcpy trong flash */
    DMA1_Channel2->CNDTR = 7;
    DMA1_Channel3->CNDTR = 7;
    wait_cyc(cs_up_cyc, CS_HIGH_CYC);
    busy = true;
    GPIOA->BRR = CS_PIN;                         /* CS = 0 */
    uint32_t t = DWT->CYCCNT;
    if (dbg_t_isr) {                             /* khung nối tiếp: đo thời gian xử lý trong ngắt */
        uint32_t g = t - dbg_t_isr;
        dbg_gap_sum += g; dbg_gap_n++;
        if (g > dbg_gap_max) dbg_gap_max = g;
        dbg_t_isr = 0;
    }
    dbg_t_cs = t;
    wait_cyc(t, CS_SETUP_CYC);
    /* Bật RX trước TX: byte nhận đầu không bao giờ đến trước khi kênh RX sẵn sàng. */
    DMA1_Channel2->CCR |= DMA_CCR_EN;
    DMA1_Channel3->CCR |= DMA_CCR_EN;            /* TXE = 1 -> DMA nạp DR, SCLK chạy liền 56 xung */
}

/* ===================================================================== */
/* Đọc cờ cạnh EXTI ngay trong engine, không chờ ISR EXTI chạy: các ngắt cùng ưu tiên xếp hàng,
 * nếu chỉ ghi nhận trong ISR EXTI thì engine có thể quyết định bằng thời điểm/cờ cũ. */
RAMFUNC static void poll_edges(void)
{
    uint32_t pr = EXTI->PR & (EXTI_PR_PR0 | EXTI_PR_PR1 | EXTI_PR_PR10);
    if (!pr) return;
    EXTI->PR = pr;                               /* ghi 1 để xoá */
    if (pr & EXTI_PR_PR0) { rx_rise_cyc = DWT->CYCCNT; rx_edge_new = true; }
    if (pr & EXTI_PR_PR10) { st.irq_edges++; irq_seen = true; }
}

RAMFUNC static void build(uint8_t cmd, uint8_t d1, uint8_t d0)
{
    mosi[0] = cmd; mosi[1] = 0; mosi[2] = 0; mosi[3] = 0;
    mosi[4] = d1;  mosi[5] = d0; mosi[6] = 0;
}

RAMFUNC static void err_push(uint8_t stat)
{
    uint32_t h = errq_head;
    if (h - errq_tail >= ERRQ_SIZE) return;      /* đầy: bỏ báo cáo, bộ đếm vẫn đúng */
    errq[h & (ERRQ_SIZE - 1u)] = (eng_err_t){ st.rx_bytes, stat };
    errq_head = h + 1u;
}

/* Theo dõi CFG/IER và soft_rst từ khung SPI_XFER không lỗi (mục 3.3, cuối). */
RAMFUNC static void track_xfer(void)
{
    uint8_t cmd = xfer_mosi[0];
    if (cmd & 0x70u) return;                     /* cmd_err: IP bỏ qua */
    uint8_t idx = cmd & 0x0Fu;
    if (cmd & CMD_WR) {
        if (idx == R_CFG) cfg_copy = xfer_mosi[5] & 0x7Fu;
        if (idx == R_IER) ier_copy = xfer_mosi[5] & 0x07u;
        if (idx == R_CTRL && (xfer_mosi[4] & 1u)) {   /* soft_rst: IP về mặc định, bỏ hàng đợi TX */
            cfg_copy = 0; ier_copy = 0;
            txq_tail = txq_head;
            tx_half = false;
        }
    } else {
        if (idx == R_CFG) cfg_copy = xfer_miso[5] & 0x7Fu;
        if (idx == R_IER) ier_copy = xfer_miso[5] & 0x07u;
    }
}

/* Kết quả khung vừa xong, chép ra trước khi khung kế ghi đè miso. */
typedef struct { op_t op; uint8_t d5, d6; } done_t;

/* Phần 1, trước khi chọn khung kế: chỉ các trạng thái mà sched_next cần. Giữ ngắn để khoảng nghỉ nhỏ. */
RAMFUNC static void frame_state(const done_t *d)
{
    bool ok = d->d6 == 0;                        /* byte cuối: bit 0 pslverr, bit 1 cmd_err */
    rx_backoff = !ok && (d->op == OP_RX_STAT || d->op == OP_RX_DATA);
    switch (d->op) {
    case OP_RX_STAT:
        stat_read = ok && (d->d5 & STAT_RXDONE); /* luật 1: đọc RXDATA của byte này ngay sau */
        irq_seen = false;
        last_rx = true;
        break;
    case OP_RX_DATA:
        /* Overrun xảy ra sau lúc quyết định đọc thì chính lần đọc này xoá cờ: irq đã lên rồi xuống.
         * Đọc chân irq ngay bây giờ, trước khi khung kế (có thể là đọc byte mới) đổi cờ. */
        if (ier_copy == IER_ERR && !(GPIOB->IDR & PIN_IRQ)) {
            if (irq_seen) st.overrun_cnt++;
            irq_seen = false;
        }
        stat_read = false;
        last_rx = true;
        break;
    case OP_TX_DATA:
        if (ok) { tx_half = true; txq_tail = txq_tail + 1u; }   /* lỗi: giữ byte, thử lại */
        last_rx = false;
        break;
    case OP_TX_START:
        tx_half = false;
        last_rx = false;
        break;
    case OP_XFER:
        if (ok) track_xfer();                    /* CFG/IER/soft_rst đổi quyết định của khung kế */
        xfer_state = 2;
        last_rx = false;
        break;
    default:
        break;
    }
}

/* Phần 2, sau khi khung kế đã chạy: bộ đếm, thời điểm, ring RX. Song song với SPI nên không làm chậm. */
RAMFUNC static void frame_stats(const done_t *d, uint8_t rx_byte)
{
    bool ok = d->d6 == 0;
    st.spi_frames++;
    if (!ok) st.spi_err++;
    if (!ok) return;
    switch (d->op) {
    case OP_RX_STAT:
        if (d->d5 & STAT_PERR) st.parity_cnt++;
        if (d->d5 & STAT_FERR) st.frame_cnt++;
        if (d->d5 & STAT_OVR)  st.overrun_cnt++;  /* cờ dính: 9 byte bị bỏ vẫn là 1 lần */
        if (d->d5 & (STAT_PERR | STAT_FERR | STAT_OVR)) err_push(d->d5);
        break;
    case OP_RX_DATA: {
        uint32_t now = eng_now_us();
        uint32_t h = rxr_head;
        if (h - rxr_tail < RXR_SIZE) { rxr[h & (RXR_SIZE - 1u)] = rx_byte; rxr_head = h + 1u; }
        else st.rx_drop++;
        if (st.rx_bytes == 0) st.rx_first_us = now;
        st.rx_last_us = now;
        st.rx_bytes++;
        break;
    }
    case OP_TX_START: {
        uint32_t now = eng_now_us();
        if (st.tx_bytes == 0) st.tx_first_us = now;
        st.tx_last_us = now;
        st.tx_bytes++;
        break;
    }
    default:
        break;
    }
}

/* Chọn và bắt đầu khung kế tiếp nếu SPI rảnh. */
RAMFUNC static void engine_run(void)
{
    if (busy) return;
    /* Không gọi poll_edges ở đây: mọi nơi gọi engine_run (ngắt DMA, EXTI0/1/15_10) đã gọi ngay trước. */
    uint32_t idr = GPIOB->IDR;
    uint8_t  m = mode;
    sched_in_t s = {
        .rx_done = idr & PIN_RX_DONE, .tx_done = idr & PIN_TX_DONE, .irq = idr & PIN_IRQ,
        .auto_rx = m & MODE_AUTO_RX, .pc_rts = m & MODE_PC_RTS,
        .tx_dis = cfg_copy & 0x20u, .err_irq = ier_copy == IER_ERR,
        .stat_read = stat_read, .last_rx = last_rx, .tx_half = tx_half, .xfer = xfer_state == 1,
        .rx_backoff = rx_backoff,
        .txq = (uint16_t)(txq_head - txq_tail),
    };
    op_t op = sched_next(&s);
    switch (op) {
    case OP_NONE:
        dbg_t_isr = 0;                           /* SPI nghỉ vì hết việc: không tính là khoảng nghỉ */
        return;
    case OP_RX_STAT:
        build(R_STAT, 0, 0);
        break;
    case OP_RX_DATA:
        build(R_RXDATA, 0, 0);
        /* Trễ từ cạnh rx_done tới lúc CS xuống. Chỉ đo khi có cạnh mới: byte kế đến đúng lúc đang đọc
         * thì rx_done không xuống nên không có cạnh, rx_rise_us còn là của byte trước (sai cả 1 ký tự). */
        if (rx_edge_new) {
            uint32_t lat = (DWT->CYCCNT - rx_rise_cyc) / 72u;   /* chu kỳ 72 MHz -> µs */
            if (lat > 0xFFFFu) lat = 0xFFFFu;
            if (lat > st.rx_lat_max_us) st.rx_lat_max_us = (uint16_t)lat;
            rx_edge_new = false;
        }
        break;
    case OP_TX_DATA:
        build(CMD_WR | R_TXDATA, 0, txq[txq_tail & (TXQ_SIZE - 1u)]);
        break;
    case OP_TX_START:
        build(CMD_WR | R_CTRL, 0, 0x01);                /* CTRL.start_tx */
        break;
    case OP_XFER:
        for (int i = 0; i < 7; i++) mosi[i] = xfer_mosi[i];
        break;
    }
    cur = op;
    spi_frame_start(mosi);
}

/* ===================================================================== */
/* Ngắt: tất cả ưu tiên 0. */
RAMFUNC void DMA1_Channel2_IRQHandler(void)
{
    uint32_t t0 = DWT->CYCCNT;
    dbg_frame_sum += t0 - dbg_t_cs; dbg_frame_n++;
    dbg_t_isr = t0;
    DMA1->IFCR = DMA_IFCR_CGIF2;
    DMA1_Channel2->CCR &= ~DMA_CCR_EN;
    DMA1_Channel3->CCR &= ~DMA_CCR_EN;
    while (SPI1->SR & SPI_SR_BSY) {}             /* SCLK đã về nghỉ (đo được: bỏ chờ không làm khung ngắn hơn) */
    GPIOA->BSRR = CS_PIN;                        /* CS = 1 */
    cs_up_cyc = DWT->CYCCNT;
    if (cs_up_cyc - t0 > dbg_bsy_max) dbg_bsy_max = cs_up_cyc - t0;
    busy = false;
    /* Chép kết quả ra trước: khung kế sẽ ghi đè miso. */
    done_t d = { cur, miso[5], miso[6] };
    if (d.op == OP_XFER)
        for (int i = 0; i < 7; i++) xfer_miso[i] = miso[i];
    poll_edges();                                /* cạnh irq trong khung phải thấy trước frame_state */
    frame_state(&d);
    engine_run();                                /* khung kế bắt đầu càng sớm càng tốt */
    frame_stats(&d, d.d5);
}

/* EXTI0 còn là ngắt "có việc mới" do vòng chính kích bằng NVIC_SetPendingIRQ.
 * Phải xoá cờ PR trước engine_run: khi SPI bận engine_run thoát ngay, cờ còn thì ngắt chạy lại mãi;
 * EXTI0/1 có số IRQ nhỏ hơn DMA1 kênh 2 nên cùng ưu tiên vẫn được chọn trước -> ngắt DMA không bao giờ chạy, treo. */
RAMFUNC void EXTI0_IRQHandler(void)     { poll_edges(); engine_run(); }
RAMFUNC void EXTI1_IRQHandler(void)     { poll_edges(); engine_run(); }
RAMFUNC void EXTI15_10_IRQHandler(void) { poll_edges(); engine_run(); }   /* đếm cạnh irq cả khi SPI bận */

/* ===================================================================== */
/* Một khung chờ bận, chỉ dùng lúc khởi động khi ngắt engine chưa bật. */
static void blocking_frame(uint8_t cmd, uint8_t d0)
{
    build(cmd, 0, d0);
    spi_frame_start(mosi);
    while (!(DMA1->ISR & DMA_ISR_TCIF2)) {}
    DMA1->IFCR = DMA_IFCR_CGIF2;
    DMA1_Channel2->CCR &= ~DMA_CCR_EN;
    DMA1_Channel3->CCR &= ~DMA_CCR_EN;
    while (SPI1->SR & SPI_SR_BSY) {}
    GPIOA->BSRR = CS_PIN;
    cs_up_cyc = DWT->CYCCNT;
    busy = false;
}

static void gpio_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_AFIOEN | RCC_APB2ENR_SPI1EN;
    GPIOA->BSRR = CS_PIN;                        /* CS = 1 trước khi thành ngõ ra */
    /* Mỗi chân 4 bit CNF:MODE. 0x3 = ra push-pull 50 MHz, 0xB = AF push-pull 50 MHz, 0x4 = vào thả nổi,
     * 0x8 = vào có kéo (ODR chọn lên/xuống). */
    GPIOA->CRL = (GPIOA->CRL & 0x0000FFFFu)
               | 0x3u << 16 | 0xBu << 20 | 0x4u << 24 | 0xBu << 28;   /* PA4 CS, PA5 SCK, PA6 MISO, PA7 MOSI */
    /* Chân trạng thái kéo xuống yếu: rút dây FPGA thì đọc 0, không có cạnh rác. */
    GPIOB->BRR = PIN_RX_DONE | PIN_TX_DONE | PIN_IRQ | PIN_PERR;
    GPIOB->CRL = (GPIOB->CRL & 0xFFFFFF00u) | 0x8u << 0 | 0x8u << 4;   /* PB0, PB1 */
    GPIOB->CRH = (GPIOB->CRH & 0xFFFF00FFu) | 0x8u << 8 | 0x8u << 12;  /* PB10, PB11 */
}

static void spi_dma_init(void)
{
    RCC->AHBENR |= RCC_AHBENR_DMA1EN;
    /* SPI1: master, mode 0, 8 bit, MSB trước, NSS phần mềm, chia 32 -> SCLK = 72 / 32 = 2,25 MHz. */
    SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_BR_2 | SPI_CR1_SSM | SPI_CR1_SSI;
    SPI1->CR2 = SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN;
    SPI1->CR1 |= SPI_CR1_SPE;                    /* SCK về mức nghỉ 0 trước khung đầu */
    /* Kênh 2 = SPI1_RX (ngoại vi -> bộ nhớ, ngắt khi xong), kênh 3 = SPI1_TX (bộ nhớ -> ngoại vi). */
    DMA1_Channel2->CPAR = (uint32_t)&SPI1->DR;
    DMA1_Channel2->CMAR = (uint32_t)miso;
    DMA1_Channel2->CCR  = DMA_CCR_MINC | DMA_CCR_TCIE | DMA_CCR_PL_1;
    DMA1_Channel3->CPAR = (uint32_t)&SPI1->DR;
    DMA1_Channel3->CMAR = (uint32_t)mosi;
    DMA1_Channel3->CCR  = DMA_CCR_MINC | DMA_CCR_DIR | DMA_CCR_PL_0;
}

static void timer_init(void)
{
    /* DWT CYCCNT cho các khoảng chờ ngắn ở mức ns. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    /* Đồng hồ µs: DWT 72 MHz tràn sau 59,6 s nên dùng TIM2 (1 MHz) nối TIM3 (đếm số lần TIM2 tràn). */
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN | RCC_APB1ENR_TIM3EN;
    TIM3->ARR  = 0xFFFFu;
    TIM3->SMCR = TIM_SMCR_TS_0 | TIM_SMCR_SMS;   /* TS = ITR1 (TIM2), SMS = 111: đếm theo xung TRGO */
    TIM3->CR1  = TIM_CR1_CEN;
    TIM2->PSC  = 71u;                            /* 72 MHz / 72 = 1 MHz */
    TIM2->ARR  = 0xFFFFu;
    TIM2->CR2  = TIM_CR2_MMS_1;                  /* TRGO = sự kiện tràn */
    TIM2->EGR  = TIM_EGR_UG;                     /* nạp PSC ngay */
    TIM2->CR1  = TIM_CR1_CEN;
    TIM3->CNT  = 0;                              /* bỏ xung TRGO do UG tạo ra */
}

static void exti_init(void)
{
    AFIO->EXTICR[0] = (AFIO->EXTICR[0] & ~0xFFu) | AFIO_EXTICR1_EXTI0_PB | AFIO_EXTICR1_EXTI1_PB;
    AFIO->EXTICR[2] = (AFIO->EXTICR[2] & ~0xF00u) | AFIO_EXTICR3_EXTI10_PB;
    EXTI->RTSR |= EXTI_RTSR_TR0 | EXTI_RTSR_TR1 | EXTI_RTSR_TR10;   /* cạnh lên */
    EXTI->PR    = EXTI_PR_PR0 | EXTI_PR_PR1 | EXTI_PR_PR10;
    EXTI->IMR  |= EXTI_IMR_MR0 | EXTI_IMR_MR1 | EXTI_IMR_MR10;
}

void eng_init(void)
{
    gpio_init();
    spi_dma_init();
    timer_init();
    exti_init();
    /* IER = err_ie: irq = 1 chỉ khi có lỗi RX (mục 3.3). Đọc CFG để có bản sao ban đầu. */
    blocking_frame(CMD_WR | R_IER, IER_ERR);
    if (miso[6] == 0) ier_copy = IER_ERR;
    blocking_frame(R_CFG, 0);
    if (miso[6] == 0) cfg_copy = miso[5] & 0x7Fu;
    /* Cùng ưu tiên 0 (nhóm 4 bit tranh quyền do HAL_Init đặt): không ngắt nào cắt ngang ngắt nào. */
    const IRQn_Type irqs[] = { EXTI0_IRQn, EXTI1_IRQn, EXTI15_10_IRQn, DMA1_Channel2_IRQn };
    for (unsigned i = 0; i < sizeof irqs / sizeof irqs[0]; i++) {
        NVIC_SetPriority(irqs[i], 0);
        NVIC_EnableIRQ(irqs[i]);
    }
    eng_kick();
}

/* ===================================================================== */
/* Phía vòng lặp chính. */
void eng_kick(void) { NVIC_SetPendingIRQ(EXTI0_IRQn); }

void    eng_set_mode(uint8_t flags) { mode = flags & (MODE_AUTO_RX | MODE_PC_RTS); eng_kick(); }
uint8_t eng_mode(void)              { return mode; }

uint16_t eng_txq_used(void) { return (uint16_t)(txq_head - txq_tail); }
uint16_t eng_txq_free(void) { return (uint16_t)(TXQ_SIZE - eng_txq_used()); }
bool     eng_tx_half(void)  { return tx_half; }

bool eng_txq_push(const uint8_t *p, uint16_t n)
{
    if (n > eng_txq_free()) return false;
    uint32_t h = txq_head;
    for (uint16_t i = 0; i < n; i++) txq[(h + i) & (TXQ_SIZE - 1u)] = p[i];
    __DMB();                                     /* dữ liệu nằm trong mảng trước khi engine thấy head mới */
    txq_head = h + n;
    eng_kick();
    return true;
}

/* tail thuộc engine nên đổi trong vùng tắt ngắt. tx_half giữ nguyên: CTRL vẫn được ghi nếu TXDATA đã ghi. */
void eng_txq_flush(void)
{
    uint32_t pm = __get_PRIMASK();
    __disable_irq();
    txq_tail = txq_head;
    __set_PRIMASK(pm);
}

uint16_t eng_rx_avail(void) { return (uint16_t)(rxr_head - rxr_tail); }

uint16_t eng_rx_read(uint8_t *dst, uint16_t max, uint32_t *first)
{
    uint32_t t = rxr_tail;
    uint16_t n = (uint16_t)(rxr_head - t);
    if (n > max) n = max;
    for (uint16_t i = 0; i < n; i++) dst[i] = rxr[(t + i) & (RXR_SIZE - 1u)];
    __DMB();                                     /* đọc xong rồi mới nhả ô cho engine ghi đè */
    rxr_tail = t + n;
    /* shortcut: chỉ số đếm theo byte vòng chính lấy; nếu rx_drop > 0 thì chỉ số lệch (phép đo đã không hợp lệ). */
    *first = rx_read_idx;
    rx_read_idx += n;
    return n;
}

bool eng_err_pop(eng_err_t *e)
{
    uint32_t t = errq_tail;
    if (t == errq_head) return false;
    *e = errq[t & (ERRQ_SIZE - 1u)];
    __DMB();
    errq_tail = t + 1u;
    return true;
}

bool eng_xfer_post(const uint8_t m[7])
{
    if (xfer_state != 0) return false;
    memcpy(xfer_mosi, m, 7);
    __DMB();
    xfer_state = 1;
    eng_kick();
    return true;
}

bool eng_xfer_done(uint8_t out[7])
{
    if (xfer_state != 2) return false;
    memcpy(out, xfer_miso, 7);
    __DMB();
    xfer_state = 0;
    return true;
}

void eng_stats(eng_stats_t *out)
{
    uint32_t pm = __get_PRIMASK();
    __disable_irq();                             /* chụp nhất quán, < 1 µs */
    *out = st;
    __set_PRIMASK(pm);
    out->now_us = eng_now_us();
}

void eng_stats_reset(void)
{
    uint32_t pm = __get_PRIMASK();
    __disable_irq();
    memset(&st, 0, sizeof st);
    rxr_tail = rxr_head;                         /* bỏ byte của lần đo cũ */
    rx_read_idx = 0;
    errq_tail = errq_head;
    __set_PRIMASK(pm);
}

uint8_t eng_pins(void)
{
    uint32_t idr = GPIOB->IDR;
    return (uint8_t)(((idr & PIN_RX_DONE) ? 1u : 0u) | ((idr & PIN_TX_DONE) ? 2u : 0u)
                   | ((idr & PIN_IRQ) ? 4u : 0u) | ((idr & PIN_PERR) ? 8u : 0u));
}
