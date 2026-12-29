/**
 * @brief OLED驱动文件喵
 */

#include "oled.h"
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_i2c.h"
#include "string.h"
#include <stdint.h>
#include "font.h"

extern I2C_HandleTypeDef hi2c1;

#define OLED_ADDRESS_ALT 0x7AU
static uint16_t oled_i2c_addr = OLED_ADDRESS;

/**
 * @brief 这个函数用来向oled发送指令喵
 */
HAL_StatusTypeDef OLED_write_command(uint8_t command)
{
    uint8_t txbuffer[2];

    txbuffer[0] = 0x00;
    txbuffer[1] = command;

    return HAL_I2C_Master_Transmit(
        &hi2c1,
        oled_i2c_addr,
        txbuffer,
        2,
        100
    );
}

/**
 * @这个函数用来发送显示数据喵   最多发送128字节（一页）喵
 */
HAL_StatusTypeDef OLED_write_data(const uint8_t *data, uint8_t length)
{
    if (data == NULL || length == 0 || length > 128)
    {
        return HAL_ERROR;
    }
    
    uint8_t txbuffer[129];

    txbuffer[0] = 0x40; //显示控制字节喵
    memcpy(&txbuffer[1]/*开始放数据的位置*/ ,data, length);

    return HAL_I2C_Master_Transmit(&hi2c1, oled_i2c_addr, txbuffer, length+1, 100);
}

/**
 * @brief 设置oled显示位置喵 0xb0-0xb7 设置页数 + 高四位 + 低四位，先发页，再发位
 */
HAL_StatusTypeDef OLED_set_cursor(uint8_t page/*页数*/, uint8_t column/*列号*/)
{
    if (page >= OLED_PAGE || column >= OLED_WIDTH)
    {
        return HAL_ERROR;
    }
    
    uint8_t txbuffer[4];
    txbuffer[0] = 0x00;
    txbuffer[1] = 0xB0 | page;  //把页号转换成b0-b7喵
    txbuffer[2] = 0x0F & column;     //取列号的低四位先发
    txbuffer[3] = 0x10 | (column >> 4); //取高四位，注意有格式 0001 xxxx喵

    return HAL_I2C_Master_Transmit(&hi2c1, oled_i2c_addr, txbuffer, 4, 100);
}

/**
 * @brief OLED清屏函数喵
 */
HAL_StatusTypeDef OLED_clean(void)
{
    uint8_t cleandata[OLED_WIDTH] = {0};

    for (uint8_t page = 0; page < OLED_PAGE; page++)
    {
        if (OLED_set_cursor(page,0) != HAL_OK)
        {
            return HAL_ERROR;
        }
        
        if (OLED_write_data(cleandata, 128) != HAL_OK)
        {
            return HAL_ERROR;
        }
    }  
    return HAL_OK;
}

/**
 * @brief OLED初始化函数
 */
HAL_StatusTypeDef OLED_init(void)
{
    HAL_Delay(20);  //等待上电后稳定喵

    if (HAL_I2C_IsDeviceReady(&hi2c1, OLED_ADDRESS, 3, 100) == HAL_OK)
    {
        oled_i2c_addr = OLED_ADDRESS;
    }
    else if (HAL_I2C_IsDeviceReady(&hi2c1, OLED_ADDRESS_ALT, 3, 100) == HAL_OK)
    {
        oled_i2c_addr = OLED_ADDRESS_ALT;
    }
    else
    {
        return HAL_ERROR;
    }
    
    uint8_t initCommand[] = /*这里是OLED指令数组喵（对不起这段是例程搬下来的喵）*/
    {
        0x00,

        0xAE,        // 关闭显示

        0xD5, 0x80,  // 设置显示时钟

        0xA8, 0x3F,  // 设置64行复用比

        0xD3, 0x00,  // 设置显示偏移量为0

        0x40,        // 设置显示起始行为0

        0x8D, 0x14,  // 开启内部电荷泵

        0x20, 0x02,  // 使用页寻址模式

        0xA1,        // 设置SEG映射方向

        0xC8,        // 设置COM扫描方向

        0xDA, 0x12,  // 设置COM引脚配置

        0x81, 0x7F,  // 设置屏幕对比度

        0xD9, 0xF1,  // 设置预充电周期

        0xDB, 0x20,  // 设置VCOMH电压等级

        0xA4,        // 显示GDDRAM中的实际内容

        0xA6,        // 正常显示，不反色

        0x2E,        // 禁止屏幕滚动

        0xAF         // 开启显示
    };

    if (HAL_I2C_Master_Transmit(&hi2c1, oled_i2c_addr, initCommand, sizeof(initCommand), 100) != HAL_OK)
    {
        return HAL_ERROR;
    }
    
    if (OLED_clean() != HAL_OK)
    {
        return HAL_ERROR;
    }

    return  HAL_OK;
}


/**
 * @brief 这个函数用来在OLED特定位置显示字符喵
 */

HAL_StatusTypeDef OLED_display_char(uint8_t x /*字符列坐标*/, uint8_t page, char ch)
{   
    const uint8_t *glyph; 
    uint8_t code = (uint8_t)ch;

    //字符的起始位置不可以超过122喵
    if (x > OLED_WIDTH - 6U || page >= OLED_PAGE)
    {
        return HAL_ERROR;
    }

    /* 字库按可打印 ASCII 顺序排列；非法字节改用 '?'，避免越界读取字库。 */
    if (code < FONT5X7_FIRST_CHAR || code > FONT5X7_LAST_CHAR)
    {
        code = (uint8_t)'?';
    }

    //查找目标字符喵
    glyph = (Font5x7[code - FONT5X7_FIRST_CHAR]);
    
    uint8_t display_buffer[6] = {0};
    
    memcpy(display_buffer, glyph, FONT5X7_WIDTH);

    if (OLED_set_cursor(page, x) != HAL_OK)
    {
        return HAL_ERROR;
    }
    
    return OLED_write_data(display_buffer, 6);
}

/**
 * @brief 这个函数用来在oled上显示字符串喵
 */

HAL_StatusTypeDef OLED_show_string(uint8_t x, uint8_t page, const char * str)
{
    if (str == NULL || page >= OLED_PAGE)  //检查字符串指针是否合法喵
    {
        return HAL_ERROR;
    }
    
    uint32_t column = x;    //防止溢出喵

    while (*str != '\0')    //遍历字符串喵
    {
        if (column + 6 > OLED_WIDTH)
        {
            return HAL_ERROR;
        }
        
        if (OLED_display_char((uint8_t)column, page, *str))
        {
            return HAL_ERROR;
        }
        
        column += 6;
        str++;
    }
    
    return HAL_OK;
}
