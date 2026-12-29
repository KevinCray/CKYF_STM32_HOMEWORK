/**
 * @brief 这个是实现ui设计的app应用喵
 */
#ifndef _APP_UI_H_
#define _APP_UI_H_

#include "stm32f1xx_hal.h"

typedef enum 
{
    UI_KEY_SELECT = 0, //移动光标喵
    UI_KEY_OK,  //确认喵
    UI_KEY_BACK //返回喵
}   UI_key_t;

typedef enum
{
    UI_STATE_MAIN = 0,  //处于主菜单喵
    UI_STATE_REALTIME_RUN,  //实时温度采集喵
    UI_STATE_REALTIME_PAUSE,    //采集停止喵
    UI_STATE_HISTORY_MENU,   // 功能二子菜单喵
    UI_STATE_RECORD,         // 功能二录入界面喵
    UI_STATE_READING,     //功能二进入读取界面喵
    UI_STATE_UPLOAD          // 功能三进入电脑上传界面喵
} UI_state_t;

/*菜单动作码喵——接到什么就显示什么*/
typedef enum
{
    UI_ACTION_NONE = 0,          //未改变业务喵
    UI_ACTION_REALTIME_START, //进入功能一喵
    UI_ACTION_REALTIME_PAUSE,    // 暂停功能一喵
    UI_ACTION_REALTIME_RESUME, //恢复功能一喵
    UI_ACTION_REALTIME_EXIT,     //退出功能一喵
    UI_ACTION_RECORD_START,     //开始温度保存喵
    UI_ACTION_RECORD_ABORT,      //退出录入喵
    UI_ACTION_READ_START,        //开始读取本地历史喵
    UI_ACTION_READ_ABORT,        
    UI_ACTION_UPLOAD_START,      // 开始十秒串口上传喵
    UI_ACTION_UPLOAD_ABORT       //取消上传喵
} UI_action_t;

void UI_SetRealtimeTemperature(int16_t temp_x100);
UI_action_t UI_handlekey(UI_key_t key);   
static void UI_DrawOperationPage(UI_state_t state);
static void UI_draw_real_time(void);
static void UI_draw_history_menu(void);
static void UI_draw_main_menu(uint8_t if_clean_screen/*这个拿来决定是否请屏喵*/);
static void UI_format_temp(char* output, size_t output_size, int16_t temp_value_x100/*原始值*/);
static void UI_showline(uint8_t page, const char *text);
static uint8_t UI_scan_key(uint32_t present_time);
HAL_StatusTypeDef UI_init(void);
void App_UI_Run(void);

#endif