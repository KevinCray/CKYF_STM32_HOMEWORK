#ifndef __TEMP_LOG_H__
#define __TEMP_LOG_H__

#include "stm32f1xx_hal.h"

HAL_StatusTypeDef TEMPLOG_format(SPI_HandleTypeDef *hspi);
uint16_t TEMPLOG_getcount(void);
HAL_StatusTypeDef TEMPLOG_read(SPI_HandleTypeDef *hspi, uint16_t data_index, int16_t *read_temperature/*存温度的地方喵*/);
HAL_StatusTypeDef TEMPLOG_save(SPI_HandleTypeDef *hspi, int16_t temperaturex100);
HAL_StatusTypeDef TEMPLOG_init(SPI_HandleTypeDef *hspi);
static uint8_t TEMPLOG_isvalid(uint8_t *data);
static uint8_t TEMPLOG_isempty(uint8_t *data);

#endif