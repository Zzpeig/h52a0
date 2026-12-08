# PbBatteryManager 类功能分析与BUG报告

> **分析日期**: 2026-06-30  
> **文件**: `User/PbBatteryManager.h` (419行), `User/PbBatteryManager.cpp` (2108行)  
> **类名**: `PbBatteryManager`  
> **全局实例**: `gBatteryManager`

---

## 一、功能概述

`PbBatteryManager` 是铅酸电池管理系统的核心控制类，负责整个电池组的充放电管理、SOC/SOH估算、限流调压、故障检测等关键功能。

### 1.1 核心数据结构

| 结构体 | 用途 |
|--------|------|
| `BatChannelInfo` | 单通道电池信息（容量、电流、SOC、SOH、安时累计等） |
| `BatResetCtrl` | SOC/SOH重置控制器（目标值、通道号、重置请求标记） |
| `BatTestResultTypeDef` | 电池放电测试结果（容量、时长、结束电压） |

### 1.2 枚举定义

| 枚举 | 取值 | 说明 |
|------|------|------|
| `ChargeMode_E` | Idle/Float/Equal/Test | 充电模式 |
| `ChargeStatus_E` | Idle/Float/Equal/Test/DisCharge/Fault | 工作状态 |
| `VolAdjState_E` | Idle/Up/Down | 电压调节方向 |
| `VolLockState_E` | Idle/Lock | 电压锁定状态 |
| `TrackingMode` | GlobalTracking/SingleTracking | 限流跟踪模式 |
| `ChangeMode` | EnterToEqual/ExitFromEqual/EnterToTest/ExitFromTest | 模式切换命令 |

### 1.3 核心功能模块

#### (1) 状态机调度 — `CurLimitAndVolAdj()`
主循环入口，每调用周期执行一次：
```
时间差计算 → 总充电参数计算 → 故障检查 → 状态分发 → 硬件电压输出
```
按 `m_workStatus` 分发到 **6 个子状态**：Idle / Float+Equal（充电态） / DisCharge / Test / Fault。

#### (2) SOC/SOH 估算 — `CalcSocSoh()`
- **安时积分法**：基于 `chargeAh - dischargeAh` 计算 SOC 增量（0.01%精度）
- **安时余数保留**：不满 1% 的安时量通过 `lastAh[]` 保留到下一周期累加
- **电压修正**：浮充态 + 低尾电流条件 → 满充电压校准 SOC 至 ~95%
- **亏电校准**：电压 ≤ 40V → SOC 强制归零
- **SOH 计算**：`SOH = actualCap / ratedCapFixed × 10000`
- **CRC8 备份**：SOC/SOH 保存到 RTC 备份寄存器，上电自动恢复

#### (3) 恒流调压 — `HandleCCAdjSubState()`
- 基于目标限流值与实际电流偏差的 PID 式调节
- **滞后阈值**：小偏差静止区，防止频繁抖动
- **积分阻尼**：抑制超调
- **换向锁死**：检测方向反复切换时锁定方向
- **连续同向过滤**：需连续多次同方向才执行调节
- **动态步长**：大偏差大步长，小偏差小步长
- **升压条件**：仅在电流 < 98% 目标限流值时才允许升压

#### (4) 安时累计 — `UpdateBatCurrent()`
- 基于 FreeRTOS Tick 精确计算时间差
- 核心公式：`0.0001Ah = (0.01A × ms) / 36000`
- 双层时间差防护：最小 1ms → 最大 2000ms
- 超分流器量程电流直接拒绝累计
- 每周期立即更新 SOC/SOH

#### (5) 故障检测 — `CheckFaultState()`
- **电流传感器故障**：`|batCurrent| > diverterRange × 100`
- **电池电压异常**：`batVoltage < lowLimitVoltage - 100`
- 所有通道有任意故障 → 整体进入 FaultStatus
- 故障清除需连续 N 次无故障（防抖）

#### (6) 电池测试 — `HandleTestState()`
- 强制输出测试电压（不低于低压保护值）
- 退出条件：实际电压低于设定值 OR 时长超限 OR 手动退出
- 计算放电容量：`totalDisChargeAh[测试后] - totalDisChargeAh[测试前]`

#### (7) 参数持久化
- 通过 `parafat` 存储系统读写 Flash
- 支持的参数组：`PB_FLOAT_EQUAL`(浮充/均充电压)、`PB_TEST_LOW`(测试/低压保护)、`PB_CUR_EN`(通道使能)、`PB_CUR_RANGE`(分流器量程)、`PB_RATE_CAP`(额定容量)、`PB_EN_PARA`(控制参数)、`PB_SET_THD`(电流阈值)、`PB_SET_DELAY`(延时设置)

