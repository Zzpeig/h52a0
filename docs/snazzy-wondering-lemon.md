# 参数操作日志 — 完整修改方案（最终版）

## 记录格式（16 字节，不变）

```
[1B mark] [1B id] [4B old] [4B new] [3B ts_min] [1B info] [2B CRC]
                            ts_min: 自 2026-01-01 分钟数（3 字节可用到 2058 年）
                            info:   bit7-6=保留 bit5-4=pos bit3-0=typeCode
                                    typeCode: 0→uint8, 1→uint16, 2→uint32
```

时间戳常量：
```cpp
#define TS_2000_TO_2026_SEC  820540800UL   // 2000-01-01 → 2026-01-01 秒数
```

---

## 步骤 1：重写 `Drivers/BSP/ParaLog/ParaLog.h`

UTF-8 文件，直接覆盖即可。

```cpp
#ifndef __PARALOG_H
#define __PARALOG_H

#include <stdint.h>
#include <stdbool.h>
#include "./BSP/LogRecord/LogRecord.h"

// pos(bit3-2) + typeCode(bit1-0) packed into 1 byte
#define POS_TYPE_PACK(pos, typeCode)    (((pos)&0x03)<<2 | ((typeCode)&0x03))
#define POS_TYPE_UNPACK_POS(info)       (((info)>>2)&0x03)
#define POS_TYPE_UNPACK_TYPECODE(info)  ((info)&0x03)

typedef struct {
    uint8_t  paraname;
    uint32_t old_value;
    uint32_t new_value;
    uint32_t timestamp_min;    // minutes since 2026-01-01 (0=RTC not set)
    uint8_t  position;         // 0-3 byte position
    uint8_t  val_type;         // 1=uint8, 2=uint16, 4=uint32
} ParaOpRecord;

extern LogRecord paraOpLog;

int8_t  paraOpLog_Init(uint32_t base_addr, uint32_t max_records);
int8_t  paraOpLog_Write(uint8_t paraname, uint32_t old_val, uint32_t new_val,
                         uint32_t ts_min, uint8_t position, uint8_t val_type);
bool    paraOpLog_Read(uint32_t index, ParaOpRecord *record);
uint32_t paraOpLog_GetCount(void);

#endif
```

---

## 步骤 2：重写 `Drivers/BSP/ParaLog/ParaLog.cpp`

UTF-8 文件，直接覆盖即可。

```cpp
#include "./BSP/ParaLog/ParaLog.h"
#include <string.h>

LogRecord paraOpLog;

int8_t paraOpLog_Init(uint32_t base_addr, uint32_t max_records)
{
    return paraOpLog.LogInit(base_addr, max_records);
}

int8_t paraOpLog_Write(uint8_t paraname, uint32_t old_val, uint32_t new_val,
                        uint32_t ts_min, uint8_t position, uint8_t val_type)
{
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));

    buf[1] = paraname;
    memcpy(&buf[2], &old_val, 4);
    memcpy(&buf[6], &new_val, 4);
    buf[10] = (uint8_t)(ts_min);
    buf[11] = (uint8_t)(ts_min >> 8);
    buf[12] = (uint8_t)(ts_min >> 16);
    // type: 1→0, 2→1, 4→2
    uint8_t typeCode = (val_type == 2) ? 1 : (val_type == 1) ? 0 : 2;
    buf[13] = POS_TYPE_PACK(position, typeCode);

    return paraOpLog.Log_Write(buf);
}

bool paraOpLog_Read(uint32_t index, ParaOpRecord *record)
{
    if (record == NULL) return false;
    uint8_t buf[16];
    if (paraOpLog.Log_Read(index, buf) != LOG_READ_OK) return false;

    record->paraname       = buf[1];
    record->old_value      = *(uint32_t*)&buf[2];
    record->new_value      = *(uint32_t*)&buf[6];
    record->timestamp_min  = (uint32_t)buf[10]
                           | ((uint32_t)buf[11] << 8)
                           | ((uint32_t)buf[12] << 16);
    record->position       = POS_TYPE_UNPACK_POS(buf[13]);
    uint8_t typeCode       = POS_TYPE_UNPACK_TYPECODE(buf[13]);
    record->val_type       = (typeCode == 0) ? 1 : (typeCode == 1) ? 2 : 4;
    return true;
}

uint32_t paraOpLog_GetCount(void)
{
    return paraOpLog.GetLogNum();
}
```

