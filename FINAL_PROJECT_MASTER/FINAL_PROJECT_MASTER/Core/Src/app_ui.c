/**
 * @brief ui实现软件喵
 */

#include "app_ui.h"
#include "oled.h"
#include "cmsis_os2.h"
#include "stm32f103xb.h"
#include "stm32f1xx_hal_gpio.h"
#include <stdio.h>

#define UI_TEXT_COLUMNS (OLED_WIDTH / 6)    //一行放21个字喵

//三个按键的配置喵
#define KEY_SELECT_PORT GPIOB
#define KEY_SELECT_PIN  GPIO_PIN_12
#define KEY_OK_PORT     GPIOB
#define KEY_OK_PIN      GPIO_PIN_13
#define KEY_BACK_PORT   GPIOB
#define KEY_BACK_PIN    GPIO_PIN_14

static UI_state_t ui_now_state = UI_STATE_MAIN;
static uint8_t cursor_position = 0;
static uint8_t cursor_history_position = 0; //光标位置喵
static uint8_t temperature_history = 0; //历史温度喵
static uint16_t temperature_x100 = 0;   //x100后的温度喵


/*按键状态喵*/
typedef struct 
{
    uint8_t key_candidate;  //采集到的新状态
    uint8_t key_stable; //消抖后的稳定状态
    uint32_t key_change_tick;   //变化计时喵
} UI_key_state_t;

static UI_key_state_t key_status[3] = {0}; //分别保存按键状态喵

//初始化ui喵
HAL_StatusTypeDef UI_init(void)
{
    ui_now_state = UI_STATE_MAIN;
    cursor_position = 0;
    cursor_history_position = 0U;
    temperature_x100 = 0;

    if (OLED_init() != HAL_OK)
    {
        return HAL_ERROR;
    }

    UI_draw_main_menu(1);
    return HAL_OK;
}

/*读取按键状态喵*/
static uint8_t UI_read_key_pressed(GPIO_TypeDef *port, uint16_t pin)
{
    return (HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_RESET) ? 1:0;
}

/**
 * @brief 扫描按键喵喵
 */
static uint8_t UI_scan_key(uint32_t present_time)
{
    static GPIO_TypeDef *const  key_port[3] ={KEY_SELECT_PORT, KEY_OK_PORT, KEY_BACK_PORT};
    static const uint16_t key_pin[3] = {KEY_SELECT_PIN, KEY_OK_PIN, KEY_BACK_PIN};

    uint8_t event;  //3位存储3个按键的记录事件喵
    
    for (uint8_t i = 0; i < 3; i++)
    {
        uint8_t candidate_status = UI_read_key_pressed(key_port[i], key_pin[i]);

        if (candidate_status != key_status[i].key_candidate)
        {
            key_status[i].key_candidate = candidate_status; //记录电平变化喵、
            key_status[i].key_change_tick = present_time;
        }
        else if ( (present_time - key_status[i].key_change_tick) >= 20 && key_status[i].key_stable != key_status[i].key_candidate)
        {
            //候选状态已经连续保持并且确实与旧的稳定状态不同，才承认这次状态变了喵
            key_status[i].key_stable = key_status[i].key_candidate;

            if (key_status[i].key_stable != 0)  //只在按下的时候记喵
            {
                event = event | (uint8_t)(1<<i);    //写入指定位置喵
            }
            
        }
        
    }
    
    return event;
}

/*这个是拿来在特定页数显示一整行文字的喵*/
static void UI_showline(uint8_t page, const char *text)
{
    char line[UI_TEXT_COLUMNS + 1];
    uint8_t length = 0;

    if (text != NULL)
    {
        while (text[length] != '\0' && length < UI_TEXT_COLUMNS)
        {
            line[length] = text[length];
            length++;
        }
    }

    /* 有效文字之后的列全部补空格*/
    while (length < UI_TEXT_COLUMNS)
    {
        line[length++] = ' ';
    }
    line[UI_TEXT_COLUMNS] = '\0';

    /* 从第 0 列写到第 126 列喵 */
    (void)OLED_show_string(0, page, line);
}

/**
 * @brief 格式化输出温度喵
 */
static void UI_format_temp(char* output, size_t output_size, int16_t temp_value_x100/*原始值*/)
{
    int32_t signed_value ;
    uint32_t unsigned_value;
    char sign_char = ' ';

    if ((output == NULL) || (output_size ==NULL))
    {
        return;
    }
    signed_value = temp_value_x100;

    if (signed_value < 0)
    {
        sign_char = '-';
        unsigned_value = (uint32_t)(-signed_value);
    }
    else
    {
        unsigned_value = (uint32_t)(signed_value);
    }

    snprintf(output, output_size, "TEMP:%c%lu.%02lu C",sign_char,(unsigned long)(unsigned_value/100),(unsigned long)(unsigned_value %100));
}


