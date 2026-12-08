#ifndef __RUNMON_H
#define __RUNMON_H

#include <stdint.h>
#include <stdbool.h>
#include "./BSP/LogRecord/LogRecord.h"
#include "../ParaAccess.h"   /* P2 参数访问注入 */

// ── 值类型枚举 ──
typedef enum {
    MON_TYPE_INT16  = 0,
    MON_TYPE_UINT16 = 1,
    MON_TYPE_INT32  = 2,
    MON_TYPE_UINT32 = 3,
	  MON_TYPE_UINT8  = 4,   // 新增
} MonValueType;

// ── 周期监控变量条目 ──
typedef struct {
    uint8_t       id;
    uint8_t       enabled;
    void         *addr;
    MonValueType  type;
} MonVarEntry;

// ── 事件监控条目 ──
typedef struct {
    uint8_t       id;
    uint8_t       enabled;
    void         *addr;
    MonValueType  type;
    uint32_t      last_value;
} EventMonEntry;

// ── 统一记录结构体（周期 + 事件共用） ──
typedef struct {
    uint8_t  mon_id;
    uint32_t value;
    uint16_t seq;
    uint32_t ts_min;
    uint8_t  rec_type;      // 0=周期, 1=事件
    uint8_t  val_type;      // MonValueType
    uint8_t  source;        // 事件来源: 0=用户主动, 1=自动/休眠
} RunMonRecord;

// ── 全局实例 ──
extern LogRecord      runLog;
extern LogRecord      eventLog;

// ── 监视变量表 ──
extern MonVarEntry    g_monVarTable[];
extern EventMonEntry  g_eventMonTable[];
extern const uint8_t  g_monVarCount;
extern const uint8_t  g_eventMonCount;

// ── 采样间隔配置 ──
#define DEFAULT_SAMPLE_INTERVAL_S  30
extern uint16_t g_sample_interval_s;
extern uint16_t g_sample_seq;

// ── info 字节打包/解包 ──
#define REC_TYPE_PERIODIC  0
#define REC_TYPE_EVENT     1
#define RM_PACK_INFO(rt, vt)       ((((rt)&0x01)<<7) | (((vt)&0x07)<<4))
#define RM_PACK_INFO_SRC(rt, vt, src) ((((rt)&0x01)<<7) | (((vt)&0x07)<<4) | (((src)&0x01)<<3))
#define RM_UNPACK_RECTYPE(info)    (((info)>>7)&0x01)
#define RM_UNPACK_VALTYPE(info)    (((info)>>4)&0x07)
#define RM_UNPACK_SRCTYPE(info)    (((info)>>3)&0x01)

// ── 事件来源常量 ──
#define EVENT_SRC_USER  0   // 用户主动（UI / 远程指令）
#define EVENT_SRC_AUTO  1   // 自动（休眠逻辑）

// ── 模块类型常量（与 canruleln.h 中的 SystemType 对齐） ──
#define MOD_TYPE_ACDC   2   // 整流模块
#define MOD_TYPE_PVDC   3   // 光伏模块

// ── API ──
int8_t  runLog_Init(uint32_t base_addr, uint32_t max_records);
int8_t  runLog_Write(uint8_t mon_id, uint32_t val, uint16_t seq,
                     uint32_t ts_min, uint8_t rec_type, uint8_t val_type);
bool    runLog_Read(uint32_t index, RunMonRecord *record);
uint32_t runLog_GetCount(void);

int8_t  eventLog_Init(uint32_t base_addr, uint32_t max_records);
int8_t  eventLog_Write(uint8_t mon_id, uint32_t val, uint16_t seq,
                        uint32_t ts_min, uint8_t rec_type, uint8_t val_type);
bool    eventLog_Read(uint32_t index, RunMonRecord *record);
uint32_t eventLog_GetCount(void);

void    tickRunMonCountdown(void);
void    tickEventMonCheck(void);
uint32_t getCurrentTsMin(void);

// ── 模块开关机事件接口 ──
void    recordModuleOnOffEvent(uint8_t modType, uint8_t idx,
                               uint8_t onoff, uint8_t source);
int8_t  eventLog_WriteSrc(uint8_t mon_id, uint32_t val, uint16_t seq,
                           uint32_t ts_min, uint8_t rec_type, uint8_t val_type,
                           uint8_t source);

// ── 休眠防振荡事件记录 ──
void    recordSleepSkipEvent(uint16_t currentRatio, uint16_t postRatio);

// ── CAN 总线错误事件记录（CAN IRQ 生产 → getAdTask 消费） ──
#define EVENT_MON_CAN_BUS_ERR  6
void    recordCanBusError(uint8_t port, uint8_t err);

// ── 配电单元过流阈值(3005H)同步失败事件（编排层 SyncJinGuiShadowFromPdu 直接写入） ──
// value 编码：bit31-28=unit(0~11→1#~12#) | bit27-14=readback(读回值 0.01A) | bit13-0=setpoint(设定值 0.01A)
//   显示端 MenuActive.cpp 的 ShowEventLog() 会格式化成 "9# 0.00A->63.00A"
// 说明：记录"设置动作触发"与该路"离线->在线"自动对齐两类同步失败（见 JinGuiSwitch 的 s_ocNeedLog）
#define EVENT_MON_PDU_OC_SYNC_FAIL  7
void    recordOcSyncFailEvent(uint8_t unit, uint16_t readback, uint16_t setpoint);

void loadMonEnFromFlash(void);
void syncEventMonLastValues(void);
void setMonVarEn(uint8_t idx, uint8_t en);
void setEventMonEn(uint8_t idx, uint8_t en);
/* P2 参数访问注入：运行/事件使能与采样间隔的持久化经此回调（User 层桥接参数系统） */
void RunMon_SetParaAccess(PfnParaGet getFn, PfnParaSet setFn);
//void saveSampleInterval(void);

uint32_t runLog_GetValidCount(void);
uint32_t eventLog_GetValidCount(void);

// ── 通信状态全局变量 ──
extern uint8_t  g_rs485_comm_status;
extern uint8_t  g_can_comm_status;
extern volatile uint8_t g_rs485_data_flag;
extern volatile uint8_t g_can_data_flag;

#endif
