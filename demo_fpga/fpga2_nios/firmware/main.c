#include "app.h"

/* Vòng lặp không chặn: mọi việc chia nhỏ trong app_step (xem app.c). */
int main(void)
{
    app_init();
    for (;;) app_step();
    return 0;
}
