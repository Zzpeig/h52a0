/************************************************ 
* WKS GD32F470ZIT6核心板
* RTC 驱动代码	   
* 版本：V1.0								  
************************************************/	

#ifndef __RTC_H
#define __RTC_H

#include "./SYSTEM/sys/sys.h"

#ifdef __cplusplus
extern "C" {
#endif



// --------------- 宏定义（适配GD470 RTC范围）---------------
#define START_YEAR 2000          // 起始年份（与GD470 RTC一致）
#define END_YEAR   2099          // 结束年份（GD470 RTC最大支持）
#define SEC_PER_MIN 60           // 每分钟秒数
#define SEC_PER_HOUR 3600        // 每小时秒数
#define SEC_PER_DAY 86400        // 每天秒数
#define DAY_PER_YEAR 365         // 平年天数
#define DAY_PER_LEAP_YEAR 366    // 闰年天数

// --------------- 时间日期输入结构体 ---------------



// --------------- 时间日期输入结构体 ---------------
/**
 * @brief 时间日期结构体（输入参数，与GD470 RTC输出格式一致）
 */
typedef struct {
    uint16_t year;   /* 年份（2000~2099） */
    uint8_t  month;  /* 月份（1~12） */
    uint8_t  day;    /* 日期（1~31） */
    uint8_t  hour;   /* 小时（0~23） */
    uint8_t  minute; /* 分钟（0~59） */
    uint8_t  second; /* 秒钟（0~59） */
} DateTimeStruct;





uint8_t rtc_config(void);     /* 初始化RTC */
void rtc_get_time(uint8_t *hour, uint8_t *min, uint8_t *sec, uint8_t *ampm);    /* 获取时间 */
uint8_t rtc_set_time(uint8_t hour, uint8_t min, uint8_t sec, uint8_t ampm);     /* 设置时间 */
void rtc_get_date(uint8_t *year, uint8_t *month, uint8_t *date, uint8_t *week); /* 获取日期 */
uint8_t rtc_set_date(uint8_t year, uint8_t month, uint8_t date, uint8_t week);  /* 设置日期 */

void rtc_set_wakeup(uint8_t wksel, uint16_t cnt);                               /* 设置周期性唤醒 */
uint8_t rtc_get_week(uint16_t year, uint8_t month, uint8_t day);                /* 获取星期 */
void rtc_set_alarma(uint8_t week, uint8_t hour, uint8_t min, uint8_t sec);      /* 设置闹钟 */


bool DateTimeToSeconds_2000(DateTimeStruct *dt, uint32_t *seconds);
void SecondsToDateTime_2000(uint32_t seconds, DateTimeStruct *dt);

#ifdef __cplusplus
}
#endif

#endif


