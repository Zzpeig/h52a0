#include "BatTestLog.h"
#include <string.h>
#include "./SYSTEM/RTC/rtc.h"
#include "./BSP/ParaLog/ParaLog.h"   // G_TS_BASE_YEAR, YearToOffset

LogRecord batTestLog;

int8_t batTestLog_Init(uint32_t base_addr, uint32_t max_records)
{
    return batTestLog.LogInit(base_addr, max_records);
}

// 获取当前分钟级时间戳（基准 G_TS_BASE_YEAR，同 ParaLog/告警日志范式）
static uint16_t GetCurrentTsMin(void)
{
    DateTimeStruct dt = {0};
    uint8_t week = 0, rtc_year = 0;
    rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
    rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
    dt.year = rtc_year + 2000;

    uint32_t ts_sec = 0;
    if (DateTimeToSeconds_2000(&dt, &ts_sec))
    {
        uint32_t offset = YearToOffset(G_TS_BASE_YEAR);
        if (ts_sec >= offset)
        {
            uint32_t ts_min = (ts_sec - offset) / 60;
            if (ts_min <= 0xFFFFUL) return (uint16_t)ts_min;
        }
    }
    return 0;
}

int8_t batTestLog_Write(uint16_t recordTimeMin, uint16_t endVoltageX100,
                        uint16_t testDurationMin, uint16_t dischargeCapX10,
                        uint8_t isTestComplete)
{
    uint8_t buf[14] = {0};

    memcpy(buf + 0, &recordTimeMin,   2);
    memcpy(buf + 2, &endVoltageX100,  2);
    memcpy(buf + 4, &testDurationMin,  2);
    memcpy(buf + 6, &dischargeCapX10,  2);
    buf[8] = isTestComplete ? 1 : 0;
    // buf[9..13] 保留填 0

    return batTestLog.Log_Write(buf);
}

// 便捷封装：内部取当前时间戳后写入
int8_t batTestLog_WriteNow(uint16_t endVoltageX100, uint16_t testDurationMin,
                           uint16_t dischargeCapX10, uint8_t isTestComplete)
{
    return batTestLog_Write(GetCurrentTsMin(), endVoltageX100,
                            testDurationMin, dischargeCapX10, isTestComplete);
}

bool batTestLog_Read(uint32_t index, uint8_t *out14)
{
    if (out14 == NULL) return false;
    int8_t r = batTestLog.Log_Read(index, out14);
    return (r == 0);
}

uint32_t batTestLog_GetValidCount(void)
{
    return batTestLog.GetValidCount();
}
