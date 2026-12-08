# 运行记录 + 监控事件 — 显示界面方案（第一步）

## 前提

- `Drivers/BSP/RunMon/RunMon.h` 和 `RunMon.cpp` 已生成
- `InitAllFunAndPara.cpp` 中 `runLog_Init`/`eventLog_Init` 已添加
- `freertos_demo.cpp` 中 `tickRunMonCountdown`/`tickEventMonCheck` 已添加

---

## 菜单层级

```
主菜单 → 参数设置
           ├── 密码输入
           ├── 告警设置
           ├── 铅酸电池设置
           ├── 下电设置
           ├── 操作日志
           ├── 监控设置              ← 新增
           │     ├── 采样间隔: %ds
           │     ├── 周期变量设置      ← 翻页选 enable/disable
           │     └── 事件变量设置      ← 翻页选 enable/disable
           ├── 运行记录              ← 新增（浏览页）
           └── 事件记录              ← 新增（浏览页）
```

---

## 屏幕布局

### 运行记录（4 行，参照 `itemHistoryMenu`）

```
Line 1: "%o/$o"     →  1/10000       计数器
Line 2: "%l"        →  时间戳          ShowTimeText
Line 3: "%l"        →  变量中文名      查 runMonNameTable
Line 4: "%l"        →  值（按类型格式化）
```

### 事件记录（4 行）

```
Line 1: "%o/$o"     →  1/2000
Line 2: "%l"        →  时间戳
Line 3: "%l"        →  事件名          查 eventMonNameTable
Line 4: "%l"        →  值（按类型格式化）
```

### 监控设置（可滚动）

```
Line 1: 采样间隔: %d s       (MODIFI_PARA，按上下键 ±5s)
Line 2: 周期变量设置            (NEXT_SCREEN，进入变量列表)
Line 3: 事件变量设置            (NEXT_SCREEN，进入事件列表)
```

### 周期变量设置子页（翻页式，每屏 1 个变量）

```
Line 1: %O/$O             当前变量序号/总数
Line 2: %l                 变量名（取 runMonNameTable）
Line 3: 使能: %l           开/关 (MODIFI_PARA，直接改 g_monVarTable[i].enabled)
```

事件变量设置子页同样模式。

---

## 缓冲区布局（40 字节）

### 运行记录 / 事件记录

```
偏移     大小    用途
0-1      2B      当前 index（%o/%o 用）
2-3      2B      总条数（$o 用）
4-7      4B      时间戳列表指针（Line2 第 1 个 %l）
8        1B      时间戳 index
9        1B      变量名 index
10-13    4B      变量名列表指针（Line3 第 1 个 %l）
14       1B      值 index（Line4 第 1 个 %l）
16-19    4B      值列表指针（Line4 第 1 个 %l）
20-21    2B      上次 index 快照
22-23    2B      上次 count 快照
```

### 运行记录 > 监控设置子页

```
偏移     大小    用途
0-1      2B      当前序号（%O 用），初始 1
2-3      2B      总数（$O 用）
4-7      4B      变量名列表指针
8        1B      变量名 index
9        1B      开关 index
10-14    —       变量使能值 (uint8_t)
```

---

## 修改步骤

### 步骤 1：`MenuItem.cpp` — 加 Item 指针（约第 26 行后）

```cpp
Item *pRunLogMenu       = NULL;  // 运行记录页
Item *pEventLogMenu     = NULL;  // 事件记录页
Item *pRunMonSetMenu    = NULL;  // 监控设置页
Item *pMonVarSelMenu    = NULL;  // 周期变量选择子页
Item *pEventVarSelMenu  = NULL;  // 事件变量选择子页
```

### 步骤 2：`MenuItem.cpp` — 加中文名表（约第 594 行 `paraSubNameTable` 之前或之后）

```cpp
// ========== 运行记录/事件 中文名表（索引 = mon_id） ==========
const uint8_t *runMonNameTable[MON_VAR_COUNT] = {
    (const uint8_t *)"系统电压",    // 0
    (const uint8_t *)"电池电流1",  // 1
    (const uint8_t *)"电池电流2",  // 2
    (const uint8_t *)"整流总电流", // 3
    (const uint8_t *)"光伏总电流", // 4
    // 5~49 预留，不显示的用 "" 占位即可
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
};

const uint8_t *eventMonNameTable[EVENT_MON_COUNT] = {
    (const uint8_t *)"系统电压变位", // 0
    // 1~19 预留
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
    (const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",(const uint8_t *)"",
};
```

### 步骤 3：`MenuItem.cpp` — 加布局函数

在 `itemParaOpLogMenu` 函数之后，加以下 5 个布局函数：

#### 3a. 运行记录布局