---

## 步骤 3：修改 `Drivers/BSP/PARAFAT/Cparafat.h` 第 107 行

**原**：
```cpp
    int8_t setPara(uint16_t paraname, uint32_t val, uint32_t min = 0, uint32_t max = 0xFFFFFFFF);
```

**改为**：
```cpp
    int8_t setPara(uint16_t paraname, uint32_t val, uint8_t position = 0, uint8_t type = 4);
    // position: type=1→0/1/2/3, type=2→0=高16/1=低16, type=4→固定0
    // type:     1=uint8_t, 2=uint16_t, 4=uint32_t
```

---

## 步骤 4：修改 `Drivers/BSP/PARAFAT/Cparafat.cpp` — setPara 函数体

### 4a. 删除 `checkValueRange` 函数（约第 240-246 行）

### 4b. 在 `setPara` 函数体上方添加时间戳常量（约第 658 行之前）

```cpp
#define TS_2000_TO_2026_SEC  820540800UL
```

### 4c. 重写 `setPara` 函数（约第 659-707 行）

**当前代码**：
```cpp
int8_t ParaFat::setPara(uint16_t paraname, uint32_t val, uint32_t min, uint32_t max) {
    ScopedLock lock(m_mutex);
      int16_t id;

       if(memerycheck()<0)return PARA_RAM_INIT_FAULT;

    int8_t result = checkParaValid(paraname, &id);
    if (result != GET_PARA_OK) return result;

    // Check RAM boundary FIRST (before Flash write)
    if (gparatable[id].Raddr + gparatable[id].Type - 1 >= TOTAL_PARA_SIZE) {
        log_error("RAM parameter table out of range  code is %d the val is %d\n", PARA_RAM_OUT_RANGE, 1, gparatable[id].Raddr);
        return FLASH_OUT_RANGE;
    }

    result = checkValueRange(val, min, max);
    if (result != GET_PARA_OK) return result;

    // --- Snap old value before overwriting RAM ---
    uint32_t old_val;
    memcpy(&old_val, &ramparatable[gparatable[id].Raddr], 4);

    // Write RAM immediately - defer Flash to commitDirtyParams()
    memcpy(&ramparatable[gparatable[id].Raddr], &val, 4);

    // --- Get timestamp (seconds since 2000-01-01) ---
    uint32_t ts_sec = 0;
    {
        DateTimeStruct dt = {0};
        uint8_t week = 0, rtc_year = 0;
        rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
        rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
        dt.year = rtc_year + 2000;
        DateTimeToSeconds_2000(&dt, &ts_sec);
    }

    // --- Write parameter operation log ---
    paraOpLog_Write((uint8_t)paraname, old_val, val, ts_sec);

    // Mark dirty and start commit countdown
    DIRTY_SET(id);
    m_commit_countdown = COMMIT_TIMEOUT_S;

    return SET_PARA_OK;
}
```

