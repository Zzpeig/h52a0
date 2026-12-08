#ifndef __SNMPTASK_H
#define __SNMPTASK_H

#include "FreeRTOS.h"
#include "queue.h"
#include "./core/snmp.h"

#include "../Drivers/BSP/alarmType.h"
/* 2026-09-29 P0 解耦：不再包含 ../User/InitAllFunAndPara.h（本头文件对其零符号依赖，
   原包含构成 User?SNMP 头级双向循环，见 docs/模块结构与耦合度分析报告.md §2.4） */

// SNMP 消息结构
typedef struct
{
    uint8_t remote_ip[4];
    uint16_t remote_port;
    uint16_t data_length;
   // uint8_t snmp_data[SNMPV3_BUF_MAX];
} SNMP_Message_t;



typedef struct
{

    Alarm alarm;              // 告警结构体（直接传递）
    int alarm_no;             // 告警序号（用于显示）
    // 标准Trap专用字段
    _oid standard_trap_oid;     // coldStart / authFailure 的OID
}TrapMsg_t;



class SNMP
{
public:
    // 构造函数
    SNMP();

    // 【核心】OnTick 轮询函数（和你的TCP风格完全一样）
    void     OnTick(uint16_t port);
    

    
    void ProcessTrapQueue();
//    int SendTrap(uint8_t *data, uint16_t len, uint8_t *dest_ip, uint16_t dest_port);
//    void SendAlarmToQueue(int no, const char *time, int severity, const char *desc, const char *status);
    void SendAlarmToQueue(int no, Alarm *alarm);
    void SendStandardTrapToQueue(_oid *oid);
    void SendColdStartTrap(void);
    void SendAuthFailureTrap(void);
    /* N11：周期心跳 trap（标准 trap，自带 sysUpTime.0 + snmpTrapOID.0） */
    void SendHeartbeatTrap(void);
    void SendLinkTrap(int link_up);       // linkDown(5.3) / linkUp(5.4)，RFC 2863
   
    void Init(void);
private:
    // 私有成员（状态、缓存）
    uint8_t  m_sock;
    uint8_t  m_state;
    QueueHandle_t m_trap_queue;  // TRAP队列

   // uint8_t  m_rx_buf[SNMPV3_BUF_MAX];
};

extern SNMP *pSnmp;
























#endif
