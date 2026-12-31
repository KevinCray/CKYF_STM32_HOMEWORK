/**
 * @brief 上位板温度 CAN 协议喵
 */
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
 * @brief 发送温度数据喵
 */
HAL_StatusTypeDef CAN_TEMP_set(SPI_HandleTypeDef *hspi, int16_t temperaturex100)
{
    uint8_t send_buffer[2];
    uint16_t raw_temperature_data = (uint16_t)temperaturex100;

    //高字节放前面，低字节放后面，旧作业就是这么发的喵
    send_buffer[0] = (uint8_t)(raw_temperature_data >> 8);
    send_buffer[1] = (uint8_t)(raw_temperature_data & 0xFF);

    return MCP2515_send(hspi, CAN_TEMP_ID, send_buffer, 2);
}

/**
 * @brief 接收下位板返回的温度喵
 */
HAL_StatusTypeDef CAN_TEMP_receive(SPI_HandleTypeDef *hspi, int16_t *temperaturex100)
{
    uint8_t rxbuffer[8];
    uint8_t length = 0;
    uint16_t stdid = 0;
    uint16_t rawtempdata;
    int32_t signed_temp;
    HAL_StatusTypeDef status;

    if (temperaturex100 == NULL)
    {
        return HAL_ERROR;
    }

    //先从 MCP2515 收一帧，没帧的时候会返回 HAL_BUSY 喵
    status = MCP2515_receive(hspi, &stdid, rxbuffer, &length);
    if (status != HAL_OK)
    {
        return status;
    }

    //只接受温度 ID，而且必须正好有两个温度字节喵
    if (stdid != CAN_TEMP_ID || length != 2)
    {
        return HAL_ERROR;
    }

    //rxbuffer[0] 是高字节，rxbuffer[1] 是低字节喵
    rawtempdata = ((uint16_t)rxbuffer[0] << 8) | rxbuffer[1];

    //最高位是 1 就是负数，减掉 65536 把补码还原成有符号数喵
    if ((rawtempdata & 0x8000) != 0)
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

/**
 * @brief 上位板请求下位板测一次温度喵
 */
HAL_StatusTypeDef CAN_TEMP_request(SPI_HandleTypeDef *hspi)
{
    uint8_t request = CAN_TEMP_CMD_READ;

    return MCP2515_send(hspi, CAN_TEMP_ID, &request, 1);
}
