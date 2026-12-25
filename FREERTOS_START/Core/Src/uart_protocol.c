/**
 * @attention 已经一万年了，这个uart帧解析驱动终于写出来了喵
 */

#include "uart_protocol.h"
#include "CRCs.h"
#include "cmsis_os.h"

//uart帧解析函数（舵机喵）
uint8_t UART_PROTOCOL_inputbyte(uint8_t rx_byte, uint8_t *angle)
{
    static uint8_t receive_state = 0;   //必须保存解析状态喵，在循环函数里面反复调用喵
    static uint8_t rx_frame[UART_FRAME_LENGTH] = {0};

    switch (receive_state)
    {
    case 0:     //寻找帧头喵
        if (rx_byte == UART_FRAME_HEADER)
        {
            rx_frame[0] = rx_byte;
            receive_state = 1;
        }
        break;
    case 1:    //存角度喵
        rx_byte = rx_frame[1];
        receive_state = 2;
        break;
    case 2:
        receive_state = 0;
        rx_frame[2] = rx_byte;

        if (CRC08_Verify(rx_frame, UART_FRAME_LENGTH) != 0)
        {
            if (rx_frame[1] <= 180)
            {
                *angle = rx_frame[1];
                return 1;
            }
        }
        break;
    default:
        receive_state = 0;  //异常状态
        break;
    }
    return 0;   //没有解析完或者没有指令喵
}

