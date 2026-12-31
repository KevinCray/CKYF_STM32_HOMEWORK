/**
 * @brief 下位板 MCP2515 驱动实现喵
 */
#include "mcp2515.h"
#include <string.h>

//MCP2515 的几条 SPI 指令喵
#define MCP2515_CMD_RESET     0xC0U
#define MCP2515_CMD_READ      0x03U
#define MCP2515_CMD_WRITE     0x02U
#define MCP2515_CMD_RTS_TXB0  0x81U

//状态和控制寄存器地址喵
#define MCP2515_REG_CANSTAT   0x0EU
#define MCP2515_REG_CANCTRL   0x0FU
#define MCP2515_REG_CNF3      0x28U
#define MCP2515_REG_CNF2      0x29U
#define MCP2515_REG_CNF1      0x2AU
#define MCP2515_REG_CANINTE   0x2BU
#define MCP2515_REG_CANINTF   0x2CU
#define MCP2515_REG_EFLG      0x2DU

//发送缓冲 TXB0 的寄存器喵
#define MCP2515_REG_TXB0CTRL  0x30U
#define MCP2515_REG_TXB0SIDH  0x31U

//接收缓冲 RXB0、RXB1 的寄存器喵
#define MCP2515_REG_RXB0CTRL  0x60U
#define MCP2515_REG_RXB0SIDH  0x61U
#define MCP2515_REG_RXB1CTRL  0x70U
#define MCP2515_REG_RXB1SIDH  0x71U

//CANCTRL 里面的工作模式喵
#define MCP2515_MODE_CONFIG   0x80U
#define MCP2515_MODE_NORMAL   0x00U

//超时时间，单位都是毫秒喵
#define MCP2515_SPI_TIMEOUT   100U
#define MCP2515_MODE_TIMEOUT  100U

//片选拉低开始通信，拉高结束通信喵
#define MCP2515_CS_LOW()   HAL_GPIO_WritePin(MCP2515_CS_PORT, MCP2515_CS_PIN, GPIO_PIN_RESET)
#define MCP2515_CS_HIGH()  HAL_GPIO_WritePin(MCP2515_CS_PORT, MCP2515_CS_PIN, GPIO_PIN_SET)

/**
 * @brief 连续读几个寄存器喵
 */
static HAL_StatusTypeDef mcp2515_read_regs(SPI_HandleTypeDef *hspi, uint8_t addr, uint8_t *data, uint16_t length)
{
    uint8_t tx[2 + 13];
    uint8_t rx[2 + 13];
    HAL_StatusTypeDef status;

    if (hspi == NULL || data == NULL || length == 0U || length > 13U)
    {
        return HAL_ERROR;
    }

    //先发读指令和地址，后面发 0xFF 占位把数据换回来喵
    tx[0] = MCP2515_CMD_READ;
    tx[1] = addr;
    memset(&tx[2], 0xFF, length);
    memset(rx, 0, sizeof(rx));

    MCP2515_CS_LOW();
    status = HAL_SPI_TransmitReceive(hspi, tx, rx, (uint16_t)(length + 2U), MCP2515_SPI_TIMEOUT);
    MCP2515_CS_HIGH();

    //rx 前两个字节是发指令时的回传，真正的寄存器数据从 rx[2] 开始喵
    if (status == HAL_OK)
    {
        memcpy(data, &rx[2], length);
    }

    return status;
}

/**
 * @brief 连续写几个寄存器喵
 */
static HAL_StatusTypeDef mcp2515_write_regs(SPI_HandleTypeDef *hspi, uint8_t addr, const uint8_t *data, uint16_t length)
{
    uint8_t tx[2 + 13];
    HAL_StatusTypeDef status;

    if (hspi == NULL || data == NULL || length == 0U || length > 13U)
    {
        return HAL_ERROR;
    }

    //先发 0x02，再发地址和数据喵
    tx[0] = MCP2515_CMD_WRITE;
    tx[1] = addr;
    memcpy(&tx[2], data, length);

    MCP2515_CS_LOW();
    status = HAL_SPI_Transmit(hspi, tx, (uint16_t)(length + 2U), MCP2515_SPI_TIMEOUT);
    MCP2515_CS_HIGH();

    return status;
}

/**
 * @brief 给 MCP2515 发软件复位命令喵
 */
