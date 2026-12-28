/**
 * @brief OLED驱动文件喵
 */

#include "oled.h"
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_i2c.h"
#include "string.h"
#include <stdint.h>

extern I2C_HandleTypeDef hi2c1;

/* 常见 SSD1306 模块地址：0x78(0x3C<<1) 或 0x7A(0x3D<<1)，上电探测后使用实际地址 */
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

// 定义当前字模库支持的字符喵
static const char OLED_FontChars[] = "0123456789TEMP:.- C+?";

/*简易版字符库喵*/
static const uint8_t OLED_Font[] =  //使用const型，放在flash里面，不消耗ram
{
    0x3E, 0x51, 0x49, 0x45, 0x3E,  // 0
    0x00, 0x42, 0x7F, 0x40, 0x00,  // 1
    0x42, 0x61, 0x51, 0x49, 0x46,  // 2
    0x21, 0x41, 0x45, 0x4B, 0x31,  // 3
    0x18, 0x14, 0x12, 0x7F, 0x10,  // 4
    0x27, 0x45, 0x45, 0x45, 0x39,  // 5
    0x3C, 0x4A, 0x49, 0x49, 0x30,  // 6
    0x01, 0x71, 0x09, 0x05, 0x03,  // 7
    0x36, 0x49, 0x49, 0x49, 0x36,  // 8
    0x06, 0x49, 0x49, 0x29, 0x1E,  // 9

    0x01, 0x01, 0x7F, 0x01, 0x01,  // T
    0x7F, 0x49, 0x49, 0x49, 0x41,  // E
    0x7F, 0x02, 0x0C, 0x02, 0x7F,  // M
    0x7F, 0x09, 0x09, 0x09, 0x06,  // P

    0x00, 0x36, 0x36, 0x00, 0x00,  // :
    0x00, 0x60, 0x60, 0x00, 0x00,  // .
    0x08, 0x08, 0x08, 0x08, 0x08,  // -
    0x00, 0x00, 0x00, 0x00, 0x00,  // 空格
    0x3E, 0x41, 0x41, 0x41, 0x22,  // C
    0x08, 0x08, 0x3E, 0x08, 0x08,  // +
    0x02, 0x01, 0x51, 0x09, 0x06   // ?
};

/**
 * @brief 这个函数用来在OLED特定位置显示字符喵
 */

HAL_StatusTypeDef OLED_display_char(uint8_t x /*字符列坐标*/, uint8_t page, char ch)
{
    //字符的起始位置不可以超过122喵
    if (x > OLED_WIDTH - 6U || page >= OLED_PAGE)
    {
        return HAL_ERROR;
    }
    
    uint8_t index = 0;  //字符编号喵

    //遍历查找目标字符喵
    while (OLED_FontChars[index] != '\0')
    {
        if (OLED_FontChars[index] == ch)
        {
            break;
        }
        index ++;
    }

    if (OLED_FontChars[index] == '\0')
    {
        return HAL_ERROR;   //字库里没有这个字符喵
    }
    
    uint8_t display_buffer[6] = {0};
    
    for (uint8_t i = 0; i < 5; i++)
    {
        display_buffer[i] = OLED_Font[index * 5 + i];
    }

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