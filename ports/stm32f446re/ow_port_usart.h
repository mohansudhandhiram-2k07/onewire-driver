#ifndef OW_PORT_USART_H
#define OW_PORT_USART_H

#include <stdint.h>
#include <stdbool.h>

void    OW_USART_Init(void);
bool    OW_USART_Reset(void);
void    OW_USART_WriteBit(uint8_t bit);
uint8_t OW_USART_ReadBit(void);
void    OW_USART_WriteByte(uint8_t byte);
uint8_t OW_USART_ReadByte(void);

#endif /* OW_PORT_USART_H */
