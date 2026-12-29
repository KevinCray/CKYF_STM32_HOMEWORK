/**
 * @brief 这个是字库头文件喵
 */

#ifndef _FONT_H_
#define _FONT_H_

#include "stm32f1xx_hal.h"

#define FONT5X7_FIRST_CHAR 0x20U
#define FONT5X7_LAST_CHAR  0x7EU
#define FONT5X7_WIDTH      5U
#define FONT5X7_HEIGHT     7U
#define FONT5X7_COUNT      (FONT5X7_LAST_CHAR - FONT5X7_FIRST_CHAR + 1U)

extern const uint8_t Font5x7[FONT5X7_COUNT][FONT5X7_WIDTH];

#endif