/**
 * @brief 主菜单之黄金回旋！！！！！！
 */
static void UI_draw_main_menu(uint8_t if_clean_screen/*这个拿来决定是否请屏喵*/)
{
    static const char *const labels[3] = 
    {
        "1 REAL TEMP",
        "2 HISTORY",
        "3 UPLOAD PC"
    };

    char line[UI_TEXT_COLUMNS + 1];

    if (if_clean_screen != 0)
    {
        (void)OLED_clean();
    }

    for (uint8_t i = 0; i < 3; i++)
    {
        snprintf(line, sizeof(line), "%c%s", (i == cursor_position) ? '>':' ', labels[i]);
        UI_showline(i*2, line);
    }
}

/**
 * @brief 这是历史功能菜单喵
 */
static void UI_draw_history_menu(void)
{
    static const char *const labels[2] = 
    {
        "1 RECORD DATA ",
        "2 READ HISTORY"
    };
    char line[UI_TEXT_COLUMNS + 1];

    OLED_clean();
    UI_showline(0, "HISTORY");

    for (uint8_t i = 0; i < 2; i++)
    {
        snprintf(line, sizeof(line), "%c%s", (i == cursor_history_position) ? '>':' ', labels[i]);
        UI_showline(2+2*i, line);
    }
}

/**
 * @brief 功能一的完整界面喵
 */
static void UI_draw_real_time(void)
{
    char temp_line[UI_TEXT_COLUMNS+1];  //温度行喵

    OLED_clean();
    UI_showline(0, "REAL TIME");

    UI_format_temp(temp_line, sizeof(temp_line), temperature_x100);
    UI_showline(2, temp_line);
    UI_showline(4, (ui_now_state == UI_STATE_REALTIME_RUN) ? "RUNNING":"PAUSED");
    UI_showline(6, "OK:STOP BACK:MENU");
}

/*这个是显示功能二三的函数喵*/
static void UI_DrawOperationPage(UI_state_t state)
{
    (void)OLED_clean();

    if (state == UI_STATE_RECORD)
    {
        UI_showline(0U, "RECORD DATA");
        UI_showline(2U, "WAIT FLASH");
        UI_showline(4U, "TEMP:--.-- C");
        UI_showline(6U, "BACK:CANCEL");
    }
    else if (state == UI_STATE_READING)
    {
        UI_showline(0U, "READ HISTORY");
        UI_showline(2U, "WAIT FLASH");
        UI_showline(4U, "LOADING....");
        UI_showline(6U, "BACK:CANCEL");
    }
    else
    {
        UI_showline(0U, "UPLOAD PC");
        UI_showline(2U, "COUNT:10");
        UI_showline(4U, "TEMP:--.-- C");
        UI_showline(6U, "BACK:CANCEL");
    }
}


/**
 * @brief  根据按键完成界面切换喵
 */