static HAL_StatusTypeDef mcp2515_reset(SPI_HandleTypeDef *hspi)
{
    uint8_t cmd = MCP2515_CMD_RESET;
    HAL_StatusTypeDef status;

    MCP2515_CS_LOW();
    status = HAL_SPI_Transmit(hspi, &cmd, 1U, MCP2515_SPI_TIMEOUT);
    MCP2515_CS_HIGH();

    HAL_Delay(10);
    return status;
}

/**
 * @brief 切换 MCP2515 的工作模式喵
 */
static HAL_StatusTypeDef mcp2515_set_mode(SPI_HandleTypeDef *hspi, uint8_t reqop)
{
    uint8_t ctrl = (uint8_t)(reqop & 0xE0U);
    uint8_t stat = 0U;
    uint32_t start;

    if (mcp2515_write_regs(hspi, MCP2515_REG_CANCTRL, &ctrl, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    start = HAL_GetTick();
    do
    {
        if (mcp2515_read_regs(hspi, MCP2515_REG_CANSTAT, &stat, 1U) != HAL_OK)
        {
            return HAL_ERROR;
        }

        //高三位就是当前模式，和请求值一样就算切好了喵
        if ((stat & 0xE0U) == ctrl)
        {
            return HAL_OK;
        }
    } while ((HAL_GetTick() - start) < MCP2515_MODE_TIMEOUT);

    return HAL_TIMEOUT;
}

/**
 * @brief 读一个寄存器喵
 */
HAL_StatusTypeDef MCP2515_read_register(SPI_HandleTypeDef *hspi, uint8_t reg, uint8_t *value)
{
    if (value == NULL)
    {
        return HAL_ERROR;
    }
    return mcp2515_read_regs(hspi, reg, value, 1U);
}

/**
 * @brief 初始化 MCP2515 的片选、位定时和接收缓冲喵
 */
HAL_StatusTypeDef MCP2515_init(SPI_HandleTypeDef *hspi)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t timing[3];
    uint8_t value;

    if (hspi == NULL)
    {
        return HAL_ERROR;
    }

    //先配置 PA4 为推挽输出，默认拉高不选中芯片喵
    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_WritePin(MCP2515_CS_PORT, MCP2515_CS_PIN, GPIO_PIN_SET);
    gpio.Pin = MCP2515_CS_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(MCP2515_CS_PORT, &gpio);

    //先复位，再切到配置模式喵
    if (mcp2515_reset(hspi) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (mcp2515_set_mode(hspi, MCP2515_MODE_CONFIG) != HAL_OK)
    {
        return HAL_TIMEOUT;
    }

    timing[0] = 0x03U;   //CNF3：PS2=4TQ 喵
    timing[1] = 0xBAU;   //CNF2：BTLMODE=1，PS1=8TQ，PRSEG=3TQ 喵
    timing[2] = 0x00U;   //CNF1：SJW=1TQ，BRP=1 喵
    if (mcp2515_write_regs(hspi, MCP2515_REG_CNF3, timing, 3U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    //RXB0、RXB1 都设成接收所有帧，具体 ID 在软件里面判断喵
    value = 0x60U;
    if (mcp2515_write_regs(hspi, MCP2515_REG_RXB0CTRL, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }
    if (mcp2515_write_regs(hspi, MCP2515_REG_RXB1CTRL, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    //下位板用轮询接收，不开 MCP2515 的硬件中断喵
    value = 0x00U;
    if (mcp2515_write_regs(hspi, MCP2515_REG_CANINTE, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    //把残留的接收标志和错误标志清掉喵
    if (mcp2515_write_regs(hspi, MCP2515_REG_CANINTF, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }
    if (mcp2515_write_regs(hspi, MCP2515_REG_EFLG, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return mcp2515_set_mode(hspi, MCP2515_MODE_NORMAL);
}

/**
 * @brief 用 TXB0 发一个标准数据帧喵
 */
HAL_StatusTypeDef MCP2515_send(SPI_HandleTypeDef *hspi, uint16_t stdid, const uint8_t *data, uint8_t length)
{
    uint8_t buffer[13];
    uint8_t ctrl = 0U;
    uint8_t cmd = MCP2515_CMD_RTS_TXB0;
    uint8_t tx_data[8] = {0};
    uint32_t start;
    HAL_StatusTypeDef status;

    if (hspi == NULL || data == NULL || length > 8U || stdid > 0x7FFU)
    {
        return HAL_ERROR;
    }

    //先等上一次 TXB0 发送结束TXREQ是 bit3 喵
    start = HAL_GetTick();
    do
    {
        if (mcp2515_read_regs(hspi, MCP2515_REG_TXB0CTRL, &ctrl, 1U) != HAL_OK)
        {
            return HAL_ERROR;
        }
        if ((ctrl & 0x08U) == 0U)
        {
            break;
        }
    } while ((HAL_GetTick() - start) < MCP2515_MODE_TIMEOUT);

    if ((ctrl & 0x08U) != 0U)
    {
        return HAL_TIMEOUT;
    }

    memset(buffer, 0, sizeof(buffer));
    memset(tx_data, 0, sizeof(tx_data));
    memcpy(tx_data, data, length);

    buffer[0] = (uint8_t)(stdid >> 3);                  //SIDH，ID 的高 8 位喵
    buffer[1] = (uint8_t)((stdid & 0x07U) << 5);        //SIDL，低 3 位，标准帧 EXIDE=0 喵
    buffer[2] = 0x00U;                                  //EID8，标准帧用不到喵
    buffer[3] = 0x00U;                                  //EID0，标准帧用不到喵
    buffer[4] = (uint8_t)(length & 0x0FU);              //DLC 是数据长度喵
    memcpy(&buffer[5], tx_data, length);                //数据放进 TXB0D0 开始的缓冲喵

    if (mcp2515_write_regs(hspi, MCP2515_REG_TXB0SIDH, buffer, 13U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    //发 RTS 命令让 TXB0 开始发送喵
    MCP2515_CS_LOW();
    status = HAL_SPI_Transmit(hspi, &cmd, 1U, MCP2515_SPI_TIMEOUT);
    MCP2515_CS_HIGH();
    if (status != HAL_OK)
    {
        return HAL_ERROR;
    }

    //等 TXREQ 清零，清掉就说明发送流程结束了喵
    start = HAL_GetTick();
    do
    {
        if (mcp2515_read_regs(hspi, MCP2515_REG_TXB0CTRL, &ctrl, 1U) != HAL_OK)
        {
            return HAL_ERROR;
        }
        if ((ctrl & 0x08U) == 0U)
        {
            return HAL_OK;
        }
    } while ((HAL_GetTick() - start) < MCP2515_MODE_TIMEOUT);

    return HAL_TIMEOUT;
}

/**
 * @brief 从 RXB0 或者 RXB1 收一帧标准数据喵
 */
HAL_StatusTypeDef MCP2515_receive(SPI_HandleTypeDef *hspi, uint16_t *stdid, uint8_t *data, uint8_t *length)
{
    uint8_t intf = 0U;
    uint8_t buffer[13];
    uint8_t base = 0U;
    uint8_t mask = 0U;
    uint8_t clear;
    uint8_t dlc;
    uint16_t id;

    if (hspi == NULL || stdid == NULL || data == NULL || length == NULL)
    {
        return HAL_ERROR;
    }

    //先看 CANINTF，bit0 是 RXB0 有数据，bit1 是 RXB1 有数据喵
    if (mcp2515_read_regs(hspi, MCP2515_REG_CANINTF, &intf, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if ((intf & 0x01U) != 0U)
    {
        base = MCP2515_REG_RXB0SIDH;
        mask = 0x01U;
    }
    else if ((intf & 0x02U) != 0U)
    {
        base = MCP2515_REG_RXB1SIDH;
        mask = 0x02U;
    }
    else
    {
        return HAL_BUSY;
    }

    //一次把 RXBnSIDH 后面的 13 个字节全读出来喵
    if (mcp2515_read_regs(hspi, base, buffer, 13U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    //把刚才读的那个缓冲区接收标志清掉，其他标志保持不变喵
    clear = (uint8_t)(intf & (uint8_t)(~mask));
    if (mcp2515_write_regs(hspi, MCP2515_REG_CANINTF, &clear, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if ((buffer[1] & 0x08U) != 0U)
    {
        return HAL_ERROR;
    }

    //把 11 位标准 ID 重新拼出来喵
    id = ((uint16_t)buffer[0] << 3) | ((uint16_t)buffer[1] >> 5);
    dlc = buffer[4] & 0x0FU;

    if (dlc > 8U)
    {
        dlc = 8U;
    }

    *stdid = id;
    *length = dlc;
    memcpy(data, &buffer[5], dlc);

    return HAL_OK;
}