**替换为**：
```cpp
int8_t ParaFat::setPara(uint16_t paraname, uint32_t val, uint8_t position, uint8_t type)
{
    ScopedLock lock(m_mutex);
    int16_t id;

    if (memerycheck() < 0) return PARA_RAM_INIT_FAULT;

    int8_t result = checkParaValid(paraname, &id);
    if (result != GET_PARA_OK) return result;

    if (gparatable[id].Raddr + 4 - 1 >= TOTAL_PARA_SIZE) {
        log_error("RAM para out of range\n", PARA_RAM_OUT_RANGE);
        return FLASH_OUT_RANGE;
    }

    if (type != 1 && type != 2 && type != 4) {
        log_error("Invalid type code\n", PARA_TYPE_OUT_RANGE);
        return PARA_TYPE_OUT_RANGE;
    }

    // --- Snap old value (full 4 bytes) ---
    uint32_t old_val;
    memcpy(&old_val, &ramparatable[gparatable[id].Raddr], 4);

    // --- Merge by type + position ---
    uint32_t new_val = old_val;
    switch (type) {
        case 1: {   // uint8_t
            uint8_t byteIdx = 3 - position;
            new_val = (old_val & ~(0xFFUL << (byteIdx * 8)))
                    | ((val & 0xFFUL) << (byteIdx * 8));
            ramparatable[gparatable[id].Raddr + byteIdx] = (uint8_t)val;
            break;
        }
        case 2: {   // uint16_t
            if (position == 0) {  // high 16 bits
                new_val = (old_val & 0x0000FFFFUL) | ((val & 0xFFFFUL) << 16);
                memcpy(&ramparatable[gparatable[id].Raddr + 2], &val, 2);
            } else {              // low 16 bits
                new_val = (old_val & 0xFFFF0000UL) | (val & 0xFFFFUL);
                memcpy(&ramparatable[gparatable[id].Raddr], &val, 2);
            }
            break;
        }
        case 4:     // uint32_t whole
        default:
            new_val = val;
            memcpy(&ramparatable[gparatable[id].Raddr], &val, 4);
            break;
    }

    // --- Get timestamp (minutes since 2026-01-01) ---
    uint32_t ts_min = 0;
    {
        DateTimeStruct dt = {0};
        uint8_t week = 0, rtc_year = 0;
        rtc_get_time(&dt.hour, &dt.minute, &dt.second, 0);
        rtc_get_date(&rtc_year, &dt.month, &dt.day, &week);
        dt.year = rtc_year + 2000;
        uint32_t ts_sec;
        if (DateTimeToSeconds_2000(&dt, &ts_sec) && ts_sec >= TS_2000_TO_2026_SEC)
            ts_min = (ts_sec - TS_2000_TO_2026_SEC) / 60;
    }

    // --- Write log (with position + type) ---
    paraOpLog_Write((uint8_t)paraname, old_val, new_val, ts_min, position, type);

    DIRTY_SET(id);
    m_commit_countdown = COMMIT_TIMEOUT_S;

    return SET_PARA_OK;
}
```

---

## 步骤 5：修改 `User/MenuItem/MenuItem.cpp` — 5 处

### 5a. 顶部加 Item 指针（约第 26 行 `p4GModeMenu` 之后）

```cpp
Item *pParaOpLogMenu = NULL;   // 操作日志页
```

### 5b. 替换中文名表（约第 426 行）

**删除** `paraNameCnList[60]`，**替换为**：

