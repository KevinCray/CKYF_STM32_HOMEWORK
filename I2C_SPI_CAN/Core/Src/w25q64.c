#include "w25q64.h"
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_spi.h"
#include <string.h>

#define W25Q64_CS_LOW() HAL_GPIO_WritePin(W25Q64_CS_PORT, W25Q64_CS_PIN, GPIO_PIN_RESET) //拉低cs喵
#define W25Q64_CS_HIGH() HAL_GPIO_WritePin(W25Q64_CS_PORT, W25Q64_CS_PIN, GPIO_PIN_SET)  //取消选中喵

#define W25Q64_CAPACITY 0x800000    //总容量喵
#define W25Q64_PAGESIZE 256         //页大小喵
#define W25Q64_SECTORSIZE 4096      //簇大小喵

/**
 * @brief 读取状态寄存器喵
 */
HAL_StatusTypeDef W25Q64_read_status(SPI_HandleTypeDef *hspi, uint8_t *status)
{
    uint8_t tx[2] = {0x05, 0xff};   //0xff用于占位，产生时钟信号喵
    uint8_t rx[2] = {0};    //接收数据喵

    if (hspi == NULL || status == NULL)
    {
        return HAL_ERROR;
    }
    
    W25Q64_CS_LOW();    //选中辣！！！

    HAL_StatusTypeDef send_status = HAL_SPI_TransmitReceive(hspi, tx, rx, 2, 100);

    W25Q64_CS_HIGH();   //每一次传输完成之后都要将片选拉高喵

    if (send_status == HAL_OK)
    {
        *status = rx[1];    //传出读取到的状态信息喵
    }
    
    return send_status;
}

/**
 * @brief 等待函数喵，读取状态寄存器至busy位等于0
 */
static HAL_StatusTypeDef W25Q64_wait_busy(SPI_HandleTypeDef *hspi, uint32_t timeout)    //static仅在文件内使用喵
{
    uint32_t present_time = HAL_GetTick();
    uint8_t status; 

    while (1)
    {
        if (W25Q64_read_status(hspi, &status) != HAL_OK)
        {
            return HAL_ERROR;
        }
        
        if ((status & 0x01U) == 0U)
        {
            return HAL_OK;
        }

        if (HAL_GetTick() - present_time >= timeout)
        {
            return HAL_TIMEOUT;
        }
        
        HAL_Delay(1);
    }
}

/**
 * @brief 为什么现在才写到写使能代码喵
 */
HAL_StatusTypeDef W25Q64_write_enable(SPI_HandleTypeDef *hspi)
{
    uint8_t command = 0x06; //这个指令直接发就行了喵
    uint8_t status;

    if (hspi == NULL)
    {
        return HAL_ERROR;
    }
    
    W25Q64_CS_LOW(); //先选中喵

    HAL_StatusTypeDef result = HAL_SPI_Transmit(hspi, &command, 1, 100);
    
    W25Q64_CS_HIGH();

    if (result != HAL_OK)
    {
        return HAL_ERROR;
    }
    
    result = W25Q64_read_status(hspi, &status); //检查写保护是否已经关闭喵
    if (result != HAL_OK)
    {
        return result;
    }
    
    /*WEL在bit1，变成1才可以写入*/
    return (status & 0x02) ? HAL_OK : HAL_ERROR;
}

/**
 * @brief 这个函数用来读取id喵
 */
HAL_StatusTypeDef W25Q64_ReadJEDECID(
    SPI_HandleTypeDef *hspi,
    uint8_t id[3])
{
    /* 0x9F读取 JEDEC ID喵  */
    uint8_t command = 0x9F;

    uint8_t dummy[3] = {0xFF, 0xFF, 0xFF};

    uint8_t rx[3];

    if (hspi == NULL || id == NULL)
        return HAL_ERROR;

    W25Q64_CS_LOW();

    /* 先发送读取 ID 指令喵 */
    HAL_StatusTypeDef result =
        HAL_SPI_Transmit(hspi, &command, 1, 100);

    /* 指令发送成功后，再读取三个 ID 字节喵 */
    if (result == HAL_OK)
    {
        result = HAL_SPI_TransmitReceive(
            hspi,
            dummy,
            rx,
            3,
            100
        );
    }

    /* 结束本次通信喵 */
    W25Q64_CS_HIGH();

    /* 读取成功喵 */
    if (result == HAL_OK)
        memcpy(id, rx, 3);

    return result;
}

/**
 * @brief 擦除指定地址的一个sector喵
 */
