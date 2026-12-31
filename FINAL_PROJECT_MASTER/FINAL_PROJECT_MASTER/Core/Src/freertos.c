/* USER CODE BEGIN Header */

/* USER CODE END Header */

#include "FreeRTOS.h"
#include "task.h"
#include "main.h"

/* USER CODE BEGIN Includes */
#include "app_ui.h"    /* UI_init/UI_handlekey/UI_SetRealtimeTemperature */
#include "oled.h"      /* 在线程中直接更新录入、读取和上传页面 */
#include "can_temp.h"  /* MCP2515 温度请求和两字节温度协议 */
#include "temp_log.h"  /* W25Q64 温度日志 */
#include "cmsis_os2.h" /* osThread/osMessageQueue/osMutex/osDelay */
#include <stdio.h>     /* snprintf */
#include <string.h>    /* strlen */
/* USER CODE END Includes */

/* USER CODE BEGIN PTD */

/* CAN 任务交给 UI 任务的一次有效温度。 */
typedef struct
{
    int16_t temperature_x100; /* 有符号温度，单位 0.01 摄氏度 */
} TempResponse_t;

/* UI 任务内部的后台业务模式。 */
typedef enum
{
    APP_IDLE = 0,        /* 没有正在执行的周期业务 */
    APP_REALTIME,        /* 功能一：每秒请求并显示温度 */
    APP_REALTIME_PAUSED, /* 功能一暂停，不发送新请求 */
    APP_RECORD,          /* 功能二：每秒保存一条，共五条 */
    APP_RECORD_DONE,     /* 五条保存完毕，等待断电 */
    APP_UPLOAD           /* 功能三：每秒向电脑发送一条，共十条 */
} AppMode_t;

/* USER CODE END PTD */

/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* USER CODE BEGIN Variables */

extern SPI_HandleTypeDef hspi1;
extern UART_HandleTypeDef huart1;

static osThreadId_t can_task_handle;

/* UI 和 CAN 任务之间的两个消息队列。 */
static osMessageQueueId_t q_temp_req; /* UI -> CAN：一个字节测温请求 */
static osMessageQueueId_t q_temp_rsp; /* CAN -> UI：一次有效温度 */

/* 保护 MCP2515 与 W25Q64 共用的 SPI1。 */
static osMutexId_t spi_bus_mutex;

static const osThreadAttr_t can_task_attr =
{
    .name = "can_task",
    .stack_size = 1024U,
    .priority = (osPriority_t)osPriorityAboveNormal
};

/*
 * SPI 互斥锁启用优先级继承
 */
static const osMutexAttr_t spi_mutex_attr =
{
    .name = "spiBus",
    .attr_bits = osMutexPrioInherit
};

/* UI 任务独占的业务状态；CAN 任务不会直接修改这些变量。 */
static AppMode_t app_mode = APP_IDLE;
static uint8_t temp_pending;    /* 1：当前有一次测温请求等待应答 */
static uint32_t next_tick;      /* 下一次一秒动作的 FreeRTOS tick */
static uint32_t temp_deadline;  /* 当前测温请求的 200 ms 截止时刻 */
static uint8_t saved_count;     /* 功能二已经成功写入 Flash 的条数 */
static uint8_t upload_left;     /* 功能三还可以成功上传的条数 */

/* USER CODE END Variables */

/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

/* USER CODE BEGIN Application */

/**
 * @brief  在 OLED 指定页显示固定 21 字符宽的文本喵
 */
static void app_showline(uint8_t page, const char *text)
{
    char line[22];
    uint8_t n = 0U;

    while ((text != NULL) && (text[n] != '\0') && (n < 21U))
    {
        line[n] = text[n];
        n++;
    }

    while (n < 21U)
    {
        line[n++] = ' ';
    }
    line[21] = '\0';

    (void)OLED_show_string(0U, page, line);
}

/**
 * @brief  把 x100 温度格式化成带两位小数的 ASCII 字符串喵
 */
static void app_format_temp(char *out, size_t size, int16_t temp_x100)
{
    int32_t value = temp_x100;
    uint32_t magnitude;
    const char *sign = "";

    if (value < 0)
    {
        sign = "-";
        magnitude = (uint32_t)(-value);
    }
    else
    {
        magnitude = (uint32_t)value;
    }

    (void)snprintf(out, size, "%s%lu.%02lu C", sign,(unsigned long)(magnitude / 100U),(unsigned long)(magnitude % 100U));
}

/**
 * @brief  CAN 任务入口喵
 */
