#include "temp_log.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_spi.h"
#include "w25q64.h"

#define TEMP_BASE_ADDRESS 0X000000
#define TEMP_SECTOR_SIZE  4096
#define TEMP_LOG_SIZE     4     //记录一条温度记录4个byte喵
#define TEMP_MAX_LOG  (TEMP_SECTOR_SIZE/TEMP_LOG_SIZE)

#define TEMP_MIN_TEMP (-5500)
#define TEMP_MAX_TEMP (12500)
#define TEMP_OFFSET   (5500)    //需要以正数存储，需要加上一个正数喵

#define TEMP_MARKER_1            0x5AU
#define TEMP_MARKER_2            0xA5U  //有效性检验喵，分别是第三，四个字节喵

static uint16_t next_write_slot = 0; //下一条写入的slot喵
static uint16_t recorded_data = 0;  //已经记录的温度数据数量喵
static uint8_t log_initialized = 0; //初始化标志喵

/**
 * ！！！！！！！！注意注意！！！！！！！！！！
 * 只开启了1个sector存储温度数据喵（1024条）
 */


/**
 * @brief 判断记录是否为空喵
 */
static uint8_t TEMPLOG_isempty(uint8_t *data)
{
    uint8_t i;

    for (i = 0; i < TEMP_LOG_SIZE; i++)
    {
        if (data[i] != 0xFF)
        {
            return 0;
        }
    }

    return 1;
}

/**
 * @brief 判断数据有效性喵
 */
static uint8_t TEMPLOG_isvalid(uint8_t *data)
{
    uint16_t stored_temperature;

    /* 检查两个有效标记喵 */
    if ((data[2] != TEMP_MARKER_1) ||
        (data[3] != TEMP_MARKER_2))
    {
        return 0;
    }

    /* 合并温度低字节和高字节喵 */
    stored_temperature =
        (uint16_t)data[0] |
        ((uint16_t)data[1] << 8);

    /* 检查温度存储值范围喵 */
    if (stored_temperature > 18000)
    {
        return 0;
    }

    return 1;
}

/**
 * @brief 初始化温度传感模块喵
 */
HAL_StatusTypeDef TEMPLOG_init(SPI_HandleTypeDef *hspi)
{
    uint16_t slot; //存放温度数据的格子喵
    uint32_t address;   
    uint8_t data[TEMP_LOG_SIZE];
    HAL_StatusTypeDef status;

    next_write_slot = 0;
    recorded_data = 0;
    log_initialized = 0;

    for (slot = 0; slot < TEMP_MAX_LOG; slot++)
    {
        address = TEMP_BASE_ADDRESS +((uint32_t)slot * TEMP_LOG_SIZE);

        status = W25Q64_read_data(hspi, address, data, TEMP_LOG_SIZE);
        if (status != HAL_OK)
        {
            return status;
        }
        
        if (TEMPLOG_isempty(data) == 0)
        {
            next_write_slot = slot + 1;
        }

        if (TEMPLOG_isvalid(data))
        {
            recorded_data++;
        }        
    }
    
    log_initialized = 1;
    return HAL_OK;
}

/**
 * @brief 保存温度函数喵
 */
HAL_StatusTypeDef TEMPLOG_save(SPI_HandleTypeDef *hspi,int16_t temperaturex100)
{
    uint16_t slot;          /* 本次使用的物理槽位 */
    uint16_t stored_temp;   /* 加偏移后的无符号存储值 */
    uint32_t address;       /* 本条记录在 Flash 中的字节地址 */
    uint8_t write_data[TEMP_LOG_SIZE];
    HAL_StatusTypeDef status;

    if (log_initialized == 0U)
    {
        return HAL_ERROR;
    }

    /* 旧日志格式最多保存 1024 条，写满后不能继续追加。 */
    if (next_write_slot >= TEMP_MAX_LOG)
    {
        return HAL_ERROR;
    }


    slot = next_write_slot;
    address = TEMP_BASE_ADDRESS + ((uint32_t)slot * TEMP_LOG_SIZE);

    /*
     * Byte0：温度加偏移后的低字节；
     * Byte1：高字节；
     * Byte2：0x5A；
     * Byte3：0xA5。
     */
    stored_temp = (uint16_t)((uint32_t)temperaturex100 + TEMP_OFFSET);
    write_data[0] = (uint8_t)(stored_temp & 0xFFU);
    write_data[1] = (uint8_t)(stored_temp >> 8);
    write_data[2] = TEMP_MARKER_1;
    write_data[3] = TEMP_MARKER_2;

    /* W25Q64_page_write() 成功后已经等待芯片忙状态结束 */
    status = W25Q64_page_write(hspi, address, write_data, TEMP_LOG_SIZE);
    if (status != HAL_OK)
    {
        return status;
    }

    next_write_slot++;
    recorded_data++;
    return HAL_OK;
}

/**
 * @brief 读取某一个编号的温度数据喵
 */
HAL_StatusTypeDef TEMPLOG_read(SPI_HandleTypeDef *hspi, uint16_t data_index, int16_t *read_temperature/*存温度的地方喵*/)
{
    uint16_t slot;
    uint16_t stored_temp;
    uint16_t valid_index = 0;   //有效数据计数器喵
    uint32_t address;
    uint8_t  data[TEMP_LOG_SIZE];
    HAL_StatusTypeDef status;

    if (log_initialized != 1)
    {
        return HAL_ERROR;
    }
    
    /* 检查参数 */
    if ((hspi == NULL) || (read_temperature == NULL) || data_index >= recorded_data)
    {
        return HAL_ERROR;
    }

    //下面是遍历数据的部分喵
    for (slot = 0; slot < TEMP_MAX_LOG; slot++)
    {
        address = TEMP_BASE_ADDRESS + ((uint32_t)slot * TEMP_LOG_SIZE);
        
        status = W25Q64_read_data(hspi, address, data, TEMP_LOG_SIZE);
        if (status != HAL_OK)
        {
            return HAL_ERROR;
        }
        
        /*无效数据直接跳过喵*/
        if (TEMPLOG_isvalid(data) != 0)
        {
            if (valid_index == data_index)
            {
                stored_temp = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
                *read_temperature = (int16_t)((int32_t)stored_temp - TEMP_OFFSET);
                
                return HAL_OK;
            }
            
            valid_index ++;
        }
    }
    return HAL_ERROR;
}

/**
 * @brief 获取记录的数量喵
 */
uint16_t TEMPLOG_getcount(void)
{
    return recorded_data;
}

/**
 * @brief 清除所有的温度存储区域
 */
HAL_StatusTypeDef TEMPLOG_format(SPI_HandleTypeDef *hspi)
{
    HAL_StatusTypeDef status;
    if (hspi == NULL)
    {
        return HAL_ERROR;
    }
    
    status = W25Q64_erase_sector(hspi, TEMP_BASE_ADDRESS);
    if (status != HAL_OK)
    {
        return HAL_ERROR;
    }
    
    /*初始化参数喵*/
    next_write_slot = 0;
    recorded_data = 0;
    log_initialized =1;

    return HAL_OK;
}