```cpp
uint8_t itemRunLogMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 24);
    DISPLAY_BUFF(0) = 1;

    pRunLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRunLogMenu, (uint8_t *)"%o/$o",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)),  ADDR8(DISPLAY_BUFF(8)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(10)), ADDR8(DISPLAY_BUFF(9)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(16)), ADDR8(DISPLAY_BUFF(14)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}
```

#### 3b. 事件记录布局

```cpp
uint8_t itemEventLogMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 24);
    DISPLAY_BUFF(0) = 1;

    pEventLogMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pEventLogMenu, (uint8_t *)"%o/$o",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)),  ADDR8(DISPLAY_BUFF(8)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(10)), ADDR8(DISPLAY_BUFF(9)),  NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(16)), ADDR8(DISPLAY_BUFF(14)), NONE_DO);
    DISPLAY_ITEM_END(NULL);
    return 0;
}
```

#### 3c. 监控设置布局

```cpp
uint8_t itemRunMonSetMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 40);
    pRunMonSetMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pRunMonSetMenu, (uint8_t *)"采样间隔: %d s",
                 (uint8_t *)&g_sample_interval_s, NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"周期变量设置",
                 NULL, (uint8_t *)(&pMonVarSelMenu), NEXT_SCREEN);
    DISPLAY_ITEM(NULL, (uint8_t *)"事件变量设置",
                 NULL, (uint8_t *)(&pEventVarSelMenu), NEXT_SCREEN);
    DISPLAY_ITEM_END(NULL);
    return 0;
}
```

#### 3d. 周期变量选择子页

```cpp
// 开关列表（用于 %l 显示使能/禁用）
const uint8_t *onoffList_mon[] = {(const uint8_t *)"禁用", (const uint8_t *)"启用", NULL};

uint8_t itemMonVarSelMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    DISPLAY_BUFF(0) = 1;

    pMonVarSelMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pMonVarSelMenu, (uint8_t *)"%O/$O",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)), ADDR8(DISPLAY_BUFF(8)), NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"使能: %l",
                 onoffList_mon, ADDR8(DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}
```

#### 3e. 事件变量选择子页

与周期变量选择子页完全相同的模式，只是指针不同：

```cpp
uint8_t itemEventVarSelMenu(Display *_display)
{
    memset(ADDR8(DISPLAY_BUFF(0)), 0, 20);
    DISPLAY_BUFF(0) = 1;

    pEventVarSelMenu = DISPLAY_ITEM_BUFF;
    DISPLAY_ITEM(pEventVarSelMenu, (uint8_t *)"%O/$O",
                 ADDR8(DISPLAY_BUFF(0)), NULL, MODIFI_PARA);
    DISPLAY_ITEM(NULL, (uint8_t *)"%l",
                 ADDR(DISPLAY_BUFF(4)), ADDR8(DISPLAY_BUFF(8)), NONE_DO);
    DISPLAY_ITEM(NULL, (uint8_t *)"使能: %l",
                 onoffList_mon, ADDR8(DISPLAY_BUFF(10)), MODIFI_PARA);
    DISPLAY_ITEM_END(NULL);
    return 0;
}
```

### 步骤 4：`MenuItem.cpp` — 加菜单条目

在 `itemParamSetMenu` 中，"操作日志" 之后加 3 行：

```cpp
    DISPLAY_ITEM(NULL, (uint8_t *)"监控设置", NULL, (uint8_t *)(&pRunMonSetMenu),   NEXT_SCREEN);
    DISPLAY_ITEM(NULL, (uint8_t *)"运行记录", NULL, (uint8_t *)(&pRunLogMenu),      NEXT_SCREEN);
    DISPLAY_ITEM(NULL, (uint8_t *)"事件记录", NULL, (uint8_t *)(&pEventLogMenu),    NEXT_SCREEN);
```

### 步骤 5：`MenuItem.cpp` — screenMessageArray 注册

在注册表中 `&pParaOpLogMenu` 行之后加：

```cpp
    &pRunLogMenu,       itemRunLogMenu,       ShowRunLog,
    &pEventLogMenu,     itemEventLogMenu,     ShowEventLog,
    &pRunMonSetMenu,    itemRunMonSetMenu,    SetRunMonPara,
    &pMonVarSelMenu,    itemMonVarSelMenu,    ShowMonVarSel,
    &pEventVarSelMenu,  itemEventVarSelMenu,  ShowEventVarSel,
```

### 步骤 6：`MenuItem.h` — 加声明

```cpp
uint8_t itemRunLogMenu(Display *_display);
uint8_t itemEventLogMenu(Display *_display);
uint8_t itemRunMonSetMenu(Display *_display);
uint8_t itemMonVarSelMenu(Display *_display);
uint8_t itemEventVarSelMenu(Display *_display);
```