static void start_can_task(void *argument)
{
    uint8_t request_marker;
    TempResponse_t response;
    HAL_StatusTypeDef status;

    (void)argument;

    /* MCP2515 初始化占用 SPI1，必须持锁! */
    for (;;)
    {
        osMutexAcquire(spi_bus_mutex, osWaitForever);
        status = CAN_TEMP_init(&hspi1);
        osMutexRelease(spi_bus_mutex);

        if (status == HAL_OK)
        {
            break;
        }
        osDelay(1000U);
    }

    for (;;)
    {
        if (osMessageQueueGet(q_temp_req, &request_marker, NULL, 10U) == osOK)
        {
            osMutexAcquire(spi_bus_mutex, osWaitForever);
            (void)CAN_TEMP_request(&hspi1);
            osMutexRelease(spi_bus_mutex);
        }

        /* 包含多次 SPI 寄存器访问 */
        osMutexAcquire(spi_bus_mutex, osWaitForever);
        status = CAN_TEMP_receive(&hspi1, &response.temperature_x100);
        osMutexRelease(spi_bus_mutex);

        /* HAL_BUSY 表示还没有应答；HAL_ERROR 是无效帧喵 */
        if (status == HAL_OK)
        {
            /* 非阻塞交给 UI喵 */
            (void)osMessageQueuePut(q_temp_rsp, &response, 0U, 0U);
        }

        osDelay(2U);
    }
}

/**
 * @brief  从本地W25Q64读取五条历史并显示
 */
static void app_read_history(void)
{
    int16_t values[5];
    char value[22];
    char line[22];
    uint8_t i;
    uint8_t ok = 1U;

    osMutexAcquire(spi_bus_mutex, osWaitForever);
    for (i = 0U; i < 5U; i++)
    {
        if (TEMPLOG_read(&hspi1, i, &values[i]) != HAL_OK)
        {
            ok = 0;
            break;
        }
    }
    osMutexRelease(spi_bus_mutex);

    (void)OLED_clean();
    app_showline(0U, "HISTORY");

    if (ok == 0U)
    {
        app_showline(2U, "READ ERROR");
        return;
    }

    /* 第 1~5 页依次显示索引 0~4喵 */
    for (i = 0U; i < 5U; i++)
    {
        app_format_temp(value, sizeof(value), values[i]);
        (void)snprintf(line, sizeof(line), "%u:%s",(unsigned)(i + 1U), value);
        app_showline((uint8_t)(i + 1), line);
    }
}

/**
 * @brief  处理 UI 状态机返回的动作码
 */
void App_OnUiAction(UI_action_t action)
{
    uint32_t now = osKernelGetTickCount();
    HAL_StatusTypeDef status;

    switch (action)
    {
    case UI_ACTION_REALTIME_START:
    case UI_ACTION_REALTIME_RESUME:
        app_mode = APP_REALTIME;
        temp_pending = 0U;
        next_tick = now; /* 进入或恢复后立即请求一次 */
        break;

    case UI_ACTION_REALTIME_PAUSE:
        app_mode = APP_REALTIME_PAUSED;
        temp_pending = 0U;
        break;

    case UI_ACTION_REALTIME_EXIT:
        app_mode = APP_IDLE;
        temp_pending = 0U;
        break;

    case UI_ACTION_RECORD_START:
        /* 新的一轮录入开始前擦除旧日志，成功后倒计时才启动 */
        osMutexAcquire(spi_bus_mutex, osWaitForever);
        status = TEMPLOG_format(&hspi1);
        osMutexRelease(spi_bus_mutex);

        if (status == HAL_OK)
        {
            app_mode = APP_RECORD;
            saved_count = 0U;
            temp_pending = 0U;
            next_tick = now + 1000U;
            app_showline(2U, "COUNT:5");
            app_showline(4U, "TEMP:--.-- C");
        }
        else
        {
            app_mode = APP_IDLE;
            app_showline(2U, "FLASH ERROR");
        }
        break;

    case UI_ACTION_RECORD_ABORT:
        app_mode = APP_IDLE;
        temp_pending = 0U;
        break;

    case UI_ACTION_READ_START:
        app_read_history();
        break;

    case UI_ACTION_READ_ABORT:
        app_mode = APP_IDLE;
        break;

    case UI_ACTION_UPLOAD_START:
        upload_left = 10;
        temp_pending = 0;
        app_mode = APP_UPLOAD;
        next_tick = now + 1000U;
        app_showline(2U, "COUNT:10");
        break;

    case UI_ACTION_UPLOAD_ABORT:
        app_mode = APP_IDLE;
        temp_pending = 0;
        break;

    default:
        break;
    }
}

/**
 * @brief  UI 任务每 20 ms 调用一次喵
 */
