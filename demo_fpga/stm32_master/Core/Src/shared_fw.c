/* Firmware chung với Nios (fpga2_nios/firmware), dịch nguyên văn không chép file.
 * Dùng #include thay thư mục liên kết của Eclipse: không phải sửa .cproject, build headless chạy ngay,
 * và loại hal_niosv.c / test / sim là tự nhiên (chỉ include 3 file cần).
 * GCC tìm "hal.h", "uart_ip.h"... cạnh chính file được include, nên không cần thêm đường dẫn include. */
#include "../../../fpga2_nios/firmware/display.c"
#include "../../../fpga2_nios/firmware/uart_ip.c"
#include "../../../fpga2_nios/firmware/app.c"
