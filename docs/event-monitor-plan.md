# 事件监视扩展方案：模块开关机 + RS485/CAN 通信状态

## 一、需求背景

在现有事件监视系统基础上，新增以下 4 个事件类型：

| 事件 | 监控对象 | 说明 |
|------|----------|------|
| 整流模块开关机 | 每个整流模块的 `_onoff` 字段 | 区分用户主动 vs 自动（休眠） |
| 光伏模块开关机 | 每个光伏模块的 `_onoff` 字段 | 区分用户主动 vs 自动（休眠） |
| RS485 通信状态 | 全局 RS485 数据接收标志 | 10 秒超时无数据 = 异常 |
| CAN 通信状态 | 全局 CAN 数据接收标志 | 10 秒超时无数据 = 异常 |

## 二、关键设计决策

### 2.1 模块开关机 vs 模块在线状态

- **不监控** `moduleCommStatus`（CAN 通信位图）：模块关机 ≠ CAN 断联
- **监控** `_onoff`（模块实际输出状态）：`0` = 开机 `MODULE_0N`，`1` = 关机 `MODULE_0FF`
- **触发时机**：CAN 协议层收到模块 `CMD_GET_SET_ONOFF` 响应、更新 `_onoff` 的时刻
- 关机后模块 CAN 通信仍在，只是无输出 → 事件正确反映的是"输出状态变化"而非"通信状态变化"

### 2.2 区分用户主动 vs 自动设置

- **用户主动**（`source=0`）：UI 面板操作 或 YDT1363 远程指令
- **自动设置**（`source=1`）：预留，未来休眠逻辑控制
- **实现机制**：在 `_setonff` 写入点同步记录 source 位到 `ModuleManage.onoffSrcBitmap`

### 2.3 _onoff 数据流

```
用户UI (MenuActive)    ──→ _setonff[idx] = x   ─→ onoffSrcBitmap &= ~(1<<idx)  (用户)
远程指令 (YDT1363)     ──→ _setonff[idx] = x   ─→ onoffSrcBitmap &= ~(1<<idx)  (用户)
休眠逻辑 (未来)         ──→ _setonff[idx] = x   ─→ onoffSrcBitmap |=  (1<<idx)  (自动)
                               │
                     CAN 轮询检测 _setonff ≠ _onoff
                               │
                     发送 SET_ONOFF 命令给模块
                               │
                     模块响应 → _onoff[idx] 更新
                               │
                     检测变化 → recordModuleOnOffEvent()  ... 写入 eventLog
```

### 2.4 线程安全设计

所有 `eventLog` 写入必须统一在 `getAdTask`（1Hz 心跳）中完成，避免 SPI Flash 并发访问。

模块开关机事件的检测点在 `CanTask`（CAN 数据处理），通过**环形缓冲**异步投递到 `getAdTask`：

```
CanTask (10Hz)                    getAdTask (1Hz)
    │                                  │
    ├─ dataDistribution()             ├─ tickEventMonCheck()
    │   检测 _onoff 变化               │   │
    │   → 填充环形缓冲                  │   ├─ 消费环形缓冲 → eventLog_WriteSrc()
    │                                  │   ├─ 通信超时看门狗
    │                                  │   └─ 轮询 g_eventMonTable[]
```

## 三、数据结构变更

### 3.1 ModuleManage 扩展（GeneralData.h）

```c
typedef struct{
    uint32_t moduleCommStatus;
    uint32_t romveModuleMasklist;
    uint8_t  moduleCount;
    uint8_t  moduleMaxCount;
    uint16_t setModuleVoltage;
    uint16_t totalModuleCurr;
    uint16_t totalRate;
    uint32_t onoffSrcBitmap;   // NEW: bit i → 0=用户主动, 1=自动/休眠
} ModuleManage;
```

`onoffSrcBitmap` 的 bit `i` 对应第 `i` 个模块最近一次开关机的来源：
- `0` = 用户主动（UI 或远程）
- `1` = 自动（休眠逻辑）

### 3.2 info 字节编码扩展（RunMon.h）

原 info 字节（byte 13）：
```
[7: rec_type] [6:4: val_type] [3:0: reserved]
```

新 info 字节：
```
[7: rec_type] [6:4: val_type] [3: source] [2:0: reserved]
```

