#ifndef __UART_PROTOCOL_H__
#define __UART_PROTOCOL_H__

#include "stm32f1xx_hal.h"

#define UART_FRAME_LENGTH 3
#define UART_FRAME_HEADER 0x05U
#define UART_MAX_ANGLE 180

uint8_t UART_PROTOCOL_inputbyte(uint8_t rx_byte, uint8_t *angle);

#endif