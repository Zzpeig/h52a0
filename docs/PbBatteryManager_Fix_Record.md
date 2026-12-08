# PbBatteryManager 修复记录

> 修复日期：2026-06-30  
> 涉及文件：`User/PbBatteryManager.cpp`、`User/PbBatteryManager.h`

---

## 已修复 BUG

### ✅ #1（严重）：`UpdateBatCurrent()` OOB 检查在数组访问之后

**问题**：越界检查 `if(ch >= BATTERY_CHANNEL_MAX)` 放在 `m_batCh[ch]` 访问之后，若 `ch` 越界则已触发未定义行为。

**修复**：将 OOB 检查移到函数最前面，在任何数组访问之前。

**文件**：`PbBatteryManager.cpp` 第 746 行

---

### ✅ #5（中等）：`HandleChargingState()` 退出临界区后修改状态

**问题**：`m_workStatus` 的修改在退出临界区之后进行，存在状态不一致的竞态风险。

**修复**：将 `m_workStatus` 赋值移到临界区内部。

**文件**：`PbBatteryManager.cpp` — `HandleChargingState()`

---

### ✅ #6（低）：函数返回码不当

**问题**：部分函数返回固定值或调用方未正确使用的返回码。

**修复**：调整为合适的返回类型/返回值。

**文件**：`PbBatteryManager.cpp` — 相关函数

---

### ✅ #7（低）：未使用的函数参数

**问题**：若干函数声明了参数但未实际使用，产生编译警告。

**修复**：移除未使用的参数或标注 `(void)`。

**文件**：`PbBatteryManager.cpp` / `PbBatteryManager.h` — 相关函数声明

---

### ✅ #8（低）：函数调用返回类型不一致

**问题**：调用方期望的返回类型与被调用函数的实际返回类型不匹配。

**修复**：统一函数返回类型。

**文件**：`PbBatteryManager.cpp` / `PbBatteryManager.h`

---

### ✅ #9（低）：`uint32_t` 存储枚举值

**问题**：`curAdjDir`（局部变量）和 `m_prevAdjDir`（成员变量）使用 `uint32_t` 存储 `VolAdjState_E` 枚举值，类型不安全，且导致编译错误 `#513`。

**修复**：
- `PbBatteryManager.h` 第 267 行：`m_prevAdjDir` 类型 `uint32_t` → `VolAdjState_E`
- `PbBatteryManager.cpp` 第 966 行：`curAdjDir` 类型 `uint32_t` → `VolAdjState_E`

**文件**：`PbBatteryManager.cpp`、`PbBatteryManager.h`

---

### ✅ #10（低）：`CalcSocSoh()` 中 `static` 变量多实例共享隐患

**问题**：3 个 `static` 数组存储 SOC/SOH/余数缓存，多实例场景下共享同一份数据，存在数据污染风险。

**修复**：
- `.h`：新增 3 个成员变量：
  - `int16_t m_socPermilCache[BATTERY_CHANNEL_MAX]` — SOC 缓存
  - `int16_t m_sohPermilCache[BATTERY_CHANNEL_MAX]` — SOH 缓存
  - `int32_t m_lastAhCache[BATTERY_CHANNEL_MAX]` — 安时余数缓存
- `.cpp` 删除 `static` 声明，全局替换 `soc_permil` → `m_socPermilCache`、`soh_permil` → `m_sohPermilCache`、`lastAh` → `m_lastAhCache`（共约 24 处引用）
- `.cpp` `InitBatteryManager()` 添加 `memset` 初始化

**文件**：`PbBatteryManager.cpp`、`PbBatteryManager.h`

---

### ✅ #11（低）：`HandleTestState()` 中 `static` 变量多实例共享隐患

**问题**：`static uint32_t preTestDischargeAh[BATTERY_CHANNEL_MAX]` — 与 #10 同类问题。

**修复**：
- `.h`：新增成员变量 `uint32_t m_preTestDischargeAh[BATTERY_CHANNEL_MAX]`
- `.cpp`：删除 `static` 声明，`preTestDischargeAh` → `m_preTestDischargeAh`（3 处引用）
- `.cpp` `InitBatteryManager()` 添加 `memset` 初始化

**文件**：`PbBatteryManager.cpp`、`PbBatteryManager.h`

---

## 复查确认为已修复

### ✅ #2（严重）：`UpdateBatCurrent()` `addAh` 未初始化

**复查结论**：当前代码已通过代码重构消除了风险——原始 `if(addAh != 0)`（先读后写）已改为 `if(cur001A > 0)` / `else if(cur001A < ...)` 结构，`addAh` 只在赋值后使用，**不存在未初始化读取路径**（旧文件 `BatteryManager.cpp` 中仍保留问题版本，但不涉及当前维护文件）。

---

## 跳过的 BUG

| BUG | 原因 |
|-----|------|
| #3 `HandleIdleState()` 测试态入口 | 已回退 |
| #4 `HandleCCAdjSubState()` 阈值相同 | 已回退 |
| #12 `actualCap` 重启丢失 | 用户暂不执行（需配合持久化方案） |
| #13 SOC 计算精度丢失 | 跳过（经验证为设计特性，精度通过安时余数机制保证） |

---

## 修改文件清单

| 文件 | 修改内容 |
|------|----------|
| `User/PbBatteryManager.cpp` | #1/#5/#6/#7/#8/#9/#10/#11 代码修改 |
| `User/PbBatteryManager.h` | #9/#10/#11 成员变量声明修改 |

---

## 编译状态

- `PbBatteryManager.cpp`：零新增 lint 错误
- `PbBatteryManager.h`：零新增 lint 错误
- 预存的 Keil 环境头文件路径 warning 与本次修改无关