```cpp
// 新3参数打包宏（带 source）
#define RM_PACK_INFO_SRC(rt, vt, src) ((((rt)&0x01)<<7) | (((vt)&0x07)<<4) | (((src)&0x01)<<3))
#define RM_UNPACK_SRCTYPE(info)       (((info)>>3)&0x01)

#define EVENT_SRC_USER  0   // 用户主动（UI / 远程指令）
#define EVENT_SRC_AUTO  1   // 自动（休眠逻辑）
```

原 `RM_PACK_INFO(rt, vt)` 保留不变，其内部实现生成 `source=0`，向后兼容所有旧记录。

### 3.3 RunMonRecord 扩展（RunMon.h）

```cpp
typedef struct {
    uint8_t  mon_id;
    uint32_t value;
    uint16_t seq;
    uint32_t ts_min;
    uint8_t  rec_type;
    uint8_t  val_type;
    uint8_t  source;       // NEW: 事件来源，EVENT_SRC_USER / EVENT_SRC_AUTO
} RunMonRecord;
```

---

## 四、事件定义表

| mon_id | 事件名称 | 检测方式 | value 编码 | val_type | 备注 |
|--------|----------|----------|-----------|----------|------|
| 0 | 系统状态 | table 轮询 | 0-5 原始值 | UINT8 | 不变 |
| **1** | 整流模块开关机 | **CAN 层注入** | `(idx<<8) \| onoff` | UINT8 | idx=0-31, onoff=0/1 |
| **2** | 光伏模块开关机 | **CAN 层注入** | `(idx<<8) \| onoff` | UINT8 | idx=0-31, onoff=0/1 |
| **3** | RS485 通信状态 | table 轮询 + 超时 | 0=异常, 1=正常 | UINT8 | 10s 无数据 |
| **4** | CAN 通信状态 | table 轮询 + 超时 | 0=异常, 1=正常 | UINT8 | 10s 无数据 |

### 4.1 事件表配置（RunMon.cpp）

```cpp
EventMonEntry g_eventMonTable[] = {
    { 0, 1, (void *)gBatteryManager.GetWorkStatusAddr(), MON_TYPE_UINT8,  0 },
    // id 1, 2 由 recordModuleOnOffEvent() 直接注入，不在表中轮询
    { 3, 1, (void *)&g_rs485_comm_status,                MON_TYPE_UINT8,  1 },
    { 4, 1, (void *)&g_can_comm_status,                  MON_TYPE_UINT8,  1 },
};
```

注意：`last_value` 初始化为 1，与 `g_xxx_comm_status = 1` 一致，避免启动时产生虚假事件。

---

## 五、核心实现

### 5.1 全局变量 + 环形缓冲（RunMon.cpp）

```cpp
// --- 通信状态变量 ---
uint8_t  g_rs485_comm_status = 1;       // 0=异常, 1=正常（初始=正常）
uint8_t  g_can_comm_status   = 1;
volatile uint8_t g_rs485_data_flag = 0; // ISR/Task 收到数据时置 1
volatile uint8_t g_can_data_flag   = 0;

// --- 模块事件环形缓冲（CanTask 生产 → getAdTask 消费）---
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
```

### 5.2 模块事件记录接口（RunMon.cpp）

```cpp
// 由 CanTask 调用，轻量入队
void recordModuleOnOffEvent(uint8_t modType, uint8_t idx,
                             uint8_t onoff, uint8_t source)
{
    uint8_t next = (g_pendingModWrIdx + 1) % MAX_PENDING_MOD_EVENTS;
    if (next == g_pendingModRdIdx) return; // buffer 满，丢弃
    g_pendingModEvents[g_pendingModWrIdx].mon_id  = (modType == ACDC) ? 1 : 2;
    g_pendingModEvents[g_pendingModWrIdx].mod_idx = idx;
    g_pendingModEvents[g_pendingModWrIdx].onoff   = onoff;
    g_pendingModEvents[g_pendingModWrIdx].source  = source;
    g_pendingModWrIdx = next;
}
```

### 5.3 eventLog_WriteSrc 带 source 参数（RunMon.cpp）

```cpp
// 与 eventLog_Write 类似，但使用 RM_PACK_INFO_SRC 打包 source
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
    buf[13] = RM_PACK_INFO_SRC(rec_type, val_type, source);  // ← 关键差异
    return eventLog.Log_Write(buf);
}
```

同时更新 `rmLog_Read` 反序列化，提取 source 位到 `record->source`。

### 5.4 扩展 tickEventMonCheck（RunMon.cpp）

