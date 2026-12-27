#include "control.h"
#include "cmsis_os2.h"

control_state_t control_state = 
{
    .servo_mode = SERVO_MODE_RESET,
    .target_angle = 90,
    .host_angle = 90
};

osMutexId_t control_mutex;  //声明控制数据互斥锁喵

/**
 * @brief 切换任务的函数喵
 */
osStatus_t INPUT_switch_status(void)
{
    if (osMutexAcquire(control_mutex, osWaitForever) == osOK)
    {
        switch (control_state.servo_mode)
        {
        case SERVO_MODE_RESET:
            control_state.servo_mode = SERVO_MODE_HANDLE;
            break;
        case SERVO_MODE_HANDLE:
            control_state.servo_mode = SERVO_MODE_UART;
            break;
        default:
            control_state.servo_mode = SERVO_MODE_RESET;
            break;
        }   
    }

    osMutexRelease(control_mutex);  //一定一定一定要释放互斥锁喵
    return osOK;
}

/**
 * @brief 更新手动控制角度喵
 */
osStatus_t INPUT_manual_angle(uint16_t angel)
{
    if (osMutexAcquire(control_mutex,osWaitForever) == osOK)
    {
        control_state.target_angle = angel;
    }

    osMutexRelease(control_mutex);  //一定一定一定要释放互斥锁喵
    return osOK;
}

/**
 * @brief   这个函数用来获取当前的操作模式结构体喵
 */
osStatus_t INPUT_get_state(control_state_t *state)
{
    osStatus_t status = osMutexAcquire(control_mutex, osWaitForever);
    if (status != osOK)
    {
        return status;
    }

    *state = control_state;
    osMutexRelease(control_mutex);
    
    return osOK;
}