#ifndef __W25Q64_H_
#define __W25Q64_H_

#include "stm32f1xx_hal.h"

/*定义片选引脚喵*/
#define W25Q64_CS_PORT GPIOB
#define W25Q64_CS_PIN  GPIO_PIN_0

HAL_StatusTypeDef W25Q64_read_status(SPI_HandleTypeDef *hspi, uint8_t *status);
HAL_StatusTypeDef W25Q64_write_enable(SPI_HandleTypeDef *hspi);
static HAL_StatusTypeDef W25Q64_wait_busy(SPI_HandleTypeDef *hspi, uint32_t timeout);
HAL_StatusTypeDef W25Q64_erase_sector(SPI_HandleTypeDef *hspi, uint32_t address);
HAL_StatusTypeDef W25Q64_page_write(SPI_HandleTypeDef *hspi, uint32_t write_address, uint8_t * data, uint16_t data_length);
HAL_StatusTypeDef W25Q64_read_data(SPI_HandleTypeDef *hspi, uint32_t address, uint8_t *data, uint16_t data_length);


#endif