/**
 * 控制任务驱动头文件喵
 */
#ifndef __CONTROL_H__
#define __CONTROL_H__

#include "cmsis_os2.h"
#include "stm32f1xx_hal.h"
#include <stdint.h>

/*枚举工作模式喵*/
typedef enum {
    SERVO_MODE_RESET = 0,
    SERVO_MODE_HANDLE = 1,
    SERVO_MODE_UART = 2
} servo_mode_t;

/*控制参数喵（要上互斥锁）*/
typedef struct{     
    servo_mode_t servo_mode;    
    uint16_t target_angle;  //adc目标角度喵
    uint16_t host_angle;  // 上位机发送的角度喵
} control_state_t;

extern control_state_t control_state;
extern osMutexId_t control_mutex;

osStatus_t INPUT_manual_angle(uint16_t angel);
osStatus_t INPUT_switch_status(void);
osStatus_t INPUT_get_state(control_state_t *state);

#endif