#ifndef __CAN_TEMP_H__
#define __CAN_TEMP_H__

#include "stm32f1xx_hal.h"

#define CAN_TEMP_ID 0x123

/* MCP2515 方案：通过 SPI1 收发温度数据 */
HAL_StatusTypeDef CAN_TEMP_init(SPI_HandleTypeDef *hspi);
HAL_StatusTypeDef CAN_TEMP_set(SPI_HandleTypeDef *hspi, int16_t temperaturex100);
HAL_StatusTypeDef CAN_TEMP_receive(SPI_HandleTypeDef *hspi, int16_t *temperaturex100);

#endif
