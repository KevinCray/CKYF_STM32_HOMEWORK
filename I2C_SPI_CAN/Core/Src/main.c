/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "stm32f1xx_hal_def.h"
#include "w25q64.h"
#include "temp_log.h"
#include "lm75a.h"
#include "can_temp.h"
#include "mcp2515.h"
#include "stm32f1xx_hal_i2c.h"
#include "stm32f1xx_hal_can.h"
#include "stdio.h"
#include "string.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define TEMP_SAMPLE_INTERVAL 5000
#define TEMP_SAVE_INTERVAL   10000

#define BOARD_A_ENABLE 0    /* 板子A：采集温度 -> CAN 发送 */
#define BOARD_B_ENABLE 1    /* 板子B：CAN 接收 -> 掉电存储 + OLED 显示 */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
CAN_HandleTypeDef hcan;

I2C_HandleTypeDef hi2c1;

SPI_HandleTypeDef hspi1;

UART_HandleTypeDef huart1;
DMA_HandleTypeDef hdma_usart1_rx;
DMA_HandleTypeDef hdma_usart1_tx;

/* USER CODE BEGIN PV */
#if BOARD_A_ENABLE
static uint32_t a_last_sample_tick = 0U;
#endif
#if BOARD_B_ENABLE
static uint8_t b_flash_ready = 0U;
static uint8_t b_oled_ready = 0U;
static uint32_t b_last_save_tick = 0U;
#endif
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_I2C1_Init(void);
static void MX_CAN_Init(void);
static void MX_SPI1_Init(void);
/* USER CODE BEGIN PFP */
#if BOARD_B_ENABLE
static void OLED_ShowTemperature(int16_t temperature_x100);
static void OLED_ShowHistory(void);
static void UART_print_history(void);
#endif
static void UART_SendText(const char *text);
static void UART_PrintTemperature(const char *prefix, int16_t temperature_x100);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
#if BOARD_A_ENABLE
  int16_t a_temperature_x100 = 0;
#endif
#if BOARD_B_ENABLE
  int16_t b_temperature_x100 = 0;
#endif
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_USART1_UART_Init();
  MX_I2C1_Init();
  MX_CAN_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
#if BOARD_A_ENABLE
  /*板子a喵*/
  a_last_sample_tick = HAL_GetTick();
  UART_SendText("Board A Ready\r\n");
#endif

#if BOARD_B_ENABLE
  /* 先初始化 OLED喵 */
  if (OLED_init() == HAL_OK)
  {
    b_oled_ready = 1U; 
    OLED_show_string(0, 0, "TEMP:--- C");   
    UART_SendText("OLED Init OK\r\n");
  }
  else
  {
    UART_SendText("OLED Init Failed\r\n");
  }
#endif

#if (BOARD_A_ENABLE || BOARD_B_ENABLE)
  if (CAN_TEMP_init(&hspi1) != HAL_OK)
  {
    uint8_t can_stat = 0U;
    uint8_t can_ctrl = 0U;
    char debug_buf[48];

    UART_SendText("CAN Init Failed\r\n");
    if ((MCP2515_read_register(&hspi1, 0x0EU, &can_stat) == HAL_OK) &&
        (MCP2515_read_register(&hspi1, 0x0FU, &can_ctrl) == HAL_OK))
    {
      snprintf(debug_buf, sizeof(debug_buf), "CAN STAT:%02X CTRL:%02X\r\n",(unsigned int)can_stat, (unsigned int)can_ctrl);
      UART_SendText(debug_buf);
    }
  }
  else
  {
    UART_SendText("CAN Init OK\r\n");
  }
#endif

#if BOARD_B_ENABLE
  if (TEMPLOG_init(&hspi1) == HAL_OK)
  {
    b_flash_ready = 1U;
    UART_SendText("Flash Init OK\r\n");
    UART_print_history();
    if (b_oled_ready)
    {
      OLED_ShowHistory();               /* 上电显示历史数据喵 */
    }
  }
  else
  {
    uint8_t flash_id[3] = {0};
    char debug_buf[48];

    UART_SendText("Flash Init Failed\r\n");
    if (W25Q64_ReadJEDECID(&hspi1, flash_id) == HAL_OK) //在失败的情况下读取id喵
    {
      snprintf(debug_buf, sizeof(debug_buf), "Flash ID: %02X %02X %02X\r\n",
               (unsigned int)flash_id[0], (unsigned int)flash_id[1],
               (unsigned int)flash_id[2]);
      UART_SendText(debug_buf);
    }
  }
  b_last_save_tick = HAL_GetTick();
#endif
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
#if BOARD_A_ENABLE
    /* 板子A：每 1 秒采集一次 LM75A 温度并通过 CAN 发送 */
    if ((HAL_GetTick() - a_last_sample_tick) >= TEMP_SAMPLE_INTERVAL)
    {
      a_last_sample_tick = HAL_GetTick();
      if (LM75A_read_temperature(&hi2c1, &a_temperature_x100) == HAL_OK)
      {
        if (CAN_TEMP_set(&hspi1, a_temperature_x100) == HAL_OK)
        {
          UART_PrintTemperature("A: ", a_temperature_x100);
        }
      }
    }
