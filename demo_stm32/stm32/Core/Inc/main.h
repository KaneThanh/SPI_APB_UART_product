/* Demo STM32: dùng chung cho main.c và code USB do CubeMX sinh (usbd_conf.c include main.h). */
#ifndef __MAIN_H
#define __MAIN_H
#include "stm32f1xx_hal.h"

void Error_Handler(void);
void app_loop(void);          /* app.c: vòng lặp chính, không trả về */

#endif
