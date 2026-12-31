/**
 * @brief 下位板 MCP2515 CAN 模块的驱动接口喵
 */
#ifndef __MCP2515_H_
#define __MCP2515_H_

#include "stm32f1xx_hal.h"

/* 片选引脚：SPI1 的 SCK/MISO/MOSI 用 PA5/PA6/PA7，片选用 PA4 喵 */
#define MCP2515_CS_PORT GPIOA
#define MCP2515_CS_PIN  GPIO_PIN_4

/* 初始化 MCP2515，片选 PA4，8MHz 晶振下配置成 250kbps、普通模式喵 */
HAL_StatusTypeDef MCP2515_init(SPI_HandleTypeDef *hspi);

/* 发一个标准帧，stdid 是 11 位 ID，length 范围是 0~8 喵 */
HAL_StatusTypeDef MCP2515_send(SPI_HandleTypeDef *hspi, uint16_t stdid, const uint8_t *data, uint8_t length);

/* 收一帧，没有数据返回 HAL_BUSY，收到了就把 ID、数据和长度输出喵 */
HAL_StatusTypeDef MCP2515_receive(SPI_HandleTypeDef *hspi, uint16_t *stdid, uint8_t *data, uint8_t *length);

/* 读一个寄存器，主要拿来调试或者看 CANSTAT/CANCTRL 喵 */
HAL_StatusTypeDef MCP2515_read_register(SPI_HandleTypeDef *hspi, uint8_t reg, uint8_t *value);

#endif
