#ifndef __MCP2515_H_
#define __MCP2515_H_

#include "stm32f1xx_hal.h"

/* 片选引脚：SPI1 与 W25Q64 共用 SCK/MISO/MOSI，CS 独立（PA4） */
#define MCP2515_CS_PORT GPIOA
#define MCP2515_CS_PIN  GPIO_PIN_4

/* 初始化 MCP2515（配置片选、复位、250kbps@8MHz、正常模式） */
HAL_StatusTypeDef MCP2515_init(SPI_HandleTypeDef *hspi);

/* 发送标准帧（stdid 为 11 位 ID，length 0~8） */
HAL_StatusTypeDef MCP2515_send(SPI_HandleTypeDef *hspi, uint16_t stdid, const uint8_t *data, uint8_t length);

/* 接收一帧：无数据返回 HAL_BUSY；收到后 stdid/data/length 输出 */
HAL_StatusTypeDef MCP2515_receive(SPI_HandleTypeDef *hspi, uint16_t *stdid, uint8_t *data, uint8_t *length);

/* 读单个寄存器（调试用） */
HAL_StatusTypeDef MCP2515_read_register(SPI_HandleTypeDef *hspi, uint8_t reg, uint8_t *value);

#endif
