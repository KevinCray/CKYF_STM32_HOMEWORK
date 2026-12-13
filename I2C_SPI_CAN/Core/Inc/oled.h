/**
 *  @brief 这是i2c oled 模块的驱动喵
 */

#ifndef __OLED_H
#define __OLED_H

#include "stm32f1xx_hal.h"

#define OLED_WIDTH 128U
#define OLED_HEIGHT 64U //屏幕宽度和高度喵
#define OLED_PAGE   8U  //OLED每页包含8个像素喵
#define OLED_ADDRESS 0x78U

HAL_StatusTypeDef OLED_show_string(uint8_t x, uint8_t page, const char * str);
HAL_StatusTypeDef OLED_display_char(uint8_t x /*字符列坐标*/, uint8_t page, char ch);
HAL_StatusTypeDef OLED_init(void);
HAL_StatusTypeDef OLED_clean(void);
HAL_StatusTypeDef OLED_set_cursor(uint8_t page/*页数*/, uint8_t column/*列号*/);
HAL_StatusTypeDef OLED_write_data(const uint8_t *data, uint8_t length);
HAL_StatusTypeDef OLED_write_command(uint8_t command);

#endif