---

## 二、BUG 详细分析

### 🔴 BUG #1（严重）：`UpdateBatCurrent()` 通道越界检查在数组访问之后

**位置**: `PbBatteryManager.cpp:756-758`

```cpp
void PbBatteryManager::UpdateBatCurrent(uint8_t ch, int32_t cur001A)
{
    // 1. 安全校验：通道越界/类未初始化 直接返回
    if(m_batCh[ch].chargeChEn == false) return;  // ← 第756行：先访问数组
    if(ch >= BATTERY_CHANNEL_MAX || !this->m_isInitOk) return;  // ← 第758行：后检查越界
```

**问题**: 当 `ch >= BATTERY_CHANNEL_MAX` 时，第 756 行已经越界访问了 `m_batCh[ch]`。顺序应颠倒：先检查 `ch` 合法性，再访问数组。

**风险**: 非法通道号导致内存越界读取，可能读取到其他内存区域的数据，产生不可预测行为或 HardFault。

**修复建议**:
```cpp
if(ch >= BATTERY_CHANNEL_MAX || !this->m_isInitOk) return;
if(m_batCh[ch].chargeChEn == false) return;
```

---

### 🔴 BUG #2（严重）：`UpdateBatCurrent()` 未初始化变量 `addAh`

**位置**: `PbBatteryManager.cpp:784-801`

```cpp
int32_t addAh;              // ← 声明但未初始化

if(addAh != 0)              // ← 第788行：使用未初始化的值！
{
    if(cur001A > 0)
    {
        addAh = static_cast<int32_t>(cur001A * timeDiffMs) / TIME_CONVERT_CONSTANT;
        m_batCh[ch].chargeAh += addAh;
    }
    else if(cur001A < ENTER_DISCHARGE_THRESHOLD)
    {
        addAh = static_cast<int32_t>(abs(cur001A) * timeDiffMs) / TIME_CONVERT_CONSTANT;
        m_batCh[ch].dischargeAh += addAh;
    }
}
```

**问题**: `addAh` 声明时未初始化，在 `if(addAh != 0)` 中使用了一个不确定的栈值。由于 `addAh` 恰好在 `chargeAh` 和 `dischargeAh` 的赋值分支中才被赋值，第一次检查 `addAh != 0` 时，它的值是未定义的。

**风险**: 如果栈上残留值恰好为 0，所有安时累计被跳过，SOC 永远不更新。如果残留值非 0，`cur001A` 可能为 0 时仍进入分支但不会累加任何值（因为只有 `cur001A > 0` 或 `< threshold` 才累加），结果是在 `cur001A` 在 0 到 `ENTER_DISCHARGE_THRESHOLD`(-100) 之间的带隙值不会累加任何安时。

**修复建议**: 删除 `if(addAh != 0)` 检查，直接在分支中计算 `addAh`：
```cpp
if(cur001A > 0)
{
    int32_t addAh = static_cast<int32_t>(cur001A * timeDiffMs) / TIME_CONVERT_CONSTANT;
    if(addAh != 0) m_batCh[ch].chargeAh += addAh;
}
else if(cur001A < ENTER_DISCHARGE_THRESHOLD)
{
    int32_t addAh = static_cast<int32_t>(abs(cur001A) * timeDiffMs) / TIME_CONVERT_CONSTANT;
    if(addAh != 0) m_batCh[ch].dischargeAh += addAh;
}
```

---

### 🟡 BUG #3（中等）：`HandleIdleState()` 测试入口路径不可达

**位置**: `PbBatteryManager.cpp:257-295`

```cpp
void PbBatteryManager::HandleIdleState(void)
{
    // 1. 进入充电态
    if (m_totalChargeCur >= ENTER_DISCHARGE_THRESHOLD && !m_enterTestCtr)
    {
        // ... FloatStatus
    }
    // 2. 进入放电态
    else if (m_totalChargeCur < ENTER_DISCHARGE_THRESHOLD && !m_enterTestCtr)
    {
        // ... DisChargeStatus
    }
    // 3. 进入测试态 ← 不可达！
    else if (m_enterTestCtr)
    {
        // ... TestStatus
    }
    else
    {
        // 空闲态默认电压
    }
}
```