### 步骤 7：`MenuActive.h` — 加声明

```cpp
uint8_t ShowRunLog(Display *_display);
uint8_t ShowEventLog(Display *_display);
uint8_t SetRunMonPara(Display *_display);
uint8_t ShowMonVarSel(Display *_display);
uint8_t ShowEventVarSel(Display *_display);
```

### 步骤 8：`MenuActive.cpp` — 加激活函数

#### 8a. 值格式化辅助函数

```cpp
// 根据 MonValueType 格式化 uint32_t 为字符串列表
static uint8_t **runMonValText(uint32_t val, uint8_t val_type)
{
    static uint8_t bufA[24], bufB[24];
    static uint8_t *listA[] = {bufA, NULL};
    static uint8_t *listB[] = {bufB, NULL};
    static uint8_t toggle = 0;
    uint8_t **list = (toggle ^= 1) ? listA : listB;
    uint8_t *buf = list[0];

    switch (val_type) {
        case 0:  snprintf((char *)buf, 24, "Val:%d",   (int16_t)val);  break;
        case 1:  snprintf((char *)buf, 24, "Val:%u",   (uint16_t)val); break;
        case 2:  snprintf((char *)buf, 24, "Val:%ld",  (int32_t)val);  break;
        default: snprintf((char *)buf, 24, "Val:%lu",  val);           break;
    }
    return list;
}
```

#### 8b. ShowRunLog

```cpp
uint8_t ShowRunLog(Display *_display)
{
    if (_display == NULL) return 0;

    uint32_t rawCount = runLog_GetCount();
    if (rawCount == 0) return 0;
    VALU16(DISPLAY_BUFF(2)) = (uint16_t)rawCount;

    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    // 去重
    if (VALU16(DISPLAY_BUFF(0)) == VALU16(DISPLAY_BUFF(20))
        && VALU16(DISPLAY_BUFF(2)) == VALU16(DISPLAY_BUFF(22)))
        return 0;
    VALU16(DISPLAY_BUFF(20)) = VALU16(DISPLAY_BUFF(0));
    VALU16(DISPLAY_BUFF(22)) = VALU16(DISPLAY_BUFF(2));

    uint32_t readIdx = VALU16(DISPLAY_BUFF(0)) - 1;
    extern const uint8_t *runMonNameTable[];
    extern const uint8_t *recordUnvail1[];
    extern const uint8_t *recordUnvail2[];

    RunMonRecord rec;
    if (!runLog_Read(readIdx, &rec)) {
        VOID_VALU(DISPLAY_BUFF(4))  = recordUnvail1;
        VOID_VALU(DISPLAY_BUFF(10)) = recordUnvail2;
        VOID_VALU(DISPLAY_BUFF(16)) = recordUnvail2;
        return 0;
    }

    // Line 2: 时间戳
    uint32_t ts_sec = rec.ts_min * 60;
    VOID_VALU(DISPLAY_BUFF(4)) = ShowTimeText(ts_sec);
    DISPLAY_BUFF(8) = 0;

    // Line 3: 变量名
    if (rec.mon_id < MON_VAR_COUNT && runMonNameTable[rec.mon_id][0] != '\0') {
        static const uint8_t *list[2];
        list[0] = runMonNameTable[rec.mon_id];
        list[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)list;
    } else {
        VOID_VALU(DISPLAY_BUFF(10)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(9) = 0;

    // Line 4: 值
    VOID_VALU(DISPLAY_BUFF(16)) = runMonValText(rec.value, rec.val_type);
    DISPLAY_BUFF(14) = 0;

    return 1;
}
```

#### 8c. ShowEventLog

与 `ShowRunLog` 完全一致，只改 3 处：`eventLog_GetCount` / `eventLog_Read` / `eventMonNameTable`。

#### 8d. Enter 键确认写入模式（通用方法）

`DISPLAY_ENTER_FLAG` 是 display 框架的全局标志，用户按 Enter 时框架置 1，active 函数检测后执行业务逻辑并清零。

```cpp
// 模式：MODIFI_PARA 负责上下键调值，Enter 时只写一次
if (DISPLAY_ENTER_FLAG == 1) {
    // 执行业务（如保存到 Flash）
    DISPLAY_ENTER_FLAG = 0;
}
```

**所有涉及 Flash 写入的参数修改都用此模式**，避免每次上下键都触发 Flash 写操作。

#### 8e. SetRunMonPara

```cpp
uint8_t SetRunMonPara(Display *_display)
{
    if (g_sample_interval_s < 5)   g_sample_interval_s = 5;
    if (g_sample_interval_s > 3600) g_sample_interval_s = 3600;

    // Enter 键确认后才写 Flash
    if (DISPLAY_ENTER_FLAG == 1) {
        parafat.setPara(PARA_RUNMON_INTERVAL_S, g_sample_interval_s);
        DISPLAY_ENTER_FLAG = 0;
    }
    return 0;
}
```

