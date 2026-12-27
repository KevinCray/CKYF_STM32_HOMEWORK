/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "CRCs.h"
#include "adc.h"
#include "cmsis_os2.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_gpio.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "control.h"
#include "uart_protocol.h"
#include "tim.h"
#include "usart.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
osThreadId_t led_task_handle;
const osThreadAttr_t led_task_attr ={
  .name ="led_task",
  .stack_size =512,
  .priority =osPriorityNormal
};

osThreadId_t input_task_handle;
const osThreadAttr_t input_task_attr ={
  .name = "input_task",
  .stack_size = 1024,
  .priority = (osPriority_t) osPriorityNormal
};

osThreadId_t servo_task_handle;
const osThreadAttr_t servo_task_attr ={
  .name = "servo_task",
  .stack_size = 1024,
  .priority = (osPriority_t) osPriorityAboveNormal
};

osThreadId_t uart_task_handle;
const osThreadAttr_t uart_task_attr ={
  .name = "uart_task",
  .stack_size = 1024,
  .priority = (osPriority_t) osPriorityNormal
}; 

osMessageQueueId_t uart_rx_queue; //接收uart消息队列句柄喵
/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
void start_input_task(void *argument);
void start_servo_task(void *argument);
void start_uart_task(void *argument);
void start_led_task(void *argument);
/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* Hook prototypes */
void vApplicationStackOverflowHook(xTaskHandle xTask, signed char *pcTaskName);

/* USER CODE BEGIN 4 */
void vApplicationStackOverflowHook(xTaskHandle xTask, signed char *pcTaskName)
{
   /* Run time stack overflow checking is performed if
   configCHECK_FOR_STACK_OVERFLOW is defined to 1 or 2. This hook function is
   called if a stack overflow is detected. */
}
/* USER CODE END 4 */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  control_mutex = osMutexNew(NULL); //使用默认属性喵
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  input_task_handle = osThreadNew(start_input_task, NULL, &input_task_attr);
  servo_task_handle = osThreadNew(start_servo_task, NULL, &servo_task_attr);
  uart_task_handle = osThreadNew(start_uart_task, NULL, &uart_task_attr);
  led_task_handle = osThreadNew(start_led_task, NULL, &led_task_attr);
  uart_rx_queue = osMessageQueueNew(64, sizeof(uint8_t), NULL); //最大1个字节喵
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  for(;;)
  {
    osDelay(1000);
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
void start_input_task(void *argument)
{
  uint32_t wake_time_count = osKernelGetTickCount();  //用于计算下一次唤醒时间喵
  uint16_t key_sanple_count = 0;  //按键的采样次数，采集满3次就行了喵
  uint32_t adc_wake_loop_count = 0; //三个采样一次喵
  uint16_t adc_value = 0;
  uint16_t angle = 90;
  GPIO_PinState key_status = GPIO_PIN_SET;
  GPIO_PinState key_stable = GPIO_PIN_SET;

  for(;;)
  {
    //按键扫描部分
    GPIO_PinState last_pinstate = HAL_GPIO_ReadPin(GPIO_KEY_GPIO_Port, GPIO_KEY_Pin);
    if (last_pinstate != key_status)
    {
      key_status = last_pinstate;
      key_sanple_count = 1; //如果是第一次遇到电平变化，就配置1，如果按键抖动，直接重新计数喵
    }
    else
    {
      if (key_sanple_count < 3)
      {
        key_sanple_count ++;  //状态保持，加一喵
      }
    }

    if (key_sanple_count >= 3 && key_status != key_stable)  //防止长按导致多次触发喵
    {
      key_stable = key_status;
      if (key_stable == GPIO_PIN_RESET)
      {
        INPUT_switch_status();
      }
    }
    
    //ADC采样部分
    if (adc_wake_loop_count % 3 == 0)
    {
      if (HAL_ADC_Start(&hadc1) == HAL_OK)
      {
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)    
        {
          adc_value = HAL_ADC_GetValue(&hadc1);
          angle = (uint16_t)(((uint32_t)adc_value * 180)/4095);

          INPUT_manual_angle(angle);
        }
      }
      HAL_ADC_Stop(&hadc1);
    }

    adc_wake_loop_count ++;
    wake_time_count += 20;
    osDelayUntil(wake_time_count);
  }

}

