#include "./BSP/RunMon/RunMon.h"
#include "./BSP/GeneralData.h"
#include "./SYSTEM/RTC/rtc.h"
/* 2026-09-29 P1 解耦：删除 BSP→User 反向包含（PbBatteryManager.h）。
   g_eventMonTable[0] 的电池工作状态地址改由 User 层（InitCAN）直接注入。 */
#include <string.h>
/* 2026-09-29 P2 解耦：参数读写改经 RunMon_SetParaAccess() 注入（ParaAccess.h），
   本模块不再依赖 PARAFAT；allpara.h 仅作参数 ID 词汇表（共享内核）。 */
#include "allpara.h"

/* ── P2 参数访问注入（2026-09-29）──
   运行/事件使能与采样间隔的持久化经此回调（User 层桥接参数系统）。
   未注册时：loadMonEnFromFlash 视为读失败（走默认值），setEn 不持久化。 */
static PfnParaGet s_fnParaGet = NULL;
static PfnParaSet s_fnParaSet = NULL;
void RunMon_SetParaAccess(PfnParaGet getFn, PfnParaSet setFn)
{
    s_fnParaGet = getFn;
    s_fnParaSet = setFn;
}

// ========== 全局实例 ==========
LogRecord runLog;
LogRecord eventLog;

//uint8_t  g_monVarCount;
//uint8_t  g_eventMonCount;

// ========== 通信状态变量 ==========
uint8_t  g_rs485_comm_status = 1;       // 0=异常, 1=正常
uint8_t  g_can_comm_status   = 1;
volatile uint8_t g_rs485_data_flag = 0;
volatile uint8_t g_can_data_flag   = 0;

// ========== 模块开关机事件环形缓冲（CanTask 生产 → getAdTask 消费） ==========
#define MAX_PENDING_MOD_EVENTS 4

typedef struct {
    uint8_t mon_id;    // 1=整流, 2=光伏
    uint8_t mod_idx;   // 0~31
    uint8_t onoff;     // 0=开机, 1=关机
    uint8_t source;    // EVENT_SRC_USER / EVENT_SRC_AUTO
} PendingModEvent;

static PendingModEvent g_pendingModEvents[MAX_PENDING_MOD_EVENTS];
static volatile uint8_t g_pendingModWrIdx = 0;
static volatile uint8_t g_pendingModRdIdx = 0;

// ========== 采样配置 ==========
uint16_t g_sample_interval_s = DEFAULT_SAMPLE_INTERVAL_S;
uint16_t g_sample_seq        = 0;

// ========== 周期监控变量表（50 个，前 5 个默认启用） ==========
MonVarEntry g_monVarTable[] = {
    { 0, 1, (void *)&BattVolt,                   MON_TYPE_UINT16 },
    { 1, 1, (void *)&BaseBattI1,                 MON_TYPE_INT16  },
    { 2, 1, (void *)&BaseBattI2,                 MON_TYPE_INT16  },
    { 3, 1, (void *)&gRecMange->totalModuleCurr, MON_TYPE_UINT16 },
    { 4, 1, (void *)&gPvMange->totalModuleCurr,  MON_TYPE_UINT16 },
    // id 5~49 默认 disabled
};

const uint8_t g_monVarCount = sizeof(g_monVarTable) / sizeof(g_monVarTable[0]);

// ========== 事件监控表（5 条） ==========
// mon_id 1,2 由 CAN 层 recordModuleOnOffEvent() 直接注入（addr=NULL 跳过轮询），enabled 控制是否记录
EventMonEntry g_eventMonTable[] = {
    { 0, 1, NULL,                                        MON_TYPE_UINT8,  0 },  // 电池工作状态：地址由 User 层注入（InitCAN → g_eventMonTable[0].addr）
    { 1, 0, NULL,                                        MON_TYPE_UINT8,  0 },  // 整流开关机(CAN注入)
    { 2, 0, NULL,                                        MON_TYPE_UINT8,  0 },  // 光伏开关机(CAN注入)
    { 3, 1, (void *)&g_rs485_comm_status,                MON_TYPE_UINT8,  1 },
    { 4, 1, (void *)&g_can_comm_status,                  MON_TYPE_UINT8,  1 },
    { 5, 0, NULL,                                        MON_TYPE_UINT32, 0 },  // 休眠防振荡跳过(CAN注入)
    { 6, 1, NULL,                                        MON_TYPE_UINT32, 0 },  // CAN总线错误(CAN注入)
    { 7, 1, NULL,                                        MON_TYPE_UINT32, 0 },  // 配电单元过流阈值同步失败(编排层注入)
};

