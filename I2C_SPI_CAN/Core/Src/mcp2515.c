#include "mcp2515.h"
#include <string.h>

#define MCP2515_CMD_RESET     0xC0U
#define MCP2515_CMD_READ      0x03U
#define MCP2515_CMD_WRITE     0x02U
#define MCP2515_CMD_RTS_TXB0  0x81U

#define MCP2515_REG_CANSTAT   0x0EU
#define MCP2515_REG_CANCTRL   0x0FU
#define MCP2515_REG_CNF3      0x28U
#define MCP2515_REG_CNF2      0x29U
#define MCP2515_REG_CNF1      0x2AU
#define MCP2515_REG_CANINTE   0x2BU
#define MCP2515_REG_CANINTF   0x2CU
#define MCP2515_REG_EFLG      0x2DU

#define MCP2515_REG_TXB0CTRL  0x30U
#define MCP2515_REG_TXB0SIDH  0x31U

#define MCP2515_REG_RXB0CTRL  0x60U
#define MCP2515_REG_RXB0SIDH  0x61U
#define MCP2515_REG_RXB1CTRL  0x70U
#define MCP2515_REG_RXB1SIDH  0x71U

#define MCP2515_MODE_CONFIG   0x80U
#define MCP2515_MODE_NORMAL   0x00U

#define MCP2515_SPI_TIMEOUT   100U
#define MCP2515_MODE_TIMEOUT  100U

#define MCP2515_CS_LOW()   HAL_GPIO_WritePin(MCP2515_CS_PORT, MCP2515_CS_PIN, GPIO_PIN_RESET)
#define MCP2515_CS_HIGH()  HAL_GPIO_WritePin(MCP2515_CS_PORT, MCP2515_CS_PIN, GPIO_PIN_SET)

/* 读寄存器（单次 SPI 事务，最多 13 字节，对应 TX/RX 缓冲区长度） */
static HAL_StatusTypeDef mcp2515_read_regs(SPI_HandleTypeDef *hspi, uint8_t addr, uint8_t *data, uint16_t length)
{
    uint8_t tx[2 + 13];
    uint8_t rx[2 + 13];
    HAL_StatusTypeDef status;

    if (hspi == NULL || data == NULL || length == 0U || length > 13U)
    {
        return HAL_ERROR;
    }

    tx[0] = MCP2515_CMD_READ;
    tx[1] = addr;
    memset(&tx[2], 0xFF, length);
    memset(rx, 0, sizeof(rx));

    MCP2515_CS_LOW();
    status = HAL_SPI_TransmitReceive(hspi, tx, rx, (uint16_t)(length + 2U), MCP2515_SPI_TIMEOUT);
    MCP2515_CS_HIGH();

    if (status == HAL_OK)
    {
        memcpy(data, &rx[2], length);
    }

    return status;
}

/* 写寄存器（单次 SPI 事务，最多 13 字节） */
static HAL_StatusTypeDef mcp2515_write_regs(SPI_HandleTypeDef *hspi, uint8_t addr, const uint8_t *data, uint16_t length)
{
    uint8_t tx[2 + 13];
    HAL_StatusTypeDef status;

    if (hspi == NULL || data == NULL || length == 0U || length > 13U)
    {
        return HAL_ERROR;
    }

    tx[0] = MCP2515_CMD_WRITE;
    tx[1] = addr;
    memcpy(&tx[2], data, length);

    MCP2515_CS_LOW();
    status = HAL_SPI_Transmit(hspi, tx, (uint16_t)(length + 2U), MCP2515_SPI_TIMEOUT);
    MCP2515_CS_HIGH();

    return status;
}

/* 软复位 */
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

/* 切换工作模式（0x80=配置模式，0x00=正常模式） */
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
        if ((stat & 0xE0U) == ctrl)
        {
            return HAL_OK;
        }
    } while ((HAL_GetTick() - start) < MCP2515_MODE_TIMEOUT);

    return HAL_TIMEOUT;
}

