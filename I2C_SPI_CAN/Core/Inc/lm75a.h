#ifndef __LM75A_H_
#define __LM75A_H_

#include "stm32f1xx_hal.h"

#define LM75A_ADDRESS (0x48 << 1)   /*lm75a的地址喵*/
#define LM75A_TEMP_REG 0x00
#define LM75A_TIMEOUT 100

HAL_StatusTypeDef LM75A_read_temperature(I2C_HandleTypeDef *hi2c, int16_t *temperature);

#endif