const uint8_t g_eventMonCount = sizeof(g_eventMonTable) / sizeof(g_eventMonTable[0]);

// ========== 取值辅助 ==========
static uint32_t readVarValue(void *addr, MonValueType type)
{
    switch (type) {
        case MON_TYPE_INT16:  return (uint32_t)(int32_t)*(int16_t *)addr;
        case MON_TYPE_UINT16: return (uint32_t)*(uint16_t *)addr;
        case MON_TYPE_INT32:  return (uint32_t)*(int32_t *)addr;
			  case MON_TYPE_UINT8:  return (uint32_t)*(uint8_t *)addr;   // 新增
        default:              return *(uint32_t *)addr;
    }
}

// ========== 时间戳获取（同 ParaLog 逻辑，以 2000 为基点分钟） ==========
uint32_t getCurrentTsMin(void)
{
    DateTimeStruct dt = {0};
    uint8_t week = 0, rtc_year = 0;
    rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
    rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
    dt.year = rtc_year + 2000;

    uint32_t ts_sec;
    if (DateTimeToSeconds_2000(&dt, &ts_sec))
        return ts_sec / 60;
    return 0;
}

// ========== 序列化/反序列化 ==========

// ── 通用写入 ──
static int8_t rmLog_Write(LogRecord *log, uint8_t mon_id, uint32_t val, uint16_t seq,
                           uint32_t ts_min, uint8_t rec_type, uint8_t val_type)
{
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));

    buf[1] = mon_id;
    memcpy(&buf[2], &val, 4);
    buf[6]  = (uint8_t)(seq);
    buf[7]  = (uint8_t)(seq >> 8);
    // buf[8-9]: reserved (0)
    buf[10] = (uint8_t)(ts_min);
    buf[11] = (uint8_t)(ts_min >> 8);
    buf[12] = (uint8_t)(ts_min >> 16);
    buf[13] = RM_PACK_INFO(rec_type, val_type);

    return log->Log_Write(buf);
}

// ── 通用读取 ──
static bool rmLog_Read(LogRecord *log, uint32_t index, RunMonRecord *record)
{
    if (record == NULL) return false;

    uint8_t buf[16];
    if (log->Log_Read(index, buf) != LOG_READ_OK) return false;

    record->mon_id   = buf[1];
    record->value    = *(uint32_t *)&buf[2];
    record->seq      = (uint16_t)buf[6] | ((uint16_t)buf[7] << 8);
    record->ts_min   = (uint32_t)buf[10]
                     | ((uint32_t)buf[11] << 8)
                     | ((uint32_t)buf[12] << 16);
    record->rec_type = RM_UNPACK_RECTYPE(buf[13]);
    record->val_type = RM_UNPACK_VALTYPE(buf[13]);
    record->source   = RM_UNPACK_SRCTYPE(buf[13]);
    return true;
}

// ========== 模块开关机事件：入环形缓冲（CanTask 调用） ==========

void recordModuleOnOffEvent(uint8_t modType, uint8_t idx,
                             uint8_t onoff, uint8_t source)
{
    uint8_t mon_id = (modType == MOD_TYPE_ACDC) ? 1 : 2;
    if (!g_eventMonTable[mon_id].enabled) return;  // 事件未启用，跳过
    uint8_t next = (g_pendingModWrIdx + 1) % MAX_PENDING_MOD_EVENTS;
    if (next == g_pendingModRdIdx) return; // buffer 满，丢弃
    g_pendingModEvents[g_pendingModWrIdx].mon_id  = mon_id;
    g_pendingModEvents[g_pendingModWrIdx].mod_idx = idx;
    g_pendingModEvents[g_pendingModWrIdx].onoff   = onoff;
    g_pendingModEvents[g_pendingModWrIdx].source  = source;
    g_pendingModWrIdx = next;
}

