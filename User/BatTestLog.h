#ifndef __BAT_TEST_LOG_H
#define __BAT_TEST_LOG_H

#include <stdint.h>
#include <stdbool.h>
#include "./BSP/LogRecord/LogRecord.h"

// 电池测试记录日志（独立 LogRecord 实例）
// 业务区 14 字节布局：
//   [0..1]  recordTimeMin    uint16  记录时间(分钟, 基准 2023-01-01, 同 ParaLog 范式)
//   [2..3]  endVoltageX100   uint16  结束电压 ×100 (单位 0.01V)
//   [4..5]  testDurationMin  uint16  测试时长(分钟)
//   [6..7]  dischargeCapX10  uint16  放电容量 ×10 (单位 0.1AH, 上限 6553.5AH)
//   [8]     isTestComplete   uint8   测试完成标志(0/1)
//   [9..13] reserved                 保留填 0
extern LogRecord batTestLog;

int8_t  batTestLog_Init(uint32_t base_addr, uint32_t max_records);
int8_t  batTestLog_Write(uint16_t recordTimeMin, uint16_t endVoltageX100,
                         uint16_t testDurationMin, uint16_t dischargeCapX10,
                         uint8_t isTestComplete);
// 便捷封装：内部自动获取当前时间戳后写入
int8_t  batTestLog_WriteNow(uint16_t endVoltageX100, uint16_t testDurationMin,
                            uint16_t dischargeCapX10, uint8_t isTestComplete);
bool    batTestLog_Read(uint32_t index, uint8_t *out14);
uint32_t batTestLog_GetValidCount(void);

#endif // __BAT_TEST_LOG_H
