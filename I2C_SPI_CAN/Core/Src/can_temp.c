#include "can_temp.h"
#include "mcp2515.h"
#include "stm32f1xx_hal_spi.h"

/**
 * @brief 初始化 MCP2515 CAN 模块喵
 */
HAL_StatusTypeDef CAN_TEMP_init(SPI_HandleTypeDef *hspi)
{
    if (hspi == NULL)
    {
        return HAL_ERROR;
    }

    return MCP2515_init(hspi);
}

/**
 * @brief 发送温度数据，两个字节，先高后低，标准帧 ID=CAN_TEMP_ID
 */
HAL_StatusTypeDef CAN_TEMP_set(SPI_HandleTypeDef *hspi, int16_t temperaturex100)
{
    uint8_t send_buffer[2];
    uint16_t raw_temperature_data = (uint16_t)temperaturex100;

    send_buffer[0] = (uint8_t)(raw_temperature_data >> 8);
    send_buffer[1] = (uint8_t)(raw_temperature_data & 0xFFU);

    return MCP2515_send(hspi, CAN_TEMP_ID, send_buffer, 2U);
}

/**
 * @brief 接收温度数据喵
 */
HAL_StatusTypeDef CAN_TEMP_receive(SPI_HandleTypeDef *hspi, int16_t *temperaturex100)
{
    uint8_t rxbuffer[8];
    uint8_t length = 0U;
    uint16_t stdid = 0U;
    uint16_t rawtempdata;
    int32_t signed_temp;
    HAL_StatusTypeDef status;

    if (temperaturex100 == NULL)
    {
        return HAL_ERROR;
    }

    status = MCP2515_receive(hspi, &stdid, rxbuffer, &length);
    if (status != HAL_OK)
    {
        return status;
    }

    if (stdid != CAN_TEMP_ID || length != 2U)
    {
        return HAL_ERROR;
    }

    rawtempdata = ((uint16_t)rxbuffer[0] << 8) | ((uint16_t)rxbuffer[1]);
    if ((rawtempdata & 0x8000U) != 0U)
    {
        signed_temp = (int32_t)rawtempdata - 65536;
    }
    else
    {
        signed_temp = rawtempdata;
    }

    *temperaturex100 = (int16_t)signed_temp;
    return HAL_OK;
}