// ========== CAN 总线错误事件：入环形缓冲（CAN IRQ 调用，ISR 上下文） ==========

#define MAX_PENDING_CAN_ERR 4

typedef struct {
    uint8_t  port;   // 0=CAN0, 1=CAN1
    uint8_t  err;    // can_error_enum 0~7
} PendingCanErr;

static PendingCanErr g_pendingCanErr[MAX_PENDING_CAN_ERR];
static volatile uint8_t g_pendingCanErrWrIdx = 0;
static volatile uint8_t g_pendingCanErrRdIdx = 0;

void recordCanBusError(uint8_t port, uint8_t err)
{
    if (!g_eventMonTable[EVENT_MON_CAN_BUS_ERR].enabled) return;  // 事件未启用，跳过
    uint8_t next = (g_pendingCanErrWrIdx + 1) % MAX_PENDING_CAN_ERR;
    if (next == g_pendingCanErrRdIdx) return; // buffer 满，丢弃
    g_pendingCanErr[g_pendingCanErrWrIdx].port = port;
    g_pendingCanErr[g_pendingCanErrWrIdx].err  = err;
    g_pendingCanErrWrIdx = next;
}

// ========== 带 source 参数的事件写入（内部使用） ==========

int8_t eventLog_WriteSrc(uint8_t mon_id, uint32_t val, uint16_t seq,
                          uint32_t ts_min, uint8_t rec_type, uint8_t val_type,
                          uint8_t source)
{
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));
    buf[1] = mon_id;
    memcpy(&buf[2], &val, 4);
    buf[6]  = (uint8_t)(seq);
    buf[7]  = (uint8_t)(seq >> 8);
    buf[10] = (uint8_t)(ts_min);
    buf[11] = (uint8_t)(ts_min >> 8);
    buf[12] = (uint8_t)(ts_min >> 16);
    buf[13] = RM_PACK_INFO_SRC(rec_type, val_type, source);
    return eventLog.Log_Write(buf);
}

// ========== runLog API ==========

int8_t runLog_Init(uint32_t base_addr, uint32_t max_records)
{
    return runLog.LogInit(base_addr, max_records);
}

int8_t runLog_Write(uint8_t mon_id, uint32_t val, uint16_t seq,
                     uint32_t ts_min, uint8_t rec_type, uint8_t val_type)
{
    return rmLog_Write(&runLog, mon_id, val, seq, ts_min, rec_type, val_type);
}

bool runLog_Read(uint32_t index, RunMonRecord *record)
{
    return rmLog_Read(&runLog, index, record);
}

uint32_t runLog_GetCount(void)
{
    return runLog.GetLogNum();
}

// ========== eventLog API ==========

int8_t eventLog_Init(uint32_t base_addr, uint32_t max_records)
{
    return eventLog.LogInit(base_addr, max_records);
}

int8_t eventLog_Write(uint8_t mon_id, uint32_t val, uint16_t seq,
                        uint32_t ts_min, uint8_t rec_type, uint8_t val_type)
{
    return rmLog_Write(&eventLog, mon_id, val, seq, ts_min, rec_type, val_type);
}

bool eventLog_Read(uint32_t index, RunMonRecord *record)
{
    return rmLog_Read(&eventLog, index, record);
}

uint32_t eventLog_GetCount(void)
{
    return eventLog.GetLogNum();
}

// ========== 周期采样 ==========

void tickRunMonCountdown(void)
{
    static uint16_t countdown = 0;

    if (countdown > 0) {
        countdown--;
        return;
    }
    countdown = g_sample_interval_s;

    uint32_t ts_min = getCurrentTsMin();
    uint16_t seq    = ++g_sample_seq;

    for (uint8_t i = 0; i < g_monVarCount; i++) {
        if (!g_monVarTable[i].enabled) continue;
        uint32_t val = readVarValue(g_monVarTable[i].addr, g_monVarTable[i].type);
        runLog_Write(i, val, seq, ts_min, REC_TYPE_PERIODIC, g_monVarTable[i].type);
    }
}

// ========== 事件检测 ==========