```cpp
void tickEventMonCheck(void)
{
    static uint16_t g_event_seq = 0;   // 改为文件作用域静态变量
    static uint16_t rs485_timeout = 0;
    static uint16_t can_timeout = 0;

    // ── 1. 通信超时看门狗 ──
    #define COMM_TIMEOUT_S  10

    if (g_rs485_data_flag) {
        rs485_timeout = 0;
        g_rs485_data_flag = 0;
        g_rs485_comm_status = 1;
    } else {
        if (rs485_timeout < COMM_TIMEOUT_S) rs485_timeout++;
        if (rs485_timeout >= COMM_TIMEOUT_S) g_rs485_comm_status = 0;
    }

    if (g_can_data_flag) {
        can_timeout = 0;
        g_can_data_flag = 0;
        g_can_comm_status = 1;
    } else {
        if (can_timeout < COMM_TIMEOUT_S) can_timeout++;
        if (can_timeout >= COMM_TIMEOUT_S) g_can_comm_status = 0;
    }

    // ── 2. 消费待处理模块事件（CanTask 投递）──
    while (g_pendingModRdIdx != g_pendingModWrIdx) {
        PendingModEvent *e = &g_pendingModEvents[g_pendingModRdIdx];
        uint32_t ts = getCurrentTsMin();
        eventLog_WriteSrc(e->mon_id,          // 1=整流, 2=光伏
                          ((uint32_t)e->mod_idx << 8) | e->onoff,  // 值编码
                          ++g_event_seq, ts,
                          REC_TYPE_EVENT, MON_TYPE_UINT8, e->source);
        g_pendingModRdIdx = (g_pendingModRdIdx + 1) % MAX_PENDING_MOD_EVENTS;
    }

    // ── 3. 原有事件检测循环 ──
    for (uint8_t i = 0; i < g_eventMonCount; i++) {
        if (!g_eventMonTable[i].enabled) continue;
        uint32_t val = readVarValue(g_eventMonTable[i].addr,
                                    g_eventMonTable[i].type);
        if (val != g_eventMonTable[i].last_value) {
            uint32_t ts = getCurrentTsMin();
            eventLog_Write(i, val, ++g_event_seq, ts,
                           REC_TYPE_EVENT, g_eventMonTable[i].type);
            g_eventMonTable[i].last_value = val;
        }
    }
}
```

### 5.5 CAN 层事件触发（canruleln.cpp）

在 `dataDistribution()` 的 `CMD_GET_SET_ONOFF` 分支中，更新 `_onoff` 后增加变化检测：

```cpp
// 位置: canruleln.cpp, dataDistribution(), CMD_GET_SET_ONOFF 分支
// 原代码: m_pModuleData[m_Maddr]._onoff = (uint8_t)tmpdat;
// 改为:
uint8_t oldOnOff = m_pModuleData[m_Maddr]._onoff;
m_pModuleData[m_Maddr]._onoff = (uint8_t)tmpdat;
if (oldOnOff != m_pModuleData[m_Maddr]._onoff) {
    // 读取 source 位图（_setonff 设置点已同步写入）
    uint8_t src = (m_pModuleManage->onoffSrcBitmap >> m_Maddr) & 1;
    recordModuleOnOffEvent(m_modueType, m_Maddr,
                           m_pModuleData[m_Maddr]._onoff, src);
}
```

文件头部添加：
```cpp
#include "./BSP/RunMon/RunMon.h"
```

---

## 六、source 位设置点（6 处）

所有修改 `_setonff` 的位置需同步设置 `onoffSrcBitmap`：

### 6.1 整流 UI（MenuActive.cpp:309）

```cpp
// 原有: gRecData[u8Ch]._setonff = DISPLAY_BUFF(14);
gRecData[u8Ch]._setonff = DISPLAY_BUFF(14);
gRecMange->onoffSrcBitmap &= ~(1u << u8Ch);  // 用户主动 → bit 清零
```

### 6.2 光伏 UI（MenuActive.cpp:392）

```cpp
// 原有: gPvData[u8Ch]._setonff = DISPLAY_BUFF(14);
gPvData[u8Ch]._setonff = DISPLAY_BUFF(14);
gPvMange->onoffSrcBitmap &= ~(1u << u8Ch);   // 用户主动 → bit 清零
```

### 6.3 整流远程开机（Ydt1363Version22.cpp:372）