UI_action_t UI_handlekey(UI_key_t key)
{
    switch (ui_now_state)
    {
    case UI_STATE_MAIN:
        if (key == UI_KEY_SELECT)
        {
            /* 移动光标 */
            cursor_position = (uint8_t)((cursor_position + 1U) % 3U);
            UI_draw_main_menu(1);
            return UI_ACTION_NONE;
        }

        if (key == UI_KEY_OK)
        {
            if (cursor_position == 0)
            {
                /* 进入功能一：先清掉旧温度，显示等待数据。 */
                ui_now_state = UI_STATE_REALTIME_RUN;
                UI_draw_real_time();
                return UI_ACTION_REALTIME_START;
            }
            else if (cursor_position == 1)
            {
                /* 进入功能二子菜单，默认光标在录入选项。 */
                cursor_history_position = 0;
                ui_now_state = UI_STATE_HISTORY_MENU;
                UI_draw_history_menu();
                return UI_ACTION_NONE;
            }
            else
            {
                /* 进入功能三，后续由上传任务显示十秒倒计时并发送数据。 */
                ui_now_state = UI_STATE_UPLOAD;
                UI_DrawOperationPage(ui_now_state);
                return UI_ACTION_UPLOAD_START;
            }
        }

        /* 主菜单已经是最上一级，返回键不产生动作。 */
        return UI_ACTION_NONE;

    case UI_STATE_REALTIME_RUN:
        if (key == UI_KEY_OK)
        {
            /* 同一个确认键在实时界面表示暂停。 */
            ui_now_state = UI_STATE_REALTIME_PAUSE;
            UI_showline(4, "STATE:PAUSED");
            return UI_ACTION_REALTIME_PAUSE;
        }
        if (key == UI_KEY_BACK)
        {
            /* 返回主菜单，并通知业务层停止之后的温度请求。 */
            ui_now_state = UI_STATE_MAIN;
            UI_draw_main_menu(1);
            return UI_ACTION_REALTIME_EXIT;
        }
        return UI_ACTION_NONE;

    case UI_STATE_REALTIME_PAUSE:
        if (key == UI_KEY_OK)
        {
            /* 暂停时再次确认恢复运行，保留最后温度直到下一次更新。 */
            ui_now_state = UI_STATE_REALTIME_RUN;
            UI_showline(4U, "STATE:RUN   ");
            return UI_ACTION_REALTIME_RESUME;
        }
        if (key == UI_KEY_BACK)
        {
            ui_now_state = UI_STATE_MAIN;
            UI_draw_main_menu(1);
            return UI_ACTION_REALTIME_EXIT;
        }
        return UI_ACTION_NONE;

    case UI_STATE_HISTORY_MENU:
        if (key == UI_KEY_SELECT)
        {
            /* 子菜单只有录入和读取两项，选择键在 0、1 之间切换喵 */
            cursor_history_position ^= 1U;
            UI_draw_history_menu();
            return UI_ACTION_NONE;
        }
        if (key == UI_KEY_OK)
        {
            if (cursor_history_position == 0U)
            {
                ui_now_state = UI_STATE_RECORD;
                UI_DrawOperationPage(ui_now_state);
                return UI_ACTION_RECORD_START;
            }
            else
            {
                ui_now_state = UI_STATE_READING;
                UI_DrawOperationPage(ui_now_state);
                return UI_ACTION_READ_START;
            }
        }
        if (key == UI_KEY_BACK)
        {
            ui_now_state = UI_STATE_MAIN;
            UI_draw_main_menu(1);
            return UI_ACTION_NONE;
        }
        return UI_ACTION_NONE;

    case UI_STATE_RECORD:
        if (key == UI_KEY_BACK)
        {
            /* 返回功能二子菜单喵 */
            ui_now_state = UI_STATE_HISTORY_MENU;
            UI_draw_history_menu();
            return UI_ACTION_RECORD_ABORT;
        }
        return UI_ACTION_NONE;

    case UI_STATE_READING:
        if (key == UI_KEY_BACK)
        {
            ui_now_state = UI_STATE_HISTORY_MENU;
            UI_draw_history_menu();
            return UI_ACTION_READ_ABORT;
        }
        return UI_ACTION_NONE;

    case UI_STATE_UPLOAD:
        if (key == UI_KEY_BACK)
        {
            ui_now_state = UI_STATE_MAIN;
            UI_draw_main_menu(1);
            return UI_ACTION_UPLOAD_ABORT;
        }
        return UI_ACTION_NONE;

    default:
        /* 异常状态恢复到主菜单，避免界面卡在未知状态喵 */
        ui_now_state = UI_STATE_MAIN;
        UI_draw_main_menu(1);
        return UI_ACTION_NONE;
    }
}

/**
 * @brief 这个函数拿来刷新温度喵
 */
void UI_SetRealtimeTemperature(int16_t temp_x100)
{
    char temp_line[UI_TEXT_COLUMNS + 1];

    if (ui_now_state!= UI_STATE_REALTIME_RUN)
    {
        return;
    }

    temperature_x100 = temp_x100;

    UI_format_temp(temp_line, sizeof(temp_line),temperature_x100);

    //更新喵
    UI_showline(2, temp_line);
}

/**
 * @brief ui任务任务函数喵
 */
void App_UI_Run(void)
{
    uint32_t wake_tick;
    uint8_t events;

    while (UI_init() != HAL_OK)
    {
        osDelay(1000U);
    }

    wake_tick = osKernelGetTickCount();

    for (;;)
    {
        uint32_t now = osKernelGetTickCount();


        events = UI_scan_key(now);

        if ((events & 0x01U) != 0U)
        {
            (void)UI_handlekey(UI_KEY_SELECT);
        }
        if ((events & 0x02U) != 0U)
        {
            (void)UI_handlekey(UI_KEY_OK);
        }
        if ((events & 0x04U) != 0U)
        {
            (void)UI_handlekey(UI_KEY_BACK);
        }


        wake_tick += 20U;
        osDelayUntil(wake_tick);
    }
}