#ifndef OW_PORT_STM32_H
#define OW_PORT_STM32_H

#include "ow_core.h"

void system_clock_180mhz_init(void);
void usart2_init_115200(void);
void usart2_print(const char *s);
void delay_ms(uint32_t ms);

const ow_bus_t *OW_Port_STM32_Init(void);

#endif /* OW_PORT_STM32_H */
