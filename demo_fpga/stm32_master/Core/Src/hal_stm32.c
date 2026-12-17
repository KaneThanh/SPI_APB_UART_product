/* Lớp phần cứng trên Blue Pill (STM32F103C8T6) thay Nios V: cùng hal.h, nên app.c / uart_ip.c / display.c
 * dùng nguyên. Chân và ngoại vi do CubeMX cấu hình (stm32_master.ioc, MX_*_Init trong main.c); ở đây chỉ dùng.
 * "JTAG" trong tên hàm giữ theo hal.h; trên STM32 kênh PC là USB CDC (COM ảo). */
#include "../../../fpga2_nios/firmware/hal.h"
#include "main.h"
#include "usbd_cdc_if.h"

/* HAL_GetTick đã là ms (SysTick 1 kHz do HAL_Init đặt), không cần tính gì thêm. */
uint32_t hal_ms(void) { return HAL_GetTick(); }

/* DWT CYCCNT: bộ đếm chu kỳ lõi 72 MHz, 32 bit, trừ 2 lần đọc vẫn đúng khi tràn.
 * Mặc định tắt sau reset nên bật ở lần gọi đầu (hal.h không có hàm init). */
uint32_t hal_cycles(void)
{
    if (!(DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk)) {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CYCCNT = 0;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
    return DWT->CYCCNT;
}

/* Có phép chia: app.c chỉ gọi lúc in dòng ST. SystemCoreClock = 72 MHz -> chia 72. */
uint32_t hal_cycles_to_us(uint32_t c) { return c / (SystemCoreClock / 1000000u); }

/* Chờ cờ trạng thái SPI1. Khung chỉ 25 µs và CPU không có việc khác, nên chờ bận là đủ. */
static void spi_wait(uint32_t flag) { while (!(SPI1->SR & flag)) {} }

/* 1 khung 56 bit = 7 byte, cs_n thấp suốt khung. Ghi thanh ghi trực tiếp (không HAL_SPI_TransmitReceive)
 * để nạp byte kế ngay khi TXE = 1: SCLK chạy liền 56 xung, không hở giữa các byte.
 * Tắt ngắt cả khung: ngắt USB chen vào giữa có thể làm trễ đọc DR -> OVR, mất byte nhận.
 * 25 µs trễ ngắt không ảnh hưởng USB. SPE đã bật trong MX_SPI1_Init (USER CODE SPI1_Init 2). */
void hal_spi_xfer7(const uint8_t tx[7], uint8_t rx[7])
{
    uint32_t primask = __get_PRIMASK();           /* giữ trạng thái ngắt cũ, phòng khi gọi lúc đã tắt ngắt */
    __disable_irq();
    (void)SPI1->DR; (void)SPI1->SR;               /* bỏ byte cũ / xoá OVR nếu còn sót */
    IP_CS_N_GPIO_Port->BSRR = (uint32_t)IP_CS_N_Pin << 16;   /* cs_n = 0 */
    SPI1->DR = tx[0];
    for (int i = 0; i < 7; i++) {
        if (i < 6) { spi_wait(SPI_SR_TXE); SPI1->DR = tx[i + 1]; }   /* nạp trước 1 byte */
        spi_wait(SPI_SR_RXNE);
        rx[i] = (uint8_t)SPI1->DR;
    }
    while (SPI1->SR & SPI_SR_BSY) {}              /* chờ bit cuối ra hết rồi mới thả cs_n */
    IP_CS_N_GPIO_Port->BSRR = IP_CS_N_Pin;        /* cs_n = 1: hết khung */
    /* IP đồng bộ cs_n qua 2 FF ở pclk 25 MHz: cần cs_n cao >= 2 pclk (80 ns) mới thấy hết khung.
     * Khung kế có thể kéo cs_n xuống ngay sau khi hàm trả về, nên tự giữ: đọc IDR buộc lệnh ghi BSRR
     * đã ra tới chân, rồi 8 NOP (~110 ns ở 72 MHz) cộng phần ra khỏi hàm. */
    (void)IP_CS_N_GPIO_Port->IDR;
    __NOP(); __NOP(); __NOP(); __NOP(); __NOP(); __NOP(); __NOP(); __NOP();
    __set_PRIMASK(primask);
}

/* Đọc GPIOB một lần rồi xếp lại bit theo hal.h: PB0 tx_done, PB1 rx_done, PB10 parity_err, PB11 irq. */
uint32_t hal_gpio_in(void)
{
    uint32_t idr = GPIOB->IDR;
    return (idr & 0x3u) | ((idr >> 8) & 0xCu);   /* PB10, PB11 -> bit 2, 3 */
}

/* Blue Pill không có SW, KEY, LED, HEX như DE2-115: đọc trả 0 (không HOLD, không nhấn), ghi bỏ qua. */
uint32_t hal_sw(void)  { return 0; }
uint32_t hal_key(void) { return 0; }
void hal_ledr(uint32_t v) { (void)v; }
void hal_ledg(uint32_t v) { (void)v; }
void hal_hex(const uint8_t seg[8]) { (void)seg; }

/* ---------- Kênh PC: USB CDC ---------- */

/* 1 byte PC gửi (vòng đệm RX trong usbd_cdc_if.c, ISR USB ghi), -1 nếu rỗng. */
int hal_jtag_getc(void) { return CDC_GetChar(); }

/* Gom chữ thành dòng rồi gửi một lần: mỗi CDC_Transmit_FS là 1 gói USB, gửi từng ký tự thì quá chậm.
 * Không chờ: USB còn bận gói trước thì bỏ ký tự vừa thêm và trả 0, app.c giữ chữ và thử lại sau. */
#define LINE_MAX 128u
static uint8_t line_buf[LINE_MAX];
static uint16_t line_len;

int hal_jtag_try_putc(char c)
{
    line_buf[line_len++] = (uint8_t)c;
    if (c != '\n' && line_len < LINE_MAX) return 1;            /* chưa hết dòng, chưa đầy: chỉ gom */
    if (!CDC_TrySend(line_buf, line_len)) { line_len--; return 0; }  /* bận: thử lại sau */
    line_len = 0;
    return 1;
}