HAL_StatusTypeDef MCP2515_read_register(SPI_HandleTypeDef *hspi, uint8_t reg, uint8_t *value)
{
    if (value == NULL)
    {
        return HAL_ERROR;
    }
    return mcp2515_read_regs(hspi, reg, value, 1U);
}

HAL_StatusTypeDef MCP2515_init(SPI_HandleTypeDef *hspi)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t timing[3];
    uint8_t value;

    if (hspi == NULL)
    {
        return HAL_ERROR;
    }

    /* 配置 CS 引脚（PA4）为推挽输出，默认高电平 */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_WritePin(MCP2515_CS_PORT, MCP2515_CS_PIN, GPIO_PIN_SET);
    gpio.Pin = MCP2515_CS_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(MCP2515_CS_PORT, &gpio);

    if (mcp2515_reset(hspi) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (mcp2515_set_mode(hspi, MCP2515_MODE_CONFIG) != HAL_OK)
    {
        return HAL_TIMEOUT;
    }

    /* 位定时：8MHz 晶振下 250kbps，16TQ
     * 若模块为 16MHz 晶振，两板实际均为 500kbps，仍可互通 */
    timing[0] = 0x03U;   /* CNF3: PS2=4TQ */
    timing[1] = 0xBAU;   /* CNF2: BTLMODE=1, PS1=8TQ, PRSEG=3TQ */
    timing[2] = 0x00U;   /* CNF1: SJW=1TQ, BRP=1 */
    if (mcp2515_write_regs(hspi, MCP2515_REG_CNF3, timing, 3U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* RXB0/RXB1 设为接收所有帧（软件按 ID 过滤） */
    value = 0x60U;
    if (mcp2515_write_regs(hspi, MCP2515_REG_RXB0CTRL, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }
    if (mcp2515_write_regs(hspi, MCP2515_REG_RXB1CTRL, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 关闭中断，清状态标志 */
    value = 0x00U;
    if (mcp2515_write_regs(hspi, MCP2515_REG_CANINTE, &value, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }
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

    /* 等待 TXB0 空闲 */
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

    buffer[0] = (uint8_t)(stdid >> 3);                      /* SIDH */
    buffer[1] = (uint8_t)((stdid & 0x07U) << 5);            /* SIDL: 标准帧 EXIDE=0 */
    buffer[2] = 0x00U;                                      /* EID8 */
    buffer[3] = 0x00U;                                      /* EID0 */
    buffer[4] = (uint8_t)(length & 0x0FU);                  /* DLC */
    memcpy(&buffer[5], tx_data, length);

    if (mcp2515_write_regs(hspi, MCP2515_REG_TXB0SIDH, buffer, 13U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 请求发送 */
    MCP2515_CS_LOW();
    status = HAL_SPI_Transmit(hspi, &cmd, 1U, MCP2515_SPI_TIMEOUT);
    MCP2515_CS_HIGH();
    if (status != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 等待发送完成（TXREQ 自动清零） */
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

    if (mcp2515_read_regs(hspi, base, buffer, 13U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 清接收中断标志（写 0 清除，其他标志保持） */
    clear = (uint8_t)(intf & (uint8_t)(~mask));
    if (mcp2515_write_regs(hspi, MCP2515_REG_CANINTF, &clear, 1U) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if ((buffer[1] & 0x08U) != 0U)   /* EXIDE=1 扩展帧，不使用 */
    {
        return HAL_ERROR;
    }

    id = (uint16_t)(((uint16_t)buffer[0] << 3) | ((uint16_t)buffer[1] >> 5));
    dlc = (uint8_t)(buffer[4] & 0x0FU);
    if (dlc > 8U)
    {
        dlc = 8U;
    }

    *stdid = id;
    *length = dlc;
    memcpy(data, &buffer[5], dlc);

    return HAL_OK;
}