**问题**: `ENTER_DISCHARGE_THRESHOLD = -100`。条件 1 检查 `current >= -100`，条件 2 检查 `current < -100`，两者覆盖了所有可能的电流值。只有当 `m_enterTestCtr == true` 且两个分支的条件都为 false 时才进入第 3 个分支，但这不可能同时满足——因为第一个条件用 `&& !m_enterTestCtr` 排除，所以当 `m_enterTestCtr == true` 时：
- 如果 `current >= -100`：条件 1 的 `!m_enterTestCtr` 为 false，不进分支 1
- 如果 `current < -100`：条件 2 的 `!m_enterTestCtr` 为 false，不进分支 2
- 此时条件 3 `m_enterTestCtr` 为 true → **这一路径实际上是可达的！**

我之前的分析有误。让我重新验证：当 `m_enterTestCtr == true` 时：
- 条件 1: `current >= -100 && false` → false
- 条件 2: `current < -100 && false` → false
- 条件 3: `true` → **可达！进入 TestStatus**

但这里有个**真正的问题**：当 `m_enterTestCtr == true` 时，当前电流可能 >= -100（充电中），但状态机会立刻跳到测试模式。测试模式期望的是放电，如果此时正在充电，`m_totalChargeCur` 可能为正，进入测试态后可能立刻触发退出条件（电压低于设定值）或因电流波动导致行为异常。

**风险**: 中等。测试态入口没有限制必须 Idle/Discharge 状态才能进入，充电中进入测试可能导致异常。

**修复建议**: 建议将条件 3 移到条件 1 和 2 之前，或在条件中增加 `m_enterTestCtr` 的优先级判断。

---

### 🟡 BUG #4（中等）：`HandleCCAdjSubState()` 稳定/不稳定状态滞后阈值相同

**位置**: `PbBatteryManager.cpp:934-940`

```cpp
float dynamicHysteresisFloat = 0.0f;
if (m_isCurStable) {
    dynamicHysteresisFloat = static_cast<float>(HYSTERESIS_THRESHOLD) * 0.5f; // 注释说1.3f
} else {
    dynamicHysteresisFloat = static_cast<float>(HYSTERESIS_THRESHOLD) * 0.5f; // 注释说0.2f（推测）
}
```

**问题**: 稳定和不稳定两种状态的 `dynamicHysteresis` 计算完全相同（都是 `× 0.5f`）。根据原始注释的意图（稳定时放大阈值防止抖动，不稳定时减小阈值快速响应），这里显然两个分支少了差异化系数。注释中提到了 `1.3f` 和另一个值但被注释掉，实际代码无差异。

**风险**: 滞后阈值在两种场景下相同，可能导致系统在电流波动较大（非稳定态）时的响应不够灵敏，或在稳定态时仍容易触发误调节。

**修复建议**: 根据设计意图恢复差异化（例如稳定态 ×1.0~1.5f，非稳定态 ×0.2~0.3f）。

---

### 🟡 BUG #5（中等）：`HandleChargingState()` 临界区后修改状态

**位置**: `PbBatteryManager.cpp:347-355`

```cpp
    taskEXIT_CRITICAL();  // ← 临界区结束

    // 5. 充电切放电/空闲判断
    if (m_totalChargeCur < ENTER_DISCHARGE_THRESHOLD)
    {
        m_workStatus = DisChargeStatus;  // ← 无保护的状态修改
        m_adjTargetVol = floatVol;
        m_disChageTimer = 0;
    }
```

**问题**: 退出临界区后直接修改 `m_workStatus` 等共享变量。如果状态机在 FreeRTOS 任务中被调度，其他任务可能在临界区外读取到不一致的中间状态。

**风险**: 中等。取决于系统的任务优先级和调度时机，可能导致电压输出与状态不一致。

**修复建议**: 将该判断移至 `taskEXIT_CRITICAL()` 之前。

---

### 🟡 BUG #6（中等）：`CurLimitAndVolAdj()` 故障态重复分发

**位置**: `PbBatteryManager.cpp:221-253`

```cpp
// 5. 故障检查（最高优先级）
if (CheckFaultState())
{
    HandleFaultState();
    HardwareSetSysVoltage(m_adjTargetVol);
    return;
}

// 6. 状态机核心逻辑
switch (m_workStatus)
{
    // ...
    case FaultStatus:
        HandleFaultState();
        break;
    // ...
}
```

**问题**: `CheckFaultState()` 内部会将 `m_workStatus` 设置为 `FaultStatus`（第 855 行），然后在上层已提前 return。但 switch 语句中仍有 `FaultStatus` 分支，这个分支在 `CheckFaultState()` 返回 false 时才会走到，此时 `m_workStatus` 只能是之前某次故障后被手动设置但故障已清除的状态。

