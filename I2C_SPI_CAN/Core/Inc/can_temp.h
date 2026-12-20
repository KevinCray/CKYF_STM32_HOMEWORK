#ifndef __CAN_TEMP_H__
#define __CAN_TEMP_H__

#include "stm32f1xx_hal.h"

#define CAN_TEMP_ID 0x123

HAL_StatusTypeDef CAN_TEMP_init(CAN_HandleTypeDef *hcan);
HAL_StatusTypeDef CAN_TEMP_set(CAN_HandleTypeDef *hcan, int16_t temperaturex100);
HAL_StatusTypeDef CAN_TEMP_receive(CAN_HandleTypeDef *hcan, int16_t *temperaturex100);

#endif