#endif

#if BOARD_B_ENABLE
    /* 板子B：接收 CAN+OLED 实时显示，按保存周期写入喵 */
    if (CAN_TEMP_receive(&hspi1, &b_temperature_x100) == HAL_OK)
    {
      if (b_oled_ready)
      {
        OLED_ShowTemperature(b_temperature_x100);
      }
      UART_PrintTemperature("temp: ", b_temperature_x100);

      if (b_flash_ready &&((HAL_GetTick() - b_last_save_tick) >= TEMP_SAVE_INTERVAL))
      {
        b_last_save_tick = HAL_GetTick();
        if (TEMPLOG_save(&hspi1, b_temperature_x100) == HAL_OK) //10喵1次
        {
          UART_SendText("Saved!!!\r\n");
        }
      }
    }
#endif
    HAL_Delay(10);
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief CAN Initialization Function
  * @param None
  * @retval None
  */
static void MX_CAN_Init(void)
{

  /* USER CODE BEGIN CAN_Init 0 */

  /* USER CODE END CAN_Init 0 */

  /* USER CODE BEGIN CAN_Init 1 */

  /* USER CODE END CAN_Init 1 */
  hcan.Instance = CAN1;
  hcan.Init.Prescaler = 8;
  hcan.Init.Mode = CAN_MODE_NORMAL;
  hcan.Init.SyncJumpWidth = CAN_SJW_1TQ;
  hcan.Init.TimeSeg1 = CAN_BS1_13TQ;
  hcan.Init.TimeSeg2 = CAN_BS2_4TQ;
  hcan.Init.TimeTriggeredMode = DISABLE;
  hcan.Init.AutoBusOff = DISABLE;
  hcan.Init.AutoWakeUp = DISABLE;
  hcan.Init.AutoRetransmission = ENABLE;
  hcan.Init.ReceiveFifoLocked = DISABLE;
  hcan.Init.TransmitFifoPriority = DISABLE;
  if (HAL_CAN_Init(&hcan) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN CAN_Init 2 */

  /* USER CODE END CAN_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel4_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel4_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel4_IRQn);
  /* DMA1_Channel5_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel5_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(SPI_CS_GPIO_Port, SPI_CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : SPI_CS_Pin */
  GPIO_InitStruct.Pin = SPI_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(SPI_CS_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
#if BOARD_B_ENABLE
/* 在 OLED 第 0 页显示温度，固定宽度覆盖，避免旧字符残留 */
static void OLED_ShowTemperature(int16_t temperature_x100)
{
    char number[16];
    char line[24];
    int32_t temp = temperature_x100;
    uint32_t magnitude;

    if (temp < 0)
    {
      magnitude = (uint32_t)(-temp);
    }
    else
    {
      magnitude = (uint32_t)temp;
    }

    snprintf(number, sizeof(number), "%s%lu.%02lu",
             (temp < 0) ? "-" : "",
             (unsigned long)(magnitude / 100U),
             (unsigned long)(magnitude % 100U));
    snprintf(line, sizeof(line), "TEMP:%7s C", number);

    OLED_show_string(0, 0, line);
}

/* 上电显示最近一条历史温度数据 */
static void OLED_ShowHistory(void)
{
    uint16_t count = TEMPLOG_getcount();
    int16_t temperature = 0;

    if ((count >= 5))
    {
      TEMPLOG_read(&hspi1, (uint16_t)(count - 1U), &temperature);
    }
    else
    {
      OLED_show_string(0, 0, "TEMP:--- C");
      return;
    }

    OLED_ShowTemperature(temperature);
}

/**
 * @brief 这个函数在每次上电显示3历史温度数据喵
 */
static void UART_print_history(void)
{
  uint16_t count = TEMPLOG_getcount();  //先获取已记录数据喵
  if (count == 0)
  {
    UART_SendText("NO HISTORY");
    return;
  }
  
  for (uint16_t i = 0; i < count; i++)
  {
    int16_t temperature = 0;
    if (TEMPLOG_read(&hspi1, i, &temperature) == HAL_OK)
    {
      UART_PrintTemperature("HISTORY", temperature);
    }
    
  }
  
}
#endif

static void UART_SendText(const char *text)
{
    if (text == NULL)
    {
        return;
    }

    HAL_UART_Transmit(
        &huart1,
        (uint8_t *)text,
        (uint16_t)strlen(text),
        1000
    );
}


/* 输出温度，temperature_x100的单位为0.01喵*/
static void UART_PrintTemperature(const char *prefix,int16_t temperature_x100)
{
    char buffer[64];

    int32_t temp = temperature_x100;
    uint32_t magnitude;

    if (temp < 0)
        magnitude = (uint32_t)(-temp);
    else
        magnitude = (uint32_t)temp;

    snprintf(buffer, sizeof(buffer),
             "%s%s%lu.%02lu C\r\n",
             prefix,
             (temp < 0) ? "-" : "",
             (unsigned long)(magnitude / 100),
             (unsigned long)(magnitude % 100));

    UART_SendText(buffer);
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
