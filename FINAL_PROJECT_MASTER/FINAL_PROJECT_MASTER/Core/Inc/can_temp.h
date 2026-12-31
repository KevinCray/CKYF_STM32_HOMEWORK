/**
 * @brief 上下位板之间传温度用的 CAN 协议喵
 */
#ifndef __CAN_TEMP_H__
#define __CAN_TEMP_H__

#include "stm32f1xx_hal.h"

/* 温度数据使用的标准帧 ID 喵 */
#define CAN_TEMP_ID        0x123
/* 上位板请求下位板测一次温度时发送的单字节命令喵 */
#define CAN_TEMP_CMD_READ  0x01
/* 初始化 MCP2515 CAN 模块喵 */
HAL_StatusTypeDef CAN_TEMP_init(SPI_HandleTypeDef *hspi);
HAL_StatusTypeDef CAN_TEMP_set(SPI_HandleTypeDef *hspi, int16_t temperaturex100);
HAL_StatusTypeDef CAN_TEMP_receive(SPI_HandleTypeDef *hspi, int16_t *temperaturex100);
/* 上位板发送一字节 [0x01] 测温请求，只发不等待应答喵 */
HAL_StatusTypeDef CAN_TEMP_request(SPI_HandleTypeDef *hspi);

#endif
