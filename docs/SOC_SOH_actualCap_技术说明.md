# SOC / SOH / actualCap / ratedCapFixed 技术说明

> 适用项目：H52A0_FreeRtos / PbBatteryManager  
> 日期：2026-07-01

---

## 一、四个核心变量

| 变量 | 单位 | 类型 | 含义 | 变化特性 |
|------|------|------|------|----------|
| `ratedCapFixed` | 1Ah | `uint16_t` | 电池**额定容量**，出厂标称值 | **固定不变**（用户菜单设定） |
| `actualCap` | 1Ah | `uint16_t` | 电池**实际容量**，随老化衰减 | **缓慢下降**（自动追踪 / 菜单手动调整） |
| `soc` | 0.01% (permil) | `int16_t` | **剩余容量百分比** = 剩余电量 / actualCap | **实时波动**（安时积分 + 电压修正） |
| `soh` | 0.01% (permil) | `int16_t` | **健康度** = actualCap / ratedCapFixed | **随 actualCap 联动变化** |

---

## 二、变量关系

```
┌─────────────────────────────────────────┐
│            ratedCapFixed (固定)          │
│               例如：500Ah                │
└────────────┬────────────────────────────┘
             │
             │  soh = actualCap / ratedCapFixed × 10000
             │
┌────────────▼────────────────────────────┐
│            actualCap (衰减)              │
│      新电池：500Ah → 老化后：400Ah        │
└────────────┬────────────────────────────┘
             │
             │  delta_soc = net_ah / actualCap × 10000
             │
┌────────────▼────────────────────────────┐
│               soc (实时)                  │
│   每周期用 actualCap 作为分母计算增量      │
└─────────────────────────────────────────┘
```

### 核心公式

```
soh  = (actualCap × 10000) / ratedCapFixed

SOC增量 = (chargeAh - dischargeAh + 上周期余数) / actualCap
         单位：net_ah_raw(0.0001Ah) ÷ actualCap(1Ah) = permil
```

---

## 三、SOC 计算流程（CalcSocSoh）

```
每周期调用 UpdateBatCurrent(ch, cur001A)
  │
  ├─1. 电流 → 安时累加
  │    chargeAh   += (cur × Δt) / 36000   (0.0001Ah)
  │    dischargeAh += (|cur| × Δt) / 36000
  │
  ├─2. 安时积分 → SOC增量
  │    net_ah = chargeAh - dischargeAh + 上周期余数(m_lastAhCache)
  │    delta_soc = net_ah / actualCap
  │    soc = clamp(soc + delta_soc, 0, 10000)
  │    m_lastAhCache = net_ah % actualCap    ← 余数带入下一周期
  │
  ├─3. 电压修正
  │    电压 ≤ 40.00V  → SOC = 0%（放空强制置零）
  │    电压 ≥ 满充 + 浮充态 + 尾电流 < 0.015C → SOC 缓慢拉向 95%+
  │
  ├─4. actualCap 老化追踪（见第五节）
  │
  └─5. SOH 同步更新
       soh = (actualCap × 10000) / ratedCapFixed
```

### SOC 与 actualCap 的交互

- `actualCap` 作为 SOC 计算**分母**：容量越小，同一安时变化引起的 SOC 变化越大
- 这是**正确行为**：老化电池电量窗口更窄，SOC 变化理应更敏感
- `actualCap` 通过 EMA 平滑（0.1 权重），不会突变导致 SOC 跳变
- 同周期内 `actualCap` 在 SOC 计算**之后**才更新，不存在反馈循环

---

## 四、actualCap 初始化链路

| 优先级 | 来源 | 代码位置 | 说明 |
|--------|------|----------|------|
| 1 | ParaLog (NOR Flash) | 行1740-1779 | 用户通过菜单设定的值，最高优先级 |
| 2 | BKP 备份寄存器 | 行1386 | 上次运行 `SaveSocSohToBkp` 保存的值 |
| 3 | 从 ratedCapFixed 恢复 | 行1459-1462 | BKP 丢失时，恢复为额定容量 |
| 4 | 硬编码初始化 | 行1254 | `InitSingleBatteryChannel`: `actualCap = 500` |

### BKP 布局（32位寄存器）

```
RTC_BKP1~4 (每个通道一个):
  [15:0]   = SOC (0~10000)
  [31:16]  = actualCap (0~65535, 单位1Ah)
  CRC校验  = RTC_BKP5
```

开机恢复时 SOH 从 actualCap 反推：
```cpp
m_batCh[i].actualCap = tmp_actCap;                    // 从BKP读取
m_batCh[i].soh = actualCap * 10000 / ratedCapFixed;   // 推导SOH
```

---

## 五、actualCap 老化自动追踪

### 原理

利用**满充→低SOC 放电容积法**，在已知 SOC 窗口的两次快照之间，用累计放电量反推实际容量：

```
estimatedCap = ΔdischargeAh / (ΔSOC / 10000)

例如：SOC从97%放至18%，期间放出400Ah
  deltaSoc  = 9700 - 1800 = 7900 (79%)
  deltaDisAh = 400Ah
  estimatedCap = 400 × 10000 / 7900 = 506Ah → 钳位到500Ah
```

