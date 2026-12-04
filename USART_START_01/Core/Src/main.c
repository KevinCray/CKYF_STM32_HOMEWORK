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
#include "usb_device.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "CRCs.h"
#include "stm32f103xb.h"
#include "stm32f1xx_hal_uart.h"
#include "usbd_cdc_if.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define LINE_MAX_LENGTH 32U //最大长度喵
#define UART_WORK_MODE 1    //UART工作模式喵
#define UART_RX_BUFFER_SIZE 128U  //UART工作环形缓冲区喵
#define UART_MAX_PROCESS_SIZE 32U  //UART最多处理的字符
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;
DMA_HandleTypeDef hdma_usart1_rx;
DMA_HandleTypeDef hdma_usart1_tx;

/* USER CODE BEGIN PV */
uint8_t RxBuffer[3];
volatile uint8_t crc_valid = 0;  //crc检查结果喵
volatile uint8_t target_angle = 0; //舵机目标角度喵
volatile uint8_t receive_status = 0; //dma接收状态喵

static uint8_t usb_frame[3];  //usb帧
static uint8_t usb_frame_index = 0; //usb帧状态喵012帧头角度crc
static uint8_t usb_target_angle = 0;
static uint8_t usb_reply_status = 0; //usb虚拟串口是否有数据要接收喵

static char line_1[LINE_MAX_LENGTH + 1];  //还有\0喵
static char line_2[LINE_MAX_LENGTH + 1];
static char line_result[LINE_MAX_LENGTH + 1]; 
static uint8_t length_1, length_2;
static uint8_t line_index;    //收到第几行数组
static uint8_t count_index; //收到第几个字了   
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
void set_servo_angle(uint8_t angel);
static void usb_command_process(void);
void command_handle(void);
static void usb_frame_feed(uint8_t data);
void string_process(void);
void find_long_string(void);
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
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  MX_USB_DEVICE_Init();
  /* USER CODE BEGIN 2 */
  __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,1500);
  if (HAL_TIM_PWM_Start(&htim2,TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  set_servo_angle(90);

  uint8_t msg[] = "hello\n";
  HAL_UART_Transmit(&huart1, msg, sizeof(msg)-1, 100);  //uart直发数据喵

  HAL_UART_Receive_DMA(&huart1, RxBuffer, 3);  //dma接收启动喵

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    command_handle();
    usb_command_process();
    string_process();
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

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
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USB;
  PeriphClkInit.UsbClockSelection = RCC_USBCLKSOURCE_PLL_DIV1_5;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 0;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 65535;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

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
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/**
 * @brief 这个函数是拿来调舵机角度的喵
 */

void set_servo_angle(uint8_t angel)
{
  if (angel > 180 || angel < 0 )
  {
    return;
  }
  else
  {
    uint32_t purse = 0;
    purse = 500 + 2000*((uint32_t)angel) / 180;

    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, purse);
  }
}

/**
 * @brief uart接收回调函数
 */

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart -> Instance == USART1)
  {
    receive_status = 1; //接收完成指令了喵
  }
  
}

/**
 * @brief 这个函数是uart指令处理函数喵
 */

void command_handle(void)
{
  if (receive_status == 0)
  {
    return;
  }
  
  receive_status = 0;
  crc_valid = 0;

  if (RxBuffer[0] == 0xA5)  //校验帧头喵
  {
    if (CRC08_Verify(RxBuffer, 3))  //执行crc校验喵
    {
      if (RxBuffer[2] <= 180 && RxBuffer[2] >= 0)
      {
        set_servo_angle(RxBuffer[2]);
        crc_valid = 1;
      } 
    }
    
  }
}

/**
* @brief 这个是usb帧解析函数喵
*/
static void usb_frame_feed(uint8_t data) 
{
  if (usb_frame_index == 0)
  {
    if (data == 0xA5)
    {
      usb_frame[0] = data; //写入帧头
      usb_frame_index = 1; //切换状态接收角度喵
    }
    return;
  } 

  //状态一或二直接保存数据
  usb_frame[usb_frame_index] = data;
  usb_frame_index ++;

  if (usb_frame_index == 3) //接收完全！！！
  {
    if (CRC08_Verify(usb_frame,3) && usb_frame[1] <= 180 && usb_frame[1] >= 0)
    {
      usb_target_angle = usb_frame[1];
      set_servo_angle(usb_target_angle);
      usb_frame_index = 0;
      usb_reply_status = 0; //没有要回复的喵
    }
    else
    {
      if (usb_frame[1] == 0xA5)  //角度收成下一个数据的
      {
        usb_frame[0] = usb_frame[1];
        usb_frame[1] = usb_frame[2];  //对齐！对齐！
        usb_frame_index = 2; //直接crc
      }
      else if (usb_frame[2] == 0xA5)
      {
        usb_frame[0] = usb_frame[2];  //对齐！对齐！
        usb_frame_index = 1; //直接收角度喵
      }
      else
      {
        usb_frame_index = 0; //没有收到帧头，直接丢掉喵
      }
          
    }
  }   
}

