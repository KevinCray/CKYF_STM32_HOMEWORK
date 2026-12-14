#include "lm75a.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_i2c.h"

/**
 * @brief 这个函数用来采集环境温度喵
 * 温度数据用指针输出喵
 */
HAL_StatusTypeDef LM75A_read_temperature(I2C_HandleTypeDef *hi2c, int16_t *temperature)
{
    uint8_t rx_buffer[2] = {0}; //从寄存器中读取温度数据帧喵
    uint16_t raw_data = 0;  //原始16位温度数据喵
    uint16_t temperature_raw = 0; //去除无效位的数据喵

    if (hi2c == NULL || temperature == NULL)
    {
        return HAL_ERROR;
    }
    
    //读取温度寄存器喵
    HAL_StatusTypeDef read_status = HAL_I2C_Mem_Read(
        hi2c,
        LM75A_ADDRESS,
        LM75A_TEMP_REG,
        I2C_MEMADD_SIZE_8BIT, //寄存器地址是8bit喵
        rx_buffer,
        2,  //单位是字节喵
        LM75A_TIMEOUT
    );

    if (read_status == HAL_ERROR)
    {
        return HAL_ERROR;
    }
    
    //把两个字节的数据拼接成rawdata喵
    raw_data = (uint16_t)rx_buffer[0] << 8 | rx_buffer[1];
    temperature_raw = raw_data>>5;  //去除无效位

    if ((temperature_raw & 0x0400) != 0)  
    {
        temperature_raw -= 0x0800; //检测为负数，减掉2048喵
    }

    int32_t temp_scaled = (int32_t)temperature_raw*125; //分辨率是.125喵
    temp_scaled /= 10;
    *temperature = (int16_t) temp_scaled;   //写入转换完成的温度数值喵

    return HAL_OK;
}