不过这里的真正问题是：`CheckFaultState()` 返回 true（有故障）时直接 `HandleFaultState()` 返回；而当故障清除时，`CheckFaultState()` 返回 false，switch 中的 `FaultStatus` 分支仍然会执行 `HandleFaultState()`。而 `HandleFaultState()` 内部检查 `m_faultStateDebounceCnt` 来清除故障状态。所以逻辑上可行，但显得冗余——CheckFaultState 已做了故障判断和状态设置，switch 又做了一遍。

**风险**: 低。逻辑冗余但不会出错。

---

### 🟢 BUG #7（低）：`GetBatSoc()` 错误时返回 1 而非 0

**位置**: `PbBatteryManager.cpp:1293-1298`

```cpp
uint16_t PbBatteryManager::GetBatSoc(uint8_t ch)
{
    if(ch >= BATTERY_CHANNEL_MAX || !this->m_isInitOk) return 1;  // ← 返回1
    return m_batCh[ch].soc;
    return 0;  // ← 不可达
}
```

**问题**: 通道越界或未初始化时返回 `1`（即 0.01%），调用方可能误认为 SOC = 0.01%。应返回 `0` 或 `0xFFFF`（无效值）。另外第 1298 行的 `return 0` 不可达。

**修复建议**: 改为 `return 0;` 或定义一个 `SOC_INVALID` 宏。

---

### 🟢 BUG #8（低）：`HandleFloatLockSubState()` 未使用参数 `floatVol`

**位置**: `PbBatteryManager.cpp:1163-1173`

```cpp
void PbBatteryManager::HandleFloatLockSubState(uint32_t lowLimitVoltage, uint32_t floatVol)
{
    if (m_adjTargetVol < lowLimitVoltage)
    {
        m_adjTargetVol = lowLimitVoltage;
    }
    m_volAdjDir = VolAdjDirIdle;
}
```

**问题**: 参数 `floatVol` 声明但未使用。函数仅设置了低压保护，但没有将 `m_adjTargetVol` 钳位到 `floatVol` 上限。调用处已经在上层 `HandleChargingState()` 中做了钳位（第 342-345 行），但对于浮充锁定子状态，预期应当是强制浮充电压。代码缺少 `m_adjTargetVol = floatVol;`。

**风险**: 低。上层已有钳位，但语义上不完整。

**修复建议**: 添加 `m_adjTargetVol = floatVol;` 或至少钳位上限。

---

### 🟢 BUG #9（低）：`HandleCCAdjSubState()` 类型错误

**位置**: `PbBatteryManager.cpp:975`

```cpp
uint32_t curAdjDir = VolAdjDirIdle;  // ← 应为 VolAdjState_E
```

**问题**: `curAdjDir` 声明为 `uint32_t`，但赋值为枚举 `VolAdjState_E` 值，并与同类型的 `m_prevAdjDir` 比较（第 991、1000 行）。虽然隐式转换能工作，但类型不一致可能在某些编译器上产生警告，且降低了代码可读性。

**修复建议**: 改为 `VolAdjState_E curAdjDir = VolAdjDirIdle;`

---

### 🟢 BUG #10（低）：`CalcSocSoh()` 中的静态变量设计问题

**位置**: `PbBatteryManager.cpp:580-582`

```cpp
static int16_t soc_permil[BATTERY_CHANNEL_MAX] = {0};
static int16_t soh_permil[BATTERY_CHANNEL_MAX] = {0};
static int32_t lastAh[BATTERY_CHANNEL_MAX] = {0};
```

**问题**: 这些 `static` 变量在函数作用域内是全局持久的。当前只有 `gBatteryManager` 一个实例，所以没问题。但如果将来创建第二个实例，两个实例会共享同一个 `soc_permil`/`soh_permil`/`lastAh` 数组，导致 SOC 数据混乱。

**风险**: 低（当前单实例）。

**修复建议**: 将这些静态数组提升为类成员变量。

---

### 🟢 BUG #11（低）：`HandleTestState()` 静态变量同问题

**位置**: `PbBatteryManager.cpp:420`

```cpp
static uint32_t preTestDischargeAh[BATTERY_CHANNEL_MAX] = {0};
```

同 BUG #10，多实例场景会出问题。

---

### 🟢 BUG #12（低）：`LoadBattPara()` 每次启动重置 `actualCap`

**位置**: `PbBatteryManager.cpp:1414-1417`