```cpp
// ========== 参数子段中文名表 [ID][pos] ==========
// pos: 0=Byte3(MSB), 1=Byte2, 2=Byte1, 3=Byte0(LSB)
const uint8_t *paraSubNameTable[60][4] = {
    /*0*/ {NULL, NULL, NULL, NULL},
    /*1*/ {(const uint8_t *)"电流1A系数",     NULL, NULL, NULL},
    /*2*/ {(const uint8_t *)"电流1A负系数",   NULL, NULL, NULL},
    /*3*/ {(const uint8_t *)"电流1B系数",     NULL, NULL, NULL},
    /*4*/ {(const uint8_t *)"电流1B负系数",   NULL, NULL, NULL},
    /*5*/ {(const uint8_t *)"电流1A零点",     NULL, NULL, NULL},
    /*6*/ {(const uint8_t *)"电流1A负零点",   NULL, NULL, NULL},
    /*7*/ {(const uint8_t *)"电流1B零点",     NULL, NULL, NULL},
    /*8*/ {(const uint8_t *)"电流1B负零点",   NULL, NULL, NULL},
    /*9*/ {(const uint8_t *)"电压1系数",      NULL, NULL, NULL},
    /*10*/{(const uint8_t *)"电压1零点",      NULL, NULL, NULL},
    /*11*/{(const uint8_t *)"电流2A系数",     NULL, NULL, NULL},
    /*12*/{(const uint8_t *)"电流2A负系数",   NULL, NULL, NULL},
    /*13*/{(const uint8_t *)"电流2B系数",     NULL, NULL, NULL},
    /*14*/{(const uint8_t *)"电流2B负系数",   NULL, NULL, NULL},
    /*15*/{(const uint8_t *)"电流2A零点",     NULL, NULL, NULL},
    /*16*/{(const uint8_t *)"电流2A负零点",   NULL, NULL, NULL},
    /*17*/{(const uint8_t *)"电流2B零点",     NULL, NULL, NULL},
    /*18*/{(const uint8_t *)"电流2B负零点",   NULL, NULL, NULL},
    /*19*/{(const uint8_t *)"电压2系数",      NULL, NULL, NULL},
    /*20*/{(const uint8_t *)"电压2零点",      NULL, NULL, NULL},
    /*21*/{(const uint8_t *)"限流追踪模式",(const uint8_t *)"限流系数",
           (const uint8_t *)"调压步长",    (const uint8_t *)"自动均充使能"},
    /*22*/{(const uint8_t *)"均充进入电流阈",(const uint8_t *)"均充退出电流阈", NULL, NULL},
    /*23*/{(const uint8_t *)"均充保持延时",(const uint8_t *)"均充最长退出",
           (const uint8_t *)"浮充锁定时长",(const uint8_t *)"测试持续时长"},
    /*24*/{(const uint8_t *)"分路1额定容量",(const uint8_t *)"分路2额定容量",
           (const uint8_t *)"分路3额定容量",(const uint8_t *)"分路4额定容量"},
    /*25*/{(const uint8_t *)"分路1电流使能",(const uint8_t *)"分路2电流使能",
           (const uint8_t *)"分路3电流使能",(const uint8_t *)"分路4电流使能"},
    /*26*/{(const uint8_t *)"分路1电流量程",(const uint8_t *)"分路2电流量程",
           (const uint8_t *)"分路3电流量程",(const uint8_t *)"分路4电流量程"},
    /*27*/{(const uint8_t *)"浮充电压",    (const uint8_t *)"均充电压",      NULL, NULL},
    /*28*/{(const uint8_t *)"测试电压",    (const uint8_t *)"安全下限电压",  NULL, NULL},
    /*29*/{(const uint8_t *)"交流告警等级", NULL, NULL, NULL},
    /*30*/{(const uint8_t *)"直流告警等级", NULL, NULL, NULL},
    /*31*/{(const uint8_t *)"电池告警等级", NULL, NULL, NULL},
    /*32*/{(const uint8_t *)"模块告警等级", NULL, NULL, NULL},
    /*33*/{(const uint8_t *)"监控告警等级", NULL, NULL, NULL},
    /*34*/{(const uint8_t *)"开关告警等级", NULL, NULL, NULL},
    /*35*/{(const uint8_t *)"交流过压阈值",(const uint8_t *)"交流欠压阈值", NULL, NULL},
    /*36*/{(const uint8_t *)"频率上限阈值",(const uint8_t *)"频率下限阈值", NULL, NULL},
    /*37*/{(const uint8_t *)"温度上限阈值",(const uint8_t *)"温度下限阈值", NULL, NULL},
    /*38*/{(const uint8_t *)"湿度上限阈值",(const uint8_t *)"湿度下限阈值", NULL, NULL},
    /*39*/{(const uint8_t *)"直流过压阈值",(const uint8_t *)"直流欠压阈值", NULL, NULL},
    /*40*/{(const uint8_t *)"告警使能",    NULL, NULL, NULL},
    /*41*/{(const uint8_t *)"DI模式配置",  NULL, NULL, NULL},
    /*42*/{(const uint8_t *)"DI1告警类型",(const uint8_t *)"DI2告警类型",
           (const uint8_t *)"DI3告警类型",(const uint8_t *)"DI4告警类型"},
    /*43*/{(const uint8_t *)"DI5告警类型",(const uint8_t *)"DI6告警类型",
           (const uint8_t *)"DI7告警类型",(const uint8_t *)"DI8告警类型"},
    /*44*/{(const uint8_t *)"DI9告警类型",(const uint8_t *)"DI10告警类型",NULL, NULL},
    /*45*/{(const uint8_t *)"下电1下电电压",(const uint8_t *)"下电1恢复电压", NULL, NULL},
    /*46*/{(const uint8_t *)"下电1电量阈值",(const uint8_t *)"下电1容量阈值", NULL, NULL},
    /*47*/{(const uint8_t *)"下电1定时T1",  NULL, NULL, NULL},
    /*48*/{(const uint8_t *)"下电1定时T2",  NULL, NULL, NULL},
    /*49*/{(const uint8_t *)"下电1免责T3",  NULL, NULL, NULL},
    /*50*/{(const uint8_t *)"下电1免责T4",  NULL, NULL, NULL},
    /*51*/{(const uint8_t *)"下电1下电模式",(const uint8_t *)"下电1延时时间", NULL, NULL},
    /*52*/{(const uint8_t *)"下电2下电电压",(const uint8_t *)"下电2恢复电压", NULL, NULL},
    /*53*/{(const uint8_t *)"下电2电量阈值",(const uint8_t *)"下电2容量阈值", NULL, NULL},
    /*54*/{(const uint8_t *)"下电2定时T1",  NULL, NULL, NULL},
    /*55*/{(const uint8_t *)"下电2定时T2",  NULL, NULL, NULL},
    /*56*/{(const uint8_t *)"下电2免责T3",  NULL, NULL, NULL},
    /*57*/{(const uint8_t *)"下电2免责T4",  NULL, NULL, NULL},
    /*58*/{(const uint8_t *)"下电2下电模式",(const uint8_t *)"下电2延时时间", NULL, NULL},
    /*59*/{(const uint8_t *)"用户密码", NULL, NULL, NULL},
};
```