```cpp
// 原有: gRecData[cmd_id-1]._setonff = 0;
gRecData[cmd_id-1]._setonff = 0;
gRecMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));  // 用户主动
```

### 6.4 整流远程关机（Ydt1363Version22.cpp:383）

```cpp
// 原有: gRecData[cmd_id-1]._setonff = 1;
gRecData[cmd_id-1]._setonff = 1;
gRecMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));  // 用户主动
```

### 6.5 光伏远程开机（Ydt1363Version22.cpp:796）

```cpp
// 原有: gPvData[cmd_id-1]._setonff = 0;
gPvData[cmd_id-1]._setonff = 0;
gPvMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));   // 用户主动
```

### 6.6 光伏远程关机（Ydt1363Version22.cpp:807）

```cpp
// 原有: gPvData[cmd_id-1]._setonff = 1;
gPvData[cmd_id-1]._setonff = 1;
gPvMange->onoffSrcBitmap &= ~(1u << (cmd_id-1));   // 用户主动
```

### 6.7 未来休眠逻辑接口

```cpp
// 休眠逻辑设置 _setonff 时使用 |= 标记为自动
gRecData[idx]._setonff = 1;  // 关机
gRecMange->onoffSrcBitmap |= (1u << idx);  // 自动 → bit 置 1
```

---

## 七、通信任务数据标志设置

### 7.1 RS485Task（freertos_demo.cpp）

```cpp
void RS485Task(void *pvParameters)
{
    EventBits_t xEventBits;
    while(1)
    {
        xEventBits = xEventGroupWaitBits(
            xUartEventGroup,
            UART_EVENT_BIT_4,
            pdTRUE,
            pdFALSE,
            portMAX_DELAY
        );

        if ((xEventBits & UART_EVENT_BIT_4) != 0) {
            g_rs485_data_flag = 1;  // ← 新增
            UartOnRecvFrame(recvbuf1363, recvDatLen);
        }
    }
}
```

### 7.2 CanTask（freertos_demo.cpp）

```cpp
void CanTask(void *pvParameters)
{
    // ...
    while(1)
    {
        while (can0.receive_message(&rbuf)) {
            g_can_data_flag = 1;  // ← 新增
            pcanRuleln0->dealWithData(&rbuf);
            pcanRuleln1->dealWithData(&rbuf);
        }
        // ... 其余不变
    }
}
```

---

## 八、显示层修改

### 8.1 名称表 + 文本数组（MenuItem.cpp）

```cpp
const uint8_t *eventMonNameTable[] = {
    (const uint8_t *)"系统状态",          // 0
    (const uint8_t *)"整流模块开关机",     // 1
    (const uint8_t *)"光伏模块开关机",     // 2
    (const uint8_t *)"RS485通信状态",     // 3
    (const uint8_t *)"CAN通信状态",       // 4
};

const uint8_t *commStatusText[] = {
    (const uint8_t *)"异常",
    (const uint8_t *)"正常",
};

const uint8_t *onoffText[] = {
    (const uint8_t *)"开机",
    (const uint8_t *)"关机",
};

const uint8_t *eventSrcText[] = {
    (const uint8_t *)"用户",
    (const uint8_t *)"自动",
};
```

### 8.2 ShowEventLog 值格式化分发（MenuActive.cpp）

```cpp
// Line 4: 值格式化 — 按事件类型分发
if (rec.mon_id == 0 && rec.value < 6) {
    // 原有逻辑：系统状态
    eventValList[0] = chargeStatusText[rec.value];
    eventValList[1] = NULL;
    VOID_VALU(DISPLAY_BUFF(16)) = (void *)eventValList;
}
else if (rec.mon_id == 1 || rec.mon_id == 2) {
    // 模块开关机: value = (idx<<8) | onoff
    uint8_t modIdx  = (rec.value >> 8) & 0xFF;
    uint8_t onoff   = rec.value & 0xFF;
    uint8_t src     = rec.source;
    static uint8_t modEvtBuf[24];
    const uint8_t *typeStr = (rec.mon_id == 1) ? "整流" : "光伏";
    // 格式示例: "整流#03 开机(用户)"  "光伏#12 关机(自动)"
    sprintf((char*)modEvtBuf, "%s#%02d %s(%s)",
            typeStr, modIdx + 1,
            onoffText[onoff & 1], eventSrcText[src & 1]);
    static uint8_t *modList[] = {modEvtBuf, NULL};
    VOID_VALU(DISPLAY_BUFF(16)) = (void *)modList;
}
else if (rec.mon_id == 3 || rec.mon_id == 4) {
    // 通信状态: value = 0/1
    eventValList[0] = (rec.value <= 1) ? commStatusText[rec.value]
                                        : (const uint8_t *)"未知";
    eventValList[1] = NULL;
    VOID_VALU(DISPLAY_BUFF(16)) = (void *)eventValList;
}
else {
    // 默认：按数值类型格式化
    VOID_VALU(DISPLAY_BUFF(16)) = runMonValText(rec.value, rec.val_type);
}
```