void tickEventMonCheck(void)
{
    static uint16_t event_seq = 0;
    static uint16_t rs485_timeout = 0;
    static uint16_t can_timeout   = 0;
    static bool    rs485_connected = false;  // 曾经建立过连接
    static bool    can_connected   = false;
    static uint8_t skip_cnt = 10;           // 上电后跳过前10次检测（10秒），等电池状态机完成初始化

    #define COMM_TIMEOUT_S  10   // 10 秒超时阈值

    // ── 1. 通信超时看门狗 ──
    if (g_rs485_data_flag) {
        rs485_timeout = 0;
        g_rs485_data_flag = 0;
        rs485_connected = true;
        g_rs485_comm_status = 1;
    } else {
        if (rs485_timeout < COMM_TIMEOUT_S) rs485_timeout++;
        if (rs485_timeout >= COMM_TIMEOUT_S && rs485_connected) g_rs485_comm_status = 0;
    }

    if (g_can_data_flag) {
        can_timeout = 0;
        g_can_data_flag = 0;
        can_connected = true;
        g_can_comm_status = 1;
    } else {
        if (can_timeout < COMM_TIMEOUT_S) can_timeout++;
        if (can_timeout >= COMM_TIMEOUT_S && can_connected) g_can_comm_status = 0;
    }

    // ── 2. 消费待处理模块事件（CanTask 投递） ──
    while (g_pendingModRdIdx != g_pendingModWrIdx) {
        PendingModEvent *e = &g_pendingModEvents[g_pendingModRdIdx];
        uint32_t ts = getCurrentTsMin();
        eventLog_WriteSrc(e->mon_id,
                          ((uint32_t)e->mod_idx << 8) | e->onoff,
                          ++event_seq, ts,
                          REC_TYPE_EVENT, MON_TYPE_UINT8, e->source);
        g_pendingModRdIdx = (g_pendingModRdIdx + 1) % MAX_PENDING_MOD_EVENTS;
    }

    // ── 2.5 消费待处理 CAN 总线错误事件（CAN IRQ 投递） ──
    while (g_pendingCanErrRdIdx != g_pendingCanErrWrIdx) {
        PendingCanErr *e = &g_pendingCanErr[g_pendingCanErrRdIdx];
        uint32_t ts = getCurrentTsMin();
        eventLog_Write(EVENT_MON_CAN_BUS_ERR,
                       ((uint32_t)e->port << 8) | e->err,
                       ++event_seq, ts,
                       REC_TYPE_EVENT, MON_TYPE_UINT32);
        g_pendingCanErrRdIdx = (g_pendingCanErrRdIdx + 1) % MAX_PENDING_CAN_ERR;
    }

    // ── 3. 事件检测循环 ──
    // 上电后跳过前 skip_cnt 次检测（每拍同步基线），等电池/通信等状态机完成启动初始化
    if (skip_cnt > 0) {
        skip_cnt--;
        for (uint8_t i = 0; i < g_eventMonCount; i++) {
            if (g_eventMonTable[i].addr == NULL) continue;
            g_eventMonTable[i].last_value = readVarValue(g_eventMonTable[i].addr, g_eventMonTable[i].type);
        }
    } else {
        for (uint8_t i = 0; i < g_eventMonCount; i++) {
            if (!g_eventMonTable[i].enabled) continue;
            if (g_eventMonTable[i].addr == NULL) continue;  // 跳过 CAN 注入型事件
            uint32_t val = readVarValue(g_eventMonTable[i].addr, g_eventMonTable[i].type);
            if (val != g_eventMonTable[i].last_value) {
                uint32_t ts_min = getCurrentTsMin();
                eventLog_Write(i, val, ++event_seq, ts_min, REC_TYPE_EVENT, g_eventMonTable[i].type);
                g_eventMonTable[i].last_value = val;
            }
        }
    }
}

// 启动后将 last_value 同步为各监视变量的当前实际值，避免首次 tickEventMonCheck 误触事件
void syncEventMonLastValues(void) {
    for (uint8_t i = 0; i < g_eventMonCount; i++) {
        if (g_eventMonTable[i].addr == NULL) continue;
        g_eventMonTable[i].last_value = readVarValue(g_eventMonTable[i].addr, g_eventMonTable[i].type);
    }
}

