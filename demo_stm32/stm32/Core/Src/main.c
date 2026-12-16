/* Demo STM32: SPI master của IP tt_um_hust_apb_uart và cầu USB CDC với app PC.
 * HAL chỉ dùng để khởi động clock và USB; SPI, DMA, EXTI, timer do engine.c ghi thẳng thanh ghi.
 * Không sinh lại code bằng CubeMX: file này viết tay. */
#include "main.h"
#include "usb_device.h"
#include "engine.h"

static void SystemClock_Config(void);

/* Blue Pill có điện trở kéo lên D+ (PA12) hàn cố định: reset MCU (nút reset, nạp qua ST-Link) mà không rút cáp
 * thì PC không biết thiết bị vừa khởi động lại, không reset bus, USB "not functioning".
 * Kéo D+ xuống 10 ms để PC thấy như vừa rút cáp, rồi trả chân cho khối USB. */
static void usb_force_reenumerate(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIOA->BRR = 1u << 12;                                       /* PA12 = 0 */
    GPIOA->CRH = (GPIOA->CRH & ~(0xFu << 16)) | (0x2u << 16);    /* ra push-pull 2 MHz */
    HAL_Delay(10);
    GPIOA->CRH = (GPIOA->CRH & ~(0xFu << 16)) | (0x4u << 16);    /* về vào thả nổi; khối USB tự lái chân */
}

int main(void)
{
    HAL_Init();                   /* SysTick 1 ms, nhóm ưu tiên 4 bit tranh quyền */
    SystemClock_Config();
    usb_force_reenumerate();
    MX_USB_DEVICE_Init();         /* USB ở ưu tiên 2 (usbd_conf.c) */
    eng_init();                   /* ghi IER = 0x04, bật ngắt engine (ưu tiên 0) */
    app_loop();
}

/* HSE 8 MHz x 9 = 72 MHz; USB 48 MHz = PLL / 1,5; APB1 36 MHz (timer 72 MHz), APB2 72 MHz. */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};
    RCC_PeriphCLKInitTypeDef per = {0};

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    osc.HSIState = RCC_HSI_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLMUL = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) Error_Handler();

    per.PeriphClockSelection = RCC_PERIPHCLK_USB;
    per.UsbClockSelection = RCC_USBCLKSOURCE_PLL_DIV1_5;
    if (HAL_RCCEx_PeriphCLKConfig(&per) != HAL_OK) Error_Handler();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}
