#ifndef __ALARM_TEXT_H
#define __ALARM_TEXT_H

/* ── P2 God 头拆分（2026-09-29）：告警显示格式化函数 ──
   定义于 MenuActive.cpp；供告警页面（MenuActive/AlarmConfig）取显示文本。 */
#include "./BSP/alarmType.h"   /* Alarm */

uint8_t **ShowTimeText(uint32_t date_time);
uint8_t **ChangeAlarmNumText(Alarm *pAlarm);
uint8_t **ShowAlarmStatu(Alarm *pAlarm);

#endif /* __ALARM_TEXT_H */