### 5c. 添加屏幕布局函数（`itemHistoryMenu` 函数之后，约第 588 行后）

```cpp
uint8_t itemParaOpLogMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);
    DISPLAY_BUFF(0) = 1;

    pParaOpLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pParaOpLogMenu, (uint8_t *)"%o/$o",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)),  ADDR8(DISPLAY_BUFF(8)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(10)), ADDR8(DISPLAY_BUFF(9)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l%l",
                 ADDR(DISPLAY_BUFF(16)), ADDR8(DISPLAY_BUFF(14)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}
```

### 5d. 在 `itemParamSetMenu` 中添加菜单条目（约第 132 行）

在 `下电设置` 条目和 `DISPLAY_ITEM_END` 之间加一行：

```cpp
    DISPLAY_ITEM(NULL, (uint8_t *)"操作日志", NULL, (uint8_t *)(&pParaOpLogMenu), NEXT_SCREEN);
```

### 5e. `screenMessageArray` 注册（约第 883 行 `&pHistoryMenu` 行之后）

```cpp
    &pParaOpLogMenu,         itemParaOpLogMenu,     ShowParaOpLog,
```

---

## 步骤 6：修改 `User/MenuItem/MenuItem.h`

与其他声明并列加：

```cpp
uint8_t itemParaOpLogMenu(Display *_display);
```

---

## 步骤 7：修改 `User/MenuActive.h`

在 `ShowHistoryAlarm` 声明之后加：

```cpp
uint8_t ShowParaOpLog(Display *_display);
```

---

## 步骤 8：修改 `User/MenuActive.cpp` — 添加 ShowParaOpLog

在文件末尾添加：