// 启动时从 Flash 加载使能状态
void loadMonEnFromFlash(void) {
    uint32_t enMap = 0;
    if (s_fnParaGet && s_fnParaGet(PARA_RUNMON_EN, &enMap)) {
        for (uint8_t i = 0; i < g_monVarCount && i < 32; i++)
            g_monVarTable[i].enabled = (enMap >> i) & 1;
    }
    if (s_fnParaGet && s_fnParaGet(PARA_EVENTMON_EN, &enMap)) {
        for (uint8_t i = 0; i < g_eventMonCount && i < 32; i++)
            g_eventMonTable[i].enabled = (enMap >> i) & 1;
    }
		
		  // 加载采样间隔
    uint32_t tmp = 0;
    if (s_fnParaGet && s_fnParaGet(PARA_RUNMON_INTERVAL_S, &tmp) && tmp >= 5 && tmp <= 3600)
        g_sample_interval_s = (uint16_t)tmp;
}


// 修改变量使能时同步写 Flash
void setMonVarEn(uint8_t idx, uint8_t en) {
    g_monVarTable[idx].enabled = en;
    uint32_t enMap = 0;
    for (uint8_t i = 0; i < g_monVarCount && i < 32; i++)
        if (g_monVarTable[i].enabled) enMap |= (1u << i);
    if (s_fnParaSet) s_fnParaSet(PARA_RUNMON_EN, enMap);
}

void setEventMonEn(uint8_t idx, uint8_t en) {
    g_eventMonTable[idx].enabled = en;
    uint32_t enMap = 0;
    for (uint8_t i = 0; i < g_eventMonCount && i < 32; i++)
        if (g_eventMonTable[i].enabled) enMap |= (1u << i);
    if (s_fnParaSet) s_fnParaSet(PARA_EVENTMON_EN, enMap);
}

uint32_t runLog_GetValidCount(void) {
    return runLog.GetValidCount();
}

uint32_t eventLog_GetValidCount(void) {
    return eventLog.GetValidCount();
}

// ========== 休眠防振荡事件记录 ==========
void recordSleepSkipEvent(uint16_t currentRatio, uint16_t postRatio)
{
    if (!g_eventMonTable[5].enabled) return;

    static uint16_t sleepSkipSeq = 0;
    uint32_t val = ((uint32_t)currentRatio << 16) | postRatio;
    uint32_t ts_min = getCurrentTsMin();
    eventLog_Write(5, val, ++sleepSkipSeq, ts_min,
                   REC_TYPE_EVENT, MON_TYPE_UINT32);
}

// ========== 配电单元过流阈值(3005H)同步失败事件 ==========
// 调用点：freertos_demo.cpp 的 SyncJinGuiShadowFromPdu()（本身就在 getAdTask 里），
// 因此这里直接写 eventLog，不需要像 CAN 错误那样"IRQ 入队 → 任务消费"。
// value 编码（三项各占位，阈值均 0.01A、最大 163.83A < 14bit）：
//   bit31-28 = unit(0~11 → 1#~12#)   bit27-14 = readback(读回值)   bit13-0 = setpoint(设定值)
// 显示端见 MenuActive.cpp 的 ShowEventLog() → "9# 0.00A->63.00A"。
// 记录条件：菜单/协议/U盘"设置动作触发" 或 该路"离线->在线"自动对齐 的同步失败（JinGuiSwitch 的 s_ocNeedLog=1）。
void recordOcSyncFailEvent(uint8_t unit, uint16_t readback, uint16_t setpoint)
{
    if (!g_eventMonTable[EVENT_MON_PDU_OC_SYNC_FAIL].enabled) return;   // 事件未启用，跳过
    static uint16_t ocSyncFailSeq = 0;
    uint32_t val = ((uint32_t)(unit & 0x0F) << 28)
                 | ((uint32_t)(readback & 0x3FFF) << 14)
                 |  (uint32_t)(setpoint & 0x3FFF);
    eventLog_Write(EVENT_MON_PDU_OC_SYNC_FAIL, val, ++ocSyncFailSeq,
                   getCurrentTsMin(), REC_TYPE_EVENT, MON_TYPE_UINT32);
}

//void saveSampleInterval(void) {
//    parafat.setPara(PARA_RUNMON_INTERVAL_S, g_sample_interval_s);
//}