```cpp
m_batCh[0].actualCap = m_batCh[0].ratedCapFixed;
m_batCh[1].actualCap = m_batCh[1].ratedCapFixed;
m_batCh[2].actualCap = m_batCh[2].ratedCapFixed;
m_batCh[3].actualCap = m_batCh[3].ratedCapFixed;
```

**问题**: 每次上电时 `actualCap` 被重置为 `ratedCapFixed`，这意味着电池容量衰减（SOH 下降的关键输入）在重启后丢失。而 SOC/SOH 本身通过 RTC 备份寄存器恢复，但 `actualCap` 是 SOH 计算的分子，重启后回满会导致 SOH 误判。

**风险**: 低到中等。取决于系统是否频繁重启，以及 SOH 是否也保存恢复了。如果 SOH 从备份恢复但 actualCap 没恢复，SOH 在下一次 `CalcSocSoh` 中会被重新计算为 10000（因为 `actualCap = ratedCapFixed`），导致 SOH 数据异常。

**修复建议**: 将 `actualCap` 也持久化保存和恢复，或在 `LoadBattPara` 中根据恢复的 SOH 反算 `actualCap`：
```cpp
m_batCh[i].actualCap = (uint16_t)((uint32_t)m_batCh[i].ratedCapFixed * m_batCh[i].soh / 10000);
```

---

### 🟢 BUG #13（低）：安时积分计算可能的精度损失

**位置**: `PbBatteryManager.cpp:656`

```cpp
int32_t delta_temp = (net_ah_raw) / actual_cap;
```

**问题**: `net_ah_raw` 单位是 0.0001Ah，`actual_cap` 单位是 1Ah。当 `net_ah_raw = 500`（0.05Ah）除以 `actual_cap = 100`（100Ah）时，整数除法结果为 0，导致很多微小的安时变化被丢弃。虽然有余数保留机制（line 670 `lastAh[ch] = net_ah_raw % actual_cap`），但如果 `actualCap` 很大（如 500Ah），则需要累计 5000000 个 0.0001Ah 单位（500Ah）的净变化才能产生 1 个 SOC 0.01% 的变化，意味着 SOC 在小电流场景下可能长时间不更新。

**风险**: 低。SOC 精度在 0.01% 级别合理，但对于大容量电池，SOC 更新时间可能较长。

**修复建议**: 可考虑在计算 `delta_soc_permil` 时将 `net_ah_raw` 放大或使用更高精度的中间量。或增加一个最小变化量阈值，在累计多周期余数后统一结算。

---

## 三、代码质量评估

### 优点

| 方面 | 评价 |
|------|------|
| **架构设计** | 状态机清晰，6 状态分工明确，子状态嵌套合理 |
| **防抖机制** | 多处使用防抖计数器（`STATE_SWITCH_DEBOUNCE_CNT`），有效抑制状态抖动 |
| **溢出防护** | `SafeGetTickTimeDiffMs()` 完美处理 FreeRTOS Tick 回卷；多处 `UINT32_MAX` 检查 |
| **数据完整性** | SOC/SOH 备份到 RTC 寄存器 + CRC8 校验，异常恢复能力强 |
| **抗振荡** | 恒流调压算法设计了滞后、积分阻尼、换向锁死、连续同向过滤 4 层抗振荡 |
| **参数持久化** | 所有关键参数通过 `parafat` 存储到 Flash，支持读出和重置 |
| **代码注释** | 有中文注释说明逻辑意图 |

### 待改进

| 方面 | 说明 |
|------|------|
| **临界区管理** | 部分状态修改在 `taskEXIT_CRITICAL()` 之后执行，可能有不一致风险 |
| **类型一致性** | `uint32_t` 用于枚举值（`curAdjDir`）、`static` 变量使用 |
| **代码重复** | `soc_permil` 边界检查在多处重复出现 |
| **Float 使用** | 嵌入式环境中大量 float 运算，考虑定点数优化 |
| **魔法数字** | 部分阈值（如 `ENTER_DISCHARGE_THRESHOLD = -100`）缺少物理含义注释 |

---

## 四、总结

| 严重程度 | 数量 | 描述 |
|----------|------|------|
| 🔴 严重 | 2 | BUG #1 越界访问、BUG #2 未初始化变量 |
| 🟡 中等 | 4 | BUG #3~6 状态逻辑/滞后阈值/临界区/冗余分发 |
| 🟢 低 | 7 | BUG #7~13 返回码/未使用参数/类型/静态变量/actualCap重置/精度 |

**最优先修复**: BUG #1（越界）和 BUG #2（未初始化），两者均可能导致运行时异常或数据错误。