```cpp
// ========== 参数操作日志 ==========
#define TS_2000_TO_2026_SEC  820540800UL

// 格式化值字符串（根据 val_type 自动选格式）
static uint8_t **paraOpLogValText(uint32_t val, uint8_t val_type, const char *prefix)
{
    static uint8_t bufA[24], bufB[24];
    static uint8_t *listA[] = {bufA, NULL};
    static uint8_t *listB[] = {bufB, NULL};
    static uint8_t toggle = 0;
    uint8_t **list = (toggle ^= 1) ? listA : listB;
    uint8_t *buf = list[0];

    switch (val_type) {
        case 1:  snprintf((char *)buf, 24, "%s:%02X",    prefix, (uint8_t)val);  break;
        case 2:  snprintf((char *)buf, 24, "%s:%04X",    prefix, (uint16_t)val); break;
        default: snprintf((char *)buf, 24, "%s:0x%08lX", prefix, val);           break;
    }
    return list;
}

uint8_t ShowParaOpLog(Display *_display)
{
    if (_display == NULL) return 0;

    uint32_t rawCount = paraOpLog_GetCount();
    if (rawCount == 0) return 0;
    VALU16(DISPLAY_BUFF(2)) = (uint16_t)rawCount;

    // 边界检查
    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    // 去重
    if (VALU16(DISPLAY_BUFF(0)) == VALU16(DISPLAY_BUFF(24))
        && VALU16(DISPLAY_BUFF(2)) == VALU16(DISPLAY_BUFF(26)))
        return 0;
    VALU16(DISPLAY_BUFF(24)) = VALU16(DISPLAY_BUFF(0));
    VALU16(DISPLAY_BUFF(26)) = VALU16(DISPLAY_BUFF(2));

    // 读取：index 0 = 最新
    uint32_t readIdx = VALU16(DISPLAY_BUFF(0)) - 1;
    extern const uint8_t *paraSubNameTable[60][4];
    extern const uint8_t *recordUnvail1[];
    extern const uint8_t *recordUnvail2[];

    ParaOpRecord record;
    if (!paraOpLog_Read(readIdx, &record)) {
        VOID_VALU(DISPLAY_BUFF(4))  = recordUnvail1;
        VOID_VALU(DISPLAY_BUFF(10)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(16)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(20)) = recordUnvail2;
        return 0;
    }

    // Line 2: 时间戳（恢复为 2000 基点秒 → ShowTimeText）
    uint32_t ts_sec = record.timestamp_min * 60 + TS_2000_TO_2026_SEC;
    VOID_VALU(DISPLAY_BUFF(4)) = ShowTimeText(ts_sec);
    DISPLAY_BUFF(8) = 0;

    // Line 3: 子段中文名（直接按 record.position 查二维表）
    uint8_t id = record.paraname;
    const uint8_t *subName = NULL;
    if (id > 0 && id < 60) {
        subName = paraSubNameTable[id][record.position];
        if (!subName) subName = paraSubNameTable[id][0];
    }
    if (subName) {
        static const uint8_t *subNameList[2];
        subNameList[0] = subName;
        subNameList[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)subNameList;
    } else {
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(9) = 0;

    // Line 4: Old / New（按 val_type 格式化）
    VOID_VALU(DISPLAY_BUFF(16)) = paraOpLogValText(record.old_value, record.val_type, (const char *)"Old");
    VOID_VALU(DISPLAY_BUFF(20)) = paraOpLogValText(record.new_value, record.val_type, (const char *)"New");
    DISPLAY_BUFF(14) = 0;
    DISPLAY_BUFF(15) = 0;

    return 1;
}
```

---

## 步骤 9：简化 `User/AlarmConfig.cpp` — SetAlarmPara 函数

新 `setPara` 内部自动处理拼接，调用方无需 getPara+掩码+拼接。

### 阈值类（10 个 case）— 从 7~8 行变 1 行

| case | 改为 |
|------|------|
| `SET_OVER_AC_VOLT` | `parafat.setPara(AC_VOLT_THD, val, 0, 2);` |
| `SET_LOW_AC_VOLT` | `parafat.setPara(AC_VOLT_THD, val, 1, 2);` |
| `SET_OVER_AC_FRQ` | `parafat.setPara(AC_FRQ_THD, val, 0, 2);` |
| `SET_LOW_AC_FRQ` | `parafat.setPara(AC_FRQ_THD, val, 1, 2);` |
| `SET_OVER_TEMP` | `parafat.setPara(TEMP_THD, val, 0, 2);` |
| `SET_LOW_TEMP` | `parafat.setPara(TEMP_THD, val, 1, 2);` |
| `SET_OVER_HUMI` | `parafat.setPara(HUMI_THD, val, 0, 2);` |
| `SET_LOW_HUMI` | `parafat.setPara(HUMI_THD, val, 1, 2);` |
| `SET_OVER_DC_VOLT` | `parafat.setPara(DC_VOLT_THD, val, 0, 2);` |
| `SET_LOW_DC_VOLT` | `parafat.setPara(DC_VOLT_THD, val, 1, 2);` |

