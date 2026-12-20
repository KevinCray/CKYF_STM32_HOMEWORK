#include "can_temp.h"
#include "stm32f1xx_hal_can.h"
#include "stm32f1xx_hal_def.h"

/**
 * @brief 这个函数用来初始化can外设喵
 */
HAL_StatusTypeDef CAN_TEMP_init(CAN_HandleTypeDef *hcan)
{
    CAN_FilterTypeDef filter = {0}; //初始化过滤器配置
    HAL_StatusTypeDef status;

    if (hcan == NULL)
    {
        return HAL_ERROR;
    }
    
    filter.FilterBank = 0;  //使用过滤器组0喵！（有14个）
    filter.FilterMode = CAN_FILTERMODE_IDMASK;  //使用标识符屏蔽喵
    filter.FilterScale = CAN_FILTERSCALE_32BIT; //使用32位过滤器喵
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0; //收数据到fifo0
    
    filter.FilterIdHigh = (uint16_t)(CAN_TEMP_ID << 5); //注意5位，id在高位喵
    filter.FilterIdLow = 0x0000;    //不用拓展id喵
    filter.FilterMaskIdHigh = (uint16_t)(0x7FFU << 5);  //11位id必须全相同，且要对齐喵

    filter.FilterMaskIdLow = 0x006; //IDE RTR都必须是0喵
    filter.FilterActivation = ENABLE;   //启用过滤器
    filter.SlaveStartFilterBank = 14;//分界值，这句在c8t6没用喵

    status = HAL_CAN_ConfigFilter(hcan, &filter);
    if (status != HAL_OK)
    {
        return status;
    }
    
    status = HAL_CAN_Init(hcan);
    if (status != HAL_OK)
    {
        return status;
    }

    return HAL_OK;
}

/**
 * @brief 这个是温度数据发送函数喵，两个字节，先高后低
 */
HAL_StatusTypeDef CAN_TEMP_set(CAN_HandleTypeDef *hcan, int16_t temperaturex100)
{
    CAN_TxHeaderTypeDef txheader;
    uint8_t send_buffer[2];
    uint16_t raw_temperature_data;
    uint32_t txmailbox;     //接收到的消息被放到的邮箱喵

    if (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0) /*若无空闲位置*/
    {
        return HAL_BUSY;
    }   
    
    /*为什么现在才开始配置帧头喵*/
    txheader.IDE = CAN_ID_STD;
    txheader.StdId = CAN_TEMP_ID;
    txheader.RTR  = CAN_RTR_DATA;
    txheader.DLC = 2; //单位是byte喵
    txheader.TransmitGlobalTime = DISABLE;  //禁用全局时间戳喵

    raw_temperature_data = (uint16_t)temperaturex100;
    send_buffer[0] = (uint8_t)(raw_temperature_data >> 8);
    send_buffer[1] = (uint8_t)(raw_temperature_data & 0xFF);

    //把数据放到邮箱里面喵
    return HAL_CAN_AddTxMessage(hcan, &txheader, send_buffer, &txmailbox);
}

/**
 * @brief 接收温度的函数喵
 */
HAL_StatusTypeDef CAN_TEMP_receive(CAN_HandleTypeDef *hcan, int16_t *temperaturex100)
{
    CAN_RxHeaderTypeDef rxheader;
    uint8_t rxbuffer[8];
    uint16_t rawtempdata;
    int32_t signed_temp;
    HAL_StatusTypeDef status;

    if (HAL_CAN_GetRxFifoFillLevel(hcan, CAN_RX_FIFO0) == 0)
    {
        return HAL_BUSY;
    }
    
    status = HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rxheader, rxbuffer);
    if (status != HAL_OK)
    {
        return HAL_ERROR;
    }

    //接下来检查数据喵
    if (rxheader.IDE != CAN_ID_STD )
    {
        return HAL_ERROR;
    }
    
    if (rxheader.RTR != CAN_RTR_DATA)
    {
        return HAL_ERROR;
    }
    
    if (rxheader.StdId != CAN_TEMP_ID)
    {
        return HAL_ERROR;
    }
    
    if (rxheader.DLC != 2)
    {
        return HAL_ERROR;
    }
    
    //接下来转换数据喵
    rawtempdata = ((uint16_t)rxbuffer[0] << 8) | ((uint16_t)rxbuffer[1]);
    if ((rawtempdata & 0x8000) != 0) //bit15为一，说明是负数
    {
        signed_temp = (int32_t)rawtempdata - 65536;  //防止减法时溢出，减法前必须转换成32位喵
    }
    else
    {
        signed_temp = rawtempdata;
    }

    *temperaturex100 = (int16_t)signed_temp;
    return HAL_OK;
}