void start_servo_task(void *argument)
{
  uint16_t target_angel;
  control_state_t control_servo_state;
  uint16_t pulse;

  uint32_t last_wake_time = osKernelGetTickCount();
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
  __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_2,1500);

  for (;;)
  {
    INPUT_get_state(&control_servo_state);
    
    switch (control_servo_state.servo_mode)
    {
    case SERVO_MODE_HANDLE:
      target_angel = control_servo_state.target_angle;
      break;
    case SERVO_MODE_UART:
      target_angel = control_servo_state.host_angle;
      break;
    default:
      target_angel = 90;
      break;
    }

    if (target_angel > 180)
    {
      target_angel = 180;
    }
    pulse = 500 + target_angel * 2000/180;

    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, pulse);

    last_wake_time += 20;
    osDelayUntil(last_wake_time);
  }
  
}

void start_uart_task(void * argument)
{
  uint8_t uart_rx_byte;
  uint8_t uart_tx_frame_buffer[3];  //给上位机的回复帧喵
  uint8_t received_angle;

  for (;;)
  {
    if (osMessageQueueGet(uart_rx_queue, &uart_rx_byte, NULL, osWaitForever) != osOK)//接受到消息才启动喵
    {
      continue;
    }
    
    if (UART_PROTOCOL_inputbyte(uart_rx_byte, &received_angle) == 0)
    {
      continue; //没有解析，直接跳过喵
    }
    
    if (osMutexAcquire(control_mutex, osWaitForever) == osOK)
    {
      control_state.host_angle = received_angle;  //更新主机角度喵
    }
    osMutexRelease(control_mutex);
    
    uart_tx_frame_buffer[0] = UART_FRAME_HEADER;
    uart_tx_frame_buffer[1] = received_angle;
    uart_tx_frame_buffer[2] = CRC08_Calculate(uart_tx_frame_buffer, 2);
    HAL_UART_Transmit(&huart1, uart_tx_frame_buffer, 3, 10);  //发送回复喵
  }
}

void start_led_task(void *argument)
{
  control_state_t led_state;  //拿来读取控制状态喵
  uint8_t led_status = 0;
  uint8_t led_last_mode = 0;
  uint32_t last_led_toggle_tick = osKernelGetTickCount();
  uint32_t last_task_wake_time = osKernelGetTickCount();  //控制任务需要的tick喵
  uint32_t led_time_now;  //用于保存当前时间喵
  uint8_t first_run = 1; //是否是第一次运行喵
  uint16_t toggle_interval = 0;

  for (;;)
  {
    INPUT_get_state(&led_state);
    led_time_now = osKernelGetTickCount();

    if (first_run || led_state.servo_mode != led_last_mode)  //是否是第一次运行，控制方式是否发生了变化喵
    {
      led_last_mode = led_state.servo_mode;  //更新控制模式喵
      first_run = 0;  //已经完成初始化喵

      led_status = 0;
      HAL_GPIO_WritePin(GPIO_LED_GPIO_Port, GPIO_LED_Pin, GPIO_PIN_SET);

      last_led_toggle_tick = led_time_now;
    }
    
    switch (led_state.servo_mode)
    {
    case SERVO_MODE_HANDLE:
      toggle_interval = 0;
      led_status = 1;
      HAL_GPIO_WritePin(GPIO_LED_GPIO_Port, GPIO_LED_Pin, GPIO_PIN_RESET);

      break;
    case SERVO_MODE_UART:
      toggle_interval = 100;
      break;
    default:
      toggle_interval = 0;
      break;
    }

    if (toggle_interval != 0 && (uint32_t)(led_time_now - last_led_toggle_tick) >= toggle_interval)
    {
      led_status =! led_status;
      HAL_GPIO_WritePin(GPIO_LED_GPIO_Port, GPIO_LED_Pin, led_status);
      last_led_toggle_tick = led_time_now;
    }
    
    last_task_wake_time += 20;
    osDelayUntil(last_task_wake_time);  //任务周期控制喵
  }
}
/* USER CODE END Application */