### DI 类型（1 个 case，3 个 if 分支）— 从 ~30 行变 ~10 行

```cpp
    case SET_DI_TYPE:
    {
        uint16_t pid;
        uint8_t pos;
        if (ch <= 4)      { pid = DI_ALARM_TYPE1; pos = ch - 1; }
        else if (ch <= 8) { pid = DI_ALARM_TYPE2; pos = ch - 5; }
        else              { pid = DI_ALARM_TYPE3; pos = ch - 9; }
        parafat.setPara(pid, val, pos, 1);
        DiSecondType[ch-1] = val;
        ret = true;
        break;
    }
```

### DI 模式 — 不能简化（内部用 Bitmap 位操作，需要 getPara→SetBit→setPara）

保持原样。

### SET_ALARM_EN — 保持原样（已被注释）

---

## 步骤 10：简化 `User/DoConfig.cpp` — ~12 处

新 `setPara` 内部处理高低 16 位拼接，调用方一行搞定。

| 参数 | 改为 |
|------|------|
| CH1/CH2 下电电压 | `parafat.setPara(pid, val, 0, 2);` |
| CH1/CH2 恢复电压 | `parafat.setPara(pid, val, 1, 2);` |
| CH1/CH2 电量阈值 | `parafat.setPara(pid, val, 0, 2);` |
| CH1/CH2 容量阈值 | `parafat.setPara(pid, val, 1, 2);` |
| CH1/CH2 下电模式 | `parafat.setPara(pid, val, 0, 2);` |
| CH1/CH2 延时时间 | `parafat.setPara(pid, val, 1, 2);` |

定时/免责时段（`DO_DOWN_CHx_PARA3~6`）是自定义打包结构，保持原 `setPara(pid, tmpdata)` 不变（默认 type=4）。

---

## 不修改的文件

| 文件 | 原因 |
|------|------|
| `FunCallBack.cpp` 20 处 | 全部 4B float，默认参数不改 |
| `PbBatteryManager.cpp` 8 处 | 拼接后整体写入，不改 |
| `alarmType.cpp` 1 处 | 整体写入，不改 |
| `MenuActive.cpp` 密码 1 处 | 默认 type=4，不改 |
| `parafat.h` / `parafat.cpp` | 死代码（不在 Keil 工程），不必改 |

---

## 缓冲区布局

```
偏移     大小    用途
0-1      2B      当前 index（%o/%o 用）
2-3      2B      总条数（$o 用）
4-7      4B      时间戳指针（Line 2 第 1 个 %l）
8        1B      时间戳 index
9        1B      子段名 index
10-13    4B      子段名指针（Line 3 第 1 个 %l）
14       1B      Old index（Line 4 第 1 个 %l）
15       1B      New index（Line 4 第 2 个 %l）
16-19    4B      Old 值指针（Line 4 第 1 个 %l）
20-23    4B      New 值指针（Line 4 第 2 个 %l）
24-25    2B      上次 index 快照（去重用）
26-27    2B      上次 count 快照
```

---

## 验证

| # | 验证项 |
|---|--------|
| 1 | 编译无报错 |
| 2 | 主菜单 → 历史记录 → 见 "操作日志" |
| 3 | 修改单值参数（校准）→ Line3 显示整体名，Old/New 十六进制 |
| 4 | 修改双值参数（告警阈值）→ Line3 显示子段名（如 "交流过压阈值"） |
| 5 | 修改四值参数（PB_EN_PARA）→ Line3 显示对应子段名 |
| 6 | 上/下键翻页正常，时间戳正确 |
| 7 | 告警日志 `warnLog` 不受影响 |
| 8 | `bash check_gbk.sh` 零报错 |
