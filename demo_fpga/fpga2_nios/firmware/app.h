/* Chương trình chính: không chặn, gọi app_init một lần rồi app_step mãi mãi (main.c).
 * Mỗi app_step làm một ít việc rồi trả về, để JTAG, echo, phím, hiển thị không chờ nhau. */
#ifndef APP_H
#define APP_H

void app_init(void);
void app_step(void);

#endif