---

## 九、参数默认值更新

### PARA_EVENTMON_EN（allpara.h）

默认使能位图从 `0x0001` 更新为 `0x001D`（bit 0, 2, 3, 4 默认启用）：

| bit | mon_id | 事件 | 默认 |
|-----|--------|------|------|
| 0 | 0 | 系统状态 | ✓ |
| 1 | 1 | 整流模块开关机 | ✗（bit 1 = 0，需用户手动启用） |
| 2 | 2 | 光伏模块开关机 | ✓ |
| 3 | 3 | RS485 通信状态 | ✓ |
| 4 | 4 | CAN 通信状态 | ✓ |

如需整流模块事件也默认启用，改为 `0x001F`（bit 0-4 全部启用）。

---

## 十、涉及文件完整清单

| 序号 | 文件 | 修改内容 |
|------|------|----------|
| 1 | `Drivers/BSP/GeneralData.h` | `ModuleManage` 增加 `onoffSrcBitmap` 字段 |
| 2 | `Drivers/BSP/RunMon/RunMon.h` | 新增 `RM_PACK_INFO_SRC`、`RM_UNPACK_SRCTYPE` 宏；`RunMonRecord` 增加 `source` 字段；新增 `recordModuleOnOffEvent`、`eventLog_WriteSrc` 声明；extern 全局变量 |
| 3 | `Drivers/BSP/RunMon/RunMon.cpp` | 全局变量定义；环形缓冲实现；`recordModuleOnOffEvent` 实现；`eventLog_WriteSrc` 实现；`tickEventMonCheck` 扩展（超时看门狗+消费缓冲）；事件表扩展 |
| 4 | `Drivers/BSP/CANRULELN/canruleln.cpp` | `#include "RunMon.h"`；`CMD_GET_SET_ONOFF` 分支增加 `_onoff` 变化检测 |
| 5 | `User/MenuActive.cpp` | 整流/光伏 UI `_setonff` 写入点增加 `onoffSrcBitmap` 清零（2处）；`ShowEventLog` 扩展（4 种事件值格式化） |
| 6 | `User/MenuItem/MenuItem.cpp` | 扩展 `eventMonNameTable[]` 至 5 项；新增 `commStatusText[]`、`onoffText[]`、`eventSrcText[]` |
| 7 | `User/freertos_demo.cpp` | `RS485Task` 增加 `g_rs485_data_flag = 1`；`CanTask` 增加 `g_can_data_flag = 1` |
| 8 | `User/Ydt1363Version22.cpp` | 整流远程开关机增加 `onoffSrcBitmap` 清零（2处）；光伏远程开关机增加 `onoffSrcBitmap` 清零（2处）|
| 9 | `User/allpara.h` | 可选：`PARA_EVENTMON_EN` 默认值更新 |
| 10 | `User/MenuItem/MenuItem_m.cpp` | 同步更新（如有重复代码） |

---

## 十一、设计特性总结

| 特性 | 实现方式 |
|------|----------|
| 线程安全 | 环形缓冲异步投递，所有 SPI Flash 写入统一在 `getAdTask` |
| 向后兼容 | `RM_PACK_INFO` 保留不变，旧记录 source=0（用户）语义合理 |
| 预留接口 | 休眠逻辑设置 `_setonff` 时 `|= (1<<idx)` 即标记为自动 |
| 无 Flash 变更 | eventLog 容量 2000 条不变，info 字节复用保留位 |
| 初始无虚假事件 | 通信状态 `last_value` 初始化为 1，匹配初始状态 |
| 通信异常检测 | 10 秒超时阈值，避免瞬时波动产生频繁事件 |
| 区分用户/自动 | 所有设置点在修改 `_setonff` 时同步记录 `onoffSrcBitmap` |