void App_OnUiTick(uint32_t now)
{
    TempResponse_t response;
    char value[22];
    char line[22];
    uint8_t req_marker = 1;
    uint8_t active = (app_mode == APP_REALTIME || app_mode == APP_RECORD ||app_mode == APP_UPLOAD) ? 1: 0;
    uint8_t got_temp = 0;
    int16_t temp_x100 = 0;

    /* 取走 CAN结果 */
    while ((active != 0U) &&(osMessageQueueGet(q_temp_rsp, &response, NULL, 0) == osOK))
    {
        if (temp_pending != 0)
        {
            temp_pending = 0;
            got_temp = 1;
            temp_x100 = response.temperature_x100;
        }
    }

    /* 到采样时刻且没有未完成请求时，通知 can_task 请求一次温度。 */
    if ((active != 0U) && (temp_pending == 0U) && (got_temp == 0U) &&
        ((int32_t)(now - next_tick) >= 0))
    {
        if (osMessageQueuePut(q_temp_req, &req_marker, 0, 0) == osOK)
        {
            temp_pending = 1U;
            temp_deadline = now + 200U;
        }
    }

    /* 请求超过 200 ms 未收到应答，重新投递一次请求。 */
    if ((active != 0U) && (temp_pending != 0U) &&
        ((int32_t)(now - temp_deadline) >= 0))
    {
        (void)osMessageQueuePut(q_temp_req, &req_marker, 0, 0);
        temp_deadline = now + 200;
    }

    if (got_temp == 0)
    {
        return;
    }

    if (app_mode == APP_REALTIME)
    {
        /* 功能一：更新实时温度，下一秒再请求 */
        UI_SetRealtimeTemperature(temp_x100);
        next_tick = now + 1000;
    }
    else if (app_mode == APP_RECORD)
    {
        HAL_StatusTypeDef status;

        /* 功能二：写入 */
        osMutexAcquire(spi_bus_mutex, osWaitForever);
        status = TEMPLOG_save(&hspi1, temp_x100);
        osMutexRelease(spi_bus_mutex);

        if (status == HAL_OK)
        {
            saved_count++;
        }

        app_format_temp(value, sizeof(value), temp_x100);
        (void)snprintf(line, sizeof(line), "TEMP:%s", value);
        app_showline(4, line);

        if (saved_count >= 5U)
        {
            app_mode = APP_RECORD_DONE;
            app_showline(2, "SAVE OK");
        }
        else
        {
            (void)snprintf(line, sizeof(line), "COUNT:%u",(unsigned)(5U - saved_count));
            app_showline(2, line);
        }
        next_tick = now + 1000U;
    }
    else if (app_mode == APP_UPLOAD)
    {
        /*只有串口发送成功才减少剩余条数 */
        app_format_temp(value, sizeof(value), temp_x100);
        (void)snprintf(line, sizeof(line), "TEMP=%s\r\n", value);

        if (HAL_UART_Transmit(&huart1, (uint8_t *)line,(uint16_t)strlen(line), 100U) == HAL_OK)
        {
            upload_left--;

            (void)snprintf(line, sizeof(line), "COUNT:%u",(unsigned)upload_left);
            app_showline(2U, line);

            (void)snprintf(line, sizeof(line), "TEMP:%s", value);
            app_showline(4U, line);

            if (upload_left == 0U)
            {
                app_mode = APP_IDLE;
                temp_pending = 0U;

                /* 借用返回键回到主菜单，忽略本次返回的动作码。 */
                (void)UI_handlekey(UI_KEY_BACK);
                return;
            }
        }
        next_tick = now + 1000;
    }
}

/**
 * @brief  创建互斥锁+两个温度消息队列和can_task喵
 */
osStatus_t App_FreeRTOS_Init(void)
{
    /* 先创建互斥锁，CAN 任务开始运行后即可立即使用*/
    spi_bus_mutex = osMutexNew(&spi_mutex_attr);
    if (spi_bus_mutex == NULL)
    {
        return osErrorResource;
    }

    /* 请求只需要一字节占位；应答结构只保存一个 int16_t 温度。 */
    q_temp_req = osMessageQueueNew(4U, sizeof(uint8_t), NULL);
    q_temp_rsp = osMessageQueueNew(4U, sizeof(TempResponse_t), NULL);

    if ((q_temp_req == NULL) || (q_temp_rsp == NULL))
    {
        return osErrorResource;
    }

    can_task_handle = osThreadNew(start_can_task, NULL, &can_task_attr);
    if (can_task_handle == NULL)
    {
        return osErrorResource;
    }

    return osOK;
}

/**
 * @brief  CubeMXdefaultTask入口喵
 */
void start_ui_task(void *argument)
{
    (void)argument;

    osMutexAcquire(spi_bus_mutex, osWaitForever);
    (void)TEMPLOG_init(&hspi1);
    osMutexRelease(spi_bus_mutex);
    App_UI_Run();
}

/* USER CODE END Application */
