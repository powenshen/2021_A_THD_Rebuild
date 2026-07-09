#ifndef THD_APP_H
#define THD_APP_H

#include <stdint.h>

void thd_app_init(void);
void thd_app_run(void);
void thd_app_on_capture_complete(void);
void thd_app_on_uart_rx(uint8_t byte);

#endif