### 触发条件

| 路径 | 条件 | 精度 |
|------|------|------|
| **A. 满充触发** | SOC ≥ 95% 且未在追踪 → 拍快照，开启窗口 | — |
| **B. 低SOC结算** | SOC ≤ 20% 且在追踪 → 反推 actualCap | 中（依赖 SOC 精度） |
| **C. 电压触底** | 电压 ≤ 40.00V 且在追踪 → 直接用放电量 | **最高**（不依赖 SOC） |

### 保护机制

| 校验 | 条件 | 目的 |
|------|------|------|
| 窗口宽度过滤 | ΔSOC ≥ 30% | 跨度太小噪声大，丢弃 |
| 容量合理范围 | 50 ≤ estCap ≤ ratedCapFixed | > 额定：传感器偏差，丢弃；< 50：异常 |
| EMA 平滑 | `new = old×0.9 + est×0.1` | 过滤单次波动，缓慢收敛 |

### 收敛示例（额定500Ah，每次估算480Ah）

| 次数 | old actualCap | estimated | new actualCap |
|------|--------------|-----------|---------------|
| 初始 | 500 | — | 500 |
| 1 | 500 | 480 | 500×0.9+480×0.1 = 498 |
| 2 | 498 | 480 | 498×0.9+480×0.1 ≈ 496 |
| 3 | 496 | 480 | 496×0.9+480×0.1 ≈ 494 |
| ... | ... | ... | ... |
| 收敛 | 480 | 480 | 480（稳定） |

---

## 六、数据持久化时机

| 事件 | 动作 |
|------|------|
| 每周期 CalcSocSoh 结束 | `SaveSocSohToBkp(ch)` — 写 BKP（SOC + actualCap） |
| actualCap 老化更新 | 立即 `SaveSocSohToBkp(ch)` |
| 用户菜单设置额定容量 | 写 ParaLog + 更新 BKP |
| 断电重启 | `ReadSocSohFromBkp` — 从 BKP 恢复 |

---

## 七、数据流总结

```
用户设置 ratedCapFixed ──────────────────────┐
                                              │
actualCap ←── BKP/Flash恢复 ─────────────────┤
    │                                         │
    │  老化追踪自动更新                         │
    │  EMA: new = old×0.9 + est×0.1           │
    │                                         │
    ├──→ SOC计算分母 ──→ soc (实时更新)         │
    │                                         │
    └──→ soh = actualCap/ratedCapFixed×10000   │
                                              │
SaveSocSohToBkp ─→ BKP寄存器(掉电保持)         │
```

---

## 八、关键常量

| 常量 | 值 | 说明 |
|------|-----|------|
| `CAP_SCALE` | 10 | 存储参数缩放（存50 = 500Ah） |
| `BAT_48V_DEPLETE_VOL` | 40.00V | 放空电压阈值，SOC 强制置 0 |
| `BAT_48V_FULL_VOL` | 满充电压 | 浮充态电压修正触发条件 |
| `BAT_48V_SOC_CORRECTION_MIN` | 95% | 电压修正目标 SOC 基准 |
| SOH 报废阈值 | ≤ 80% | 行业标准，建议告警 |

---

## 九、重设容量时的行为（SetBattRateCap）

用户通过菜单重设额定容量时，`SetBattRateCap` 会执行以下重置操作：

| 变量 | 重置值 | 影响 |
|------|--------|------|
| `ratedCapFixed` | 新设定值 | 额定容量变更 |
| `actualCap` | 新设定值 | 老化追踪数据丢失，恢复为额定值 |
| `soc` | 10000 (100%) | 强制满电，中断当前 SOC 追踪 |
| `soh` | 10000 (100%) | 重新从 100% 开始 |
| `m_lastAhCache[ch]` | 0 | 安时积分余数清零 |
| `m_dischargeTracking[ch]` | `false` | **关闭老化追踪窗口，下次自动重启** |

### 放电中途重设的影响

若在放电过程中重设容量：

```
重设前：SOC=45%, actualCap=480Ah, 老化追踪窗口已开启
重设后：SOC=100%, actualCap=600Ah（新设定值）, 追踪窗口关闭
```

**后果**：
- SOC 虚标（电池实际已放 55%，却显示 100%），需经历一次完整的充放电循环才能自动修正
- actualCap 老化的历史数据永久丢失，恢复为额定值
- 下次 `CalcSocSoh` 检测到 SOC≥95% 后，自动以新参数开启追踪窗口，整个过程无需人工干预

### 不重置的变量

以下变量在重设容量时**不会清零**（属于通道级寿命数据，应保留）：

| 变量 | 保留原因 |
|------|----------|
| `totalDisChargeAh` | 该通道电池累计放电量，寿命监控数据 |
| `totalChargeAh` | 该通道电池累计充电量，寿命监控数据 |
| `chargeAh` / `dischargeAh` | 当前周期内累计，下一周期自动清零 |
