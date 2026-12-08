#ifndef INIIT_ALL_FUN_H
#define INIIT_ALL_FUN_H

/* ── P2 God 头拆分（2026-09-29）──
   本头仅保留"初始化域"声明与告警上报接口：
     通道/协议域（Channel_T/YDT 映射/收帧/升级缓冲）→ User/ChannelDef.h
     告警显示格式化                                → User/AlarmText.h
     参数访问注入                                  → Drivers/BSP/ParaAccess.h + Cparafat.h
   实现均在 InitAllFunAndPara.cpp。 */
#include "gd32f4xx.h"
#include "allpara.h"                 /* 参数 ID 词汇表（共享内核） */
#include "./BSP/alarmType.h"         /* Alarm/PriorityLevel（告警上报接口用） */
#include "ChannelDef.h"              /* 通道/协议域（P2 迁入） */

void InitALLPara(void);
uint8_t GetDisplayBattStatus(void);

/* 读取厂家名称：把主参数 SYS_FACTORY_NAME0~4(5×4字节) 按字符顺序拼成 20 字节 ASCII。
   out: 输出缓冲，建议 >=21 字节，末尾自动补 '\0'；
   outSize: 缓冲长度（<=20 时只取前 outSize-1 个字符）。 */
void SysGetFactoryName(char *out, uint8_t outSize);

void SendAlarmTrap(Alarm *palarm, PriorityLevel level);
int AlarmToString(Alarm *alarm, char *buf, int buf_len);

#define ALARM_CLASS_MAX (MAX_ALARM_TYPE + 1)

extern uint32_t acLastedTime, battLastedTime;

#endif /* INIIT_ALL_FUN_H */