/**
 * @brief 这个函数是usb任务函数喵
 */
static void usb_command_process(void)
{
  //usb回复部分喵
  if (usb_reply_status)
  {
    char reply[32]; //放回复文本的喵
    int reply_length = snprintf(reply, sizeof(reply), "ANGEL: %u\r\n",(unsigned int)usb_target_angle); //需要写入的字符喵

    if (reply_length > 0 && reply_length < (int)sizeof(reply))
    {
      if(usb_try_send((uint8_t *)reply, (uint16_t)reply_length)) //向cdc发送回复数据
      {
        usb_reply_status = 0; //清除回复状态喵
      }
    }
    return; //本轮进行指令接收，直接退出喵
  }

  //usb接收部分喵
  uint8_t received_byte;  //保存接收到的单个字节喵
  for (uint8_t i = 0; i < 32; i++)
  {
    int result = usb_read_byte(&received_byte);
    if (result == -1)
    {
      usb_frame_index = 0;  //发生溢出！！！！！！！！
      break;
    }
    
    if (result == 0)  //接收缓冲区是空的喵
    {
      break;   
    }
    
    usb_frame_feed(received_byte);

    if (usb_reply_status)
    {
      break;
    }
    
  }
}

/**
 *  @brief 字符串接收函数喵，用来字符串比较
 */

void string_process(void)
{
  uint8_t byte_received;  //接收到的字节喵

  if (HAL_UART_Receive(&huart1, &byte_received, 1,1) != HAL_OK)
  {
    return; //未收到数据
  }
  
  if (byte_received == '\r')
  {
    return; //忽略回车符喵
  }
  
  if (byte_received == '\n')
  {
    if (line_index == 0)  //正在收第一行喵
    {
      line_1[count_index] = '\0';
      
      line_index = 1; //收第二行喵
      count_index = 0; //重置计数喵
    }
    else
    {
      line_2[count_index] = '\0';

      find_long_string();

      line_index = 0;
      count_index = 0;
    }
    return;
  }
  

  /**
   * @brief 字符串比较函数喵
   */
  /*存储部分*/
  if (count_index < 32)
  {
    if (line_index == 0)
    {
      line_1[count_index] = byte_received;
    }
    else if (line_index == 1)
    {
      line_2[count_index] = byte_received;
    }
    count_index ++;
  }
}

void find_long_string(void)
{
  length_1 = strlen(line_1);
  length_2 = strlen(line_2);
  int long_start_position = 0;  //最长字符串在line1的起始位置喵
  int maxlen = 0;               //现有字符串的最大长度喵

  for (int i = 0; i < length_1; i++)
  {
    for (int j = 0; i < length_2; i++)
    {
      int recent_length = 0;  //循环内现有字符串计数值喵
                              //在没有超出现有数组大小情况下继续比较喵
      while (j + recent_length < length_2 && i +recent_length < length_1 && line_1[i + recent_length] == line_2[j + recent_length])
      {
        recent_length ++;
      }
      
      if (recent_length > maxlen)
      {
        maxlen = recent_length;
        long_start_position = i;  //只用记录最大公共子串在第一个字符串里面的位置喵
      }

      for (int k = 0; i < maxlen; i++)
      {
        line_result[k] = line_1[k+long_start_position];
      }
      line_result[maxlen] = '\0';  

      /*以下是发送部分喵*/
      if (maxlen == 0)
      {                                       /*你要记得，要转成函数吃得下的样子喵*/
        HAL_UART_Transmit(&huart1, (uint8_t *)'NONE\r\n', 6, 100);
      }
      else
      {
        HAL_UART_Transmit(&huart1,(uint8_t *)line_result , (uint16_t)sizeof(line_result), 100);
        HAL_UART_Transmit(&huart1,(uint8_t *)'\r\n' , 2, 100);
      }
    }  
  }
  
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