HAL_StatusTypeDef W25Q64_erase_sector(SPI_HandleTypeDef *hspi, uint32_t address)
{
    uint8_t command[4]; //1byte指令+3byte地址喵

    if (hspi == NULL || address >= W25Q64_CAPACITY)
    {
        return HAL_ERROR;
    }

    HAL_StatusTypeDef wait_result = W25Q64_wait_busy(hspi, 1000);   //等空闲了才能擦除喵

    if (wait_result != HAL_OK)
    {
        return wait_result;
    }
    
    //擦除前必须写使能喵
    wait_result = W25Q64_write_enable(hspi);

    if (wait_result != HAL_OK)
    {
        return wait_result;
    }

    address = address & ~(W25Q64_SECTORSIZE - 1);   //只留高四位进行对齐

    command[0] = 0x20;  //擦除sector指令喵 
    command[1] = (uint8_t)(address >> 16);
    command[2] = (uint8_t)(address >> 8);
    command[3] = (uint8_t)(address);
    /*把24位地址拆分成3byte 高位在前*/

    W25Q64_CS_LOW();    //准备写入

    wait_result = HAL_SPI_Transmit(hspi, command, 4, 100);

    W25Q64_CS_HIGH();

    if (wait_result != HAL_OK)
    {
        return wait_result;
    }
    
    return W25Q64_wait_busy(hspi, 5000);    //等待擦除完成喵
}

/**
 * @brief 终于写到写入数据了喵，一次写入一个page喵
 */
HAL_StatusTypeDef W25Q64_page_write(SPI_HandleTypeDef *hspi, uint32_t write_address, uint8_t * data, uint16_t data_length)
{
    uint8_t command[4]; //保存指令喵

    if (hspi == NULL || data == NULL)
    {
        return HAL_ERROR;
    }

    if (data_length == 0 || data_length >= W25Q64_PAGESIZE)
    {
        return HAL_ERROR;
    }
    
    if (write_address >= W25Q64_CAPACITY)
    {
        return HAL_ERROR;
    }
    
    if ((write_address % W25Q64_PAGESIZE) + data_length > W25Q64_PAGESIZE)
    {
        return HAL_ERROR;   
    }
    
    HAL_StatusTypeDef status = W25Q64_wait_busy(hspi, 1000);    //空闲才能写入喵

    if (status != HAL_OK)
    {
        return status;
    }
    
    status = W25Q64_write_enable(hspi); //先写使能喵

    if (status != HAL_OK)
    {
        return status;
    }

    /*0x02是page program 指令，将24位地址拆开喵*/
    command[0] = 0x02;
    command[1] = (uint8_t)(write_address >> 16);//先发高位！！！
    command[2] = (uint8_t)(write_address >> 8);
    command[3] = (uint8_t)(write_address);

    W25Q64_CS_LOW();    //先选中flash才能写入喵

    status = HAL_SPI_Transmit(hspi, command, 4, 100);   //先只发指令喵

    if (status == HAL_OK)
    {
        status = HAL_SPI_Transmit(hspi, data, data_length, 100);
    }
    
    W25Q64_CS_HIGH();
    if (status != HAL_OK)
    {
        return status;
    }
    
    return W25Q64_wait_busy(hspi, 1000);
}

/**
 * @brief 这个函数用来从flash里面读取一段数据喵
 */
HAL_StatusTypeDef W25Q64_read_data(SPI_HandleTypeDef *hspi, uint32_t address, uint8_t *data, uint16_t data_length)
{
    uint8_t command[4];
    uint8_t dummy[32];  //产生时钟的空数据喵

    if (hspi == NULL || address >= W25Q64_CAPACITY || data == NULL || data_length == 0)
    {
        return HAL_ERROR;
    }
    
    if (address >= W25Q64_CAPACITY || data_length > (W25Q64_CAPACITY - address))
    {
        return HAL_ERROR;
    }
    
    HAL_StatusTypeDef status = W25Q64_wait_busy(hspi, 1000);
    if (status != HAL_OK)
    {
        return status;
    }
    
    command[0] = 0x03;//读取指令喵
    command[1] = (uint8_t)(address >> 16);
    command[2] = (uint8_t)(address >> 8);
    command[3] = (uint8_t)address;

    memset(dummy, 0xFF, sizeof(dummy));

    W25Q64_CS_LOW();
    status = HAL_SPI_Transmit(hspi, command, 4, 100);   //传输指令喵

    /*下面是读取数据的部分喵*/
    uint16_t already_read = 0;

    while ((status == HAL_OK) && (already_read < data_length))
    {
        uint16_t left = data_length - already_read;
        if (left >= sizeof(dummy))  //注意注意！！！transmitreceive要求收发长度相同喵！！！
        {
            left = sizeof(dummy);
        }
        
        status = HAL_SPI_TransmitReceive(hspi, dummy, &data[already_read], left, 1000);

        already_read += left;
    }

    W25Q64_CS_HIGH();

    return status;
}