#include "control.h"

control_state_t control_state = 
{
    .servo_mode = SERVO_MODE_RESET,
    .target_angle = 90,
    .host_angle = 90
};

osMutexId_t control_mutex;  //声明控制数据互斥锁喵