#### 8f. ShowMonVarSel

```cpp
uint8_t ShowMonVarSel(Display *_display)
{
    if (_display == NULL) return 0;

    extern const uint8_t g_monVarCount;
    VALU16(DISPLAY_BUFF(2)) = g_monVarCount;
    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    uint8_t idx = VALU16(DISPLAY_BUFF(0)) - 1;
    extern const uint8_t *runMonNameTable[];
    extern const uint8_t *recordUnvail2[];

    // Line 2: 变量名
    if (runMonNameTable[idx][0] != '\0') {
        static const uint8_t *list[2];
        list[0] = runMonNameTable[idx];
        list[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)list;
    } else {
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(8) = 0;

    // Line 3: 使能/禁用 — Enter 确认后写 Flash
    if (DISPLAY_ENTER_FLAG == 1) {
        uint8_t newEn = DISPLAY_BUFF(10);
        setMonVarEn(idx, newEn);
        DISPLAY_ENTER_FLAG = 0;
    }
    DISPLAY_BUFF(10) = g_monVarTable[idx].enabled;
    return 0;
}
```

#### 8g. ShowEventVarSel

```cpp
uint8_t ShowEventVarSel(Display *_display)
{
    if (_display == NULL) return 0;

    extern const uint8_t g_eventMonCount;
    VALU16(DISPLAY_BUFF(2)) = g_eventMonCount;
    if (VALU16(DISPLAY_BUFF(0)) > VALU16(DISPLAY_BUFF(2)))
        VALU16(DISPLAY_BUFF(0)) = VALU16(DISPLAY_BUFF(2));
    if (VALU16(DISPLAY_BUFF(0)) < 1)
        VALU16(DISPLAY_BUFF(0)) = 1;

    uint8_t idx = VALU16(DISPLAY_BUFF(0)) - 1;
    extern const uint8_t *eventMonNameTable[];
    extern const uint8_t *recordUnvail2[];

    // Line 2: 事件名
    if (eventMonNameTable[idx][0] != '\0') {
        static const uint8_t *list[2];
        list[0] = eventMonNameTable[idx];
        list[1] = NULL;
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)list;
    } else {
        VOID_VALU(DISPLAY_BUFF(4)) = (void *)recordUnvail2;
    }
    DISPLAY_BUFF(8) = 0;

    // Line 3: 使能/禁用 — Enter 确认后写 Flash
    if (DISPLAY_ENTER_FLAG == 1) {
        uint8_t newEn = DISPLAY_BUFF(10);
        setEventMonEn(idx, newEn);
        DISPLAY_ENTER_FLAG = 0;
    }
    DISPLAY_BUFF(10) = g_eventMonTable[idx].enabled;
    return 0;
}
```

---

## 文件变更清单（本次）

| # | 文件 | 操作 | 大约行数 |
|---|------|------|:---:|
| 1 | `MenuItem.cpp` | 加指针(5) + 名表(2) + 布局函数(5) + 菜单条目(3) + 注册(5) | +~250 行 |
| 2 | `MenuItem.h` | 加 5 行声明 | +5 行 |
| 3 | `MenuActive.h` | 加 5 行声明 | +5 行 |
| 4 | `MenuActive.cpp` | 加辅助函数 + ShowRunLog + ShowEventLog + SetRunMonPara + ShowMonVarSel + ShowEventVarSel | +~120 行 |

---

## 变量对照速查

| 记录类型 | LogRecord 实例 | 日志 API | 中文名表 | 条目数 | Item 指针 | 布局函数 | Active 函数 |
|---------|:---:|------|------|:---:|------|------|------|
| 运行记录 | `runLog` | `runLog_Read`/`runLog_GetCount` | `runMonNameTable` | MON_VAR_COUNT(50) | `pRunLogMenu` | `itemRunLogMenu` | `ShowRunLog` |
| 事件记录 | `eventLog` | `eventLog_Read`/`eventLog_GetCount` | `eventMonNameTable` | EVENT_MON_COUNT(20) | `pEventLogMenu` | `itemEventLogMenu` | `ShowEventLog` |
| 监控设置 | — | — | — | — | `pRunMonSetMenu` | `itemRunMonSetMenu` | `SetRunMonPara` |
| 周期变量选 | — | — | — | — | `pMonVarSelMenu` | `itemMonVarSelMenu` | `ShowMonVarSel` |
| 事件变量选 | — | — | — | — | `pEventVarSelMenu` | `itemEventVarSelMenu` | `ShowEventVarSel` |
