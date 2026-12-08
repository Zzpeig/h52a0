# 参数 ID 清单（H52A0 FreeRTOS / GD32F470）

> 整理时间：2026-09-18
> 依据：`User/allpara.h`（ID 宏定义）、`User/InitAllFunAndPara.cpp`（注册与默认值）、
> `User/PbBatteryManager.*`（电池参数读写）、`User/PeakShavingManager.h`、`User/PowerDistribution/PduParamDef.h`、
> 各 `.setPara/.getPara` 调用点的**实际字段宽度**
> 说明：本清单已包含 2026-09-18 的改造（22 号系数化、63 号归位、SOC/SOH 日志解耦），见第 6 节

---

## 0. 概览

| 实例 | Flash 基址 | ID 命名空间 | ID 数 | 已注册 |
|---|---|---|---|---|
| `parafat`（主参数） | `0x08080000` | 1~171（72~77 已释放，78/133 空缺；139~146 为 2026-09-21 新增；**147~171 为 2026-09-23 新增：SNMP 账户密码 N15**） | **163 个宏** | **162** |
| `parafatPeak`（错峰） | `0x08081000` | 1~8 + 100~224 | 133 | 133 |
| `parafatPdu`（配电） | `0x08082000` | 1~180（12 路 × 15 槽） | 180 | 180 |
| **合计** | — | — | **443** | **442** |

**所有参数统一为 4 字节槽位**；`PARAM_TYPE_1_BYTE` 仅是「RAM 只占 1 字节」的优化，ID 仍独占。  
**ID 空间上限 250**（本例用到 224，余量充足）。

---

## 1. 主参数域 `parafat`（ID 1~138）

### 1.1 计量校准（1~20）· 实为 `int32`（4 字节，整字使用 ✓）

| ID | 宏 | 含义 | 状态 |
|---|---|---|---|
| 1 | `K_I1_A` | 电流采样1A 通道正增益系数 | 已注册 |
| 2 | `K_I1_NA` | 电流采样1A 通道负增益系数 | 已注册 |
| 3 | `K_I1_B` | 电流采样1B 通道正增益系数 | ✅ **已注册**（2026-09-18 补）|
| 4 | `K_I1_NB` | 电流采样1B 通道负增益系数 | ✅ **已注册**（2026-09-18 补）|
| 5 | `ZERO_I1_A` | 电流采样1A 通道正零点 | 已注册 |
| 6 | `ZERO_I1_NA` | 电流采样1A 通道负零点 | 已注册 |
| 7 | `ZERO_I1_B` | 电流采样1B 通道正零点 | ✅ **已注册**（2026-09-18 补）|
| 8 | `ZERO_I1_NB` | 电流采样1B 通道负零点 | ✅ **已注册**（2026-09-18 补）|
| 9 | `K_U1` | 电压采样增益系数（片1） | 已注册 |
| 10 | `ZERO_U1` | 电压采样零点（片1） | 已注册 |
| 11 | `K_I2_A` | 电流采样2A 通道正增益系数 | 已注册 |
| 12 | `K_I2_NA` | 电流采样2A 通道负增益系数 | 已注册 |
| 13 | `K_I2_B` | 电流采样2B 通道正增益系数 | ✅ **已注册**（2026-09-18 补）|
| 14 | `K_I2_NB` | 电流采样2B 通道负增益系数 | ✅ **已注册**（2026-09-18 补）|
| 15 | `ZERO_I2_A` | 电流采样2A 通道正零点 | 已注册 |
| 16 | `ZERO_I2_NA` | 电流采样2A 通道负零点 | 已注册 |
| 17 | `ZERO_I2_B` | 电流采样2B 通道正零点 | ✅ **已注册**（2026-09-18 补）|
| 18 | `ZERO_I2_NB` | 电流采样2B 通道负零点 | ✅ **已注册**（2026-09-18 补）|
| 19 | `K_U2` | 电压采样增益系数（片2） | ✅ **已注册**（2026-09-18 补）|
| 20 | `ZERO_U2` | 电压采样零点（片2） | ✅ **已注册**（2026-09-18 补）|

> 数据来源：`calib_param_1/2`（`Drivers/BSP/RN8209D/rn8209d.h`，`int32_t`）

### 1.2 铅酸电池参数（21~28）

| ID | 宏 | 含义 | 字段宽度 | 默认值 |
|---|---|---|---|---|
| 21 | `PB_EN_PARA` | 电池使能参数 | 4×1B：限流追踪模式 / 限流系数 / 调压步长 / 自动均充使能 | `0x000A0101` |
| **22** | **`PB_SET_THD`** | **均充启动/退出电流系数（0.01C）** | **2×1B：Byte3=启动、Byte2=退出、Byte1/Byte0 保留** | **`0x05010000`**（5=0.05C / 1=0.01C） |
| 23 | `PB_SET_DELAY` | 均充/浮充延时 | 4×1B：均充保持 / 均充最长退出 / 浮充锁定 / 测试持续 | `0x01B40578` |
| 24 | `PB_RATE_CAP` | 分路1~4 额定容量 | 4×1B（×`CAP_SCALE`=10 → Ah） | `0x0A0A0A0A` |
| 25 | `PB_CUR_EN` | 分路1~4 电流使能 | 4×1B | `0x01000000` |
| 26 | `PB_CUR_RANGE` | 分路1~4 分流器量程 | 4×1B（×`RANGE_SCALE`=10 → A） | `0x14141414` |
| 27 | `PB_FLOAT_EQUAL` | 浮充/均充电压 | 2×2B | `0x14E61608` |
| 28 | `PB_TEST_LOW` | 测试电压/安全下限电压 | 2×2B | `0x12C012C0` |

**22 号详细约定（本次改造重点）**

| 项 | 说明 |
|---|---|
| 单位 | `0.01C`（系数） |
| 范围 | `1 ~ 250`（0.01C ~ 2.50C），越界 → 回落默认 |
| 默认 | 启动 `5`（0.05C）、退出 `1`（0.01C） |
| 存储 | Byte3=启动系数、Byte2=退出系数；Byte1/Byte0 保留 |
| 绝对电流换算 | `电流(0.01A) = 系数 × 总额定容量(Ah)`，见 `PbBatteryManager.cpp` 的 `EqCurAbs()` |
| 写入 | `setPara(PB_SET_THD, coef, 0, 1)`（Byte3）/ `(..., 1, 1)`（Byte2） |
| 读取 | `getPara` 整字 → 取 `>>24`、`>>16`，再做范围钳制 |
| 兼容 | **不做旧格式迁移**；旧值（绝对电流 0.01A）会被按字节解读，需现场核对一次 |

### 1.3 告警参数（29~44）

| ID | 宏 | 含义 | 宽度 | 默认值 |
|---|---|---|---|---|
| 29 | `ALARM_PRIO_DEV_AC` | 交流类告警优先级 | 32 位位图 | `0xFFFFFFFF`（**全仓无读写**） |
| 30 | `ALARM_PRIO_DEV_DC` | 直流类告警优先级 | 32 位位图 | `0xFFFFFFFF`（无读写） |
| 31 | `ALARM_PRIO_DEV_BATTERY` | 电池类告警优先级 | 32 位位图 | `0xFFFFFFFF`（无读写） |
| 32 | `ALARM_PRIO_DEV_MODULE` | 模块类告警优先级 | 32 位位图 | `0xFFFFFFFF`（无读写） |
| 33 | `ALARM_PRIO_DEV_MONITOR` | 监控类告警优先级 | 32 位位图 | `0xFFFFFFFF`（无读写） |
| 34 | `ALARM_PRIO_DEV_SWITCH` | 开关类告警优先级 | 32 位位图 | `0xFFFFFFFF`（无读写） |
| 35 | `AC_VOLT_THD` | 交流过压/欠压阈值 | 2×2B | `(2800<<16)\|1500` |
| 36 | `AC_FRQ_THD` | 频率上限/下限 | 2×2B | `(520<<16)\|480` |
| 37 | `TEMP_THD` | 温度上限/下限 | 2×2B | `(6000<<16)\|1000` |
| 38 | `HUMI_THD` | 湿度上限/下限 | 2×2B | `(9500<<16)\|3500` |
| 39 | `DC_VOLT_THD` | 直流过压/欠压阈值 | 2×2B | `(5800<<16)\|4500` |
| 40 | `ALARM_EN` | 告警使能 | — | **定义了未注册**（写入代码已注释） |
| 41 | `DI_MODE_CONFIG` | DI 工作模式位图 | 16 位（只用高半字，低半字浪费） | 0 |
| 42 | `DI_ALARM_TYPE1` | DI1/DI2/DI3/DI4 告警类型 | 4×1B | 门磁/水浸/烟感/防雷 |
| 43 | `DI_ALARM_TYPE2` | DI5/DI6/DI7/DI8 告警类型 | 4×1B | 风扇/空调/油机/负载熔丝 |
| 44 | `DI_ALARM_TYPE3` | DI9/DI10 告警类型 | **仅 2×1B**（后 2 字节浪费） | 电池熔丝/环境温度 |

### 1.4 下电参数（45~58、79~99，共 35 个）

通道与 ID 对应：

| 通道 | PARA1 | PARA2 | PARA3 | PARA4 | PARA5 | PARA6 | PARA7 |
|---|---|---|---|---|---|---|---|
| CH1 | 45 | 46 | 47 | 48 | 49 | 50 | 51 |
| CH2 | 52 | 53 | 54 | 55 | 56 | 57 | 58 |
| CH3 | 79 | 80 | 81 | 82 | 83 | 84 | 85 |
| CH4 | 86 | 87 | 88 | 89 | 90 | 91 | 92 |
| CH5 | 93 | 94 | 95 | 96 | 97 | 98 | 99 |

字段宽度：

| 参数 | 含义 | 宽度 / 布局 | 默认值 |
|---|---|---|---|
| `PARA1` | 下电电压 / 恢复电压 | 2×2B | `(4700<<16)\|5000` |
| `PARA2` | 电量阈值 / 容量阈值 | 高16=电量(2B) + 低16=容量(**仅用低 8 位**) | `(50<<16)\|10` |
| `PARA3` | 定时段 1 | `PackSchedule` | 0 |
| `PARA4` | 定时段 2 | 同上 | 0 |
| `PARA5` | 免责段 1 | 同上 | 0 |
| `PARA6` | 免责段 2 | 同上 | 0 |
| `PARA7` | 下电模式 / 下电延时 | 模式(1B, bit31-24) + 延时(2B, bit15-0) | `(4200<<16)\|0` |

**`PackSchedule` 位打包（全工程唯一真源，`User/PowerDownManager.h`）**

| 位段 | 字段 | 宽度 |
|---|---|---|
| bit31-24 | `en` 使能 | 8 位 |
| bit23-22 | 保留（恒 0） | 2 位 |
| bit21-11 | `startMin` 起始分钟 | 11 位 |
| bit10-0 | `durMin` 持续分钟 | 11 位 |

> 注意：主域这 20 个参数（PARA3~6）**写入用整字 `type=4`** → 操作日志只有整字 hex，**无法区分改了使能/起始/时长**。
> PDU 域做了字段级日志（见第 3 节），主域未做。

### 1.5 干接点（100~120）

| ID | 宏 | 含义 | 宽度 | 默认值 |
|---|---|---|---|---|
| 100~115 | `DRY_CONTACT_RULE0` ~ `RULE15` | 告警联动规则 | 4×1B：`enable` / `node` / `index` / `doCh` | 0（全禁用） |
| 116 | `DRY_CONTACT_LVL0` | 干接点1 常态电平 | **1B（注册即 `PARAM_TYPE_1_BYTE`）** | 0 |
| 117 | `DRY_CONTACT_LVL1` | 干接点2 常态电平 | 1B | 0 |
| 118 | `DRY_CONTACT_LVL2` | 干接点3 常态电平 | 1B | 0 |
| 119 | `DRY_CONTACT_LVL3` | 干接点4 常态电平 | 1B | 0 |
| 120 | `DRY_CONTACT_LVL4` | 干接点5 常态电平 | 1B | 0 |

> 电平含义：`0` = 常态低/触发高；`1` = 常态高/触发低

### 1.6 计量硬件补偿（121~130）

| ID | 宏 | 含义 | 有效宽度 | 容器 |
|---|---|---|---|---|
| 121 | `DC_OFFSET_1_A` | RN8209_1 通道A ADC 偏置 | **20 位有符号** | 4B（高位浪费） |
| 122 | `DC_OFFSET_1_B` | RN8209_1 通道B ADC 偏置 | 20 位 | 4B |
| 123 | `DC_OFFSET_1_U` | RN8209_1 通道U ADC 偏置 | 20 位 | 4B |
| 124 | `DC_OFFSET_2_A` | RN8209_2 通道A ADC 偏置 | 20 位 | 4B |
| 125 | `DC_OFFSET_2_B` | RN8209_2 通道B ADC 偏置 | 20 位 | 4B |
| 126 | `DC_OFFSET_2_U` | RN8209_2 通道U ADC 偏置 | 20 位 | 4B |
| 127 | `RMSOS_I1_A` | 片1 A 通道有效值偏置（IARMSOS） | `int16` | 4B（高 2B 浪费） |
| 128 | `RMSOS_I1_B` | 片1 B 通道有效值偏置（IBRMSOS） | `int16` | 4B |
| 129 | `RMSOS_I2_A` | 片2 A 通道有效值偏置 | `int16` | 4B |
| 130 | `RMSOS_I2_B` | 片2 B 通道有效值偏置 | `int16` | 4B |

### 1.7 系统 / 网络 / 休眠 / 模块（59~77）

| ID | 宏 | 含义 | 有效宽度 | 默认值 |
|---|---|---|---|---|
| 59 | `PASS_WORD_FLASH` | 用户密码 | 4B | `0x2FBD` |
| 60 | `PARA_RUNMON_EN` | 运行监控使能位图 | 32 位 | `0x001F`（bits 0~4） |
| 61 | `PARA_EVENTMON_EN` | 事件监控使能位图 | 32 位 | `0x007F`（bits 0~6） |
| 62 | `PARA_RUNMON_INTERVAL_S` | 采样间隔（秒，5~3600） | `uint16`（占整字） | `DEFAULT_SAMPLE_INTERVAL_S` |
| **63** | **`DO_BATT_DOWN_CH`** | **电池下电对应 DO 路（0~4）** | **1B**（占整字） | **1**（第2路） |
| 64 | `NET_TCP_ENABLE` | TCP 连接使能 | **1B** | 0 |
| 65 | `NET_TCP_IP` | TCP IP 地址 | 4B | `tcpconfig` |
| 66 | `NET_TCP_PORT` | TCP 端口 | `uint16`（写低半字） | 37079 |
| **67** | `SLEEP_RATIO` | **✅合并(2+2)** 高16=休眠带载率 / 低16=唤醒带载率 | 2×uint16 | 700 / 850 |
| **68** | `SLEEP_TIME` | **✅合并(2+2)** 高16=轮换时间(分) / 低16=放电唤醒时间(分) | 2×uint16 | 1440 / 30 |
| **69** | `SLEEP_EN_MIN` | **✅合并(1+1)** Byte3=休眠使能 / Byte2=最小保留模块数 | 2×uint8 | 0 / 2 |
| **70** | `MODULE_POWER_AB` | **✅合并(2+2)** 高16=A相限功率 / 低16=B相限功率 | 2×uint16 | 421 / 421 |
| **71** | `MODULE_C_FAC_EFF` | **✅合并(2+1+1)** 高16=C相限功率 / Byte1=负载率 / Byte0=效率 | uint16+2×uint8 | 421 / 100 / 96 |
| ~~72~77~~ | — | **已释放**（原 6 个独立 ID 的字段已并入 67~71）| — | — |

### 1.8 周期均充 / 厂家名称（131~138）

| ID | 宏 | 含义 | 有效宽度 | 默认值 |
|---|---|---|---|---|
| 131 | `PB_SET_EQUAL_PERIOD` | 周期均充周期（0.1 天精度） | `uint16`（占整字） | 1800（180 天） |
| 132 | `PB_SET_AUTO_EQUAL_EN` | 周期均充使能（0/1） | **1B** | 1（开启） |
| 133 | — | **空缺（未使用）** | — | — |
| 134 | `SYS_FACTORY_NAME0` | 厂家名称 1（"Ment"） | 4B ASCII | — |
| 135 | `SYS_FACTORY_NAME1` | 厂家名称 2（"ech-"） | 4B ASCII | — |
| 136 | `SYS_FACTORY_NAME2` | 厂家名称 3（"powe"） | 4B ASCII | — |
| 137 | `SYS_FACTORY_NAME3` | 厂家名称 4（"r" + 补0） | 4B ASCII | — |
| 138 | `SYS_FACTORY_NAME4` | 厂家名称 5（补0） | 4B ASCII | — |
| — | `PARA_END` | 参数最大边界 = **147** | — | — |

> 厂家名称共 20 字节 ASCII，默认 `"Mentech-power"`，供 CID2=51H 上报与系统信息页显示。

### 1.9 本机网络 + SNMP 账户配置（139~146）· 2026-09-21 新增

菜单入口：「**系统配置** → 本机网络设置」与「**系统配置** → SNMP账户设置」（均需管理员权限，见 `isParamSettingPage()`）。
> 2026-09-22：原挂在「参数设置」下，已随菜单重构迁至同级的「系统配置」菜单；权限判定按页面指针（`curScreen`）进行，与父菜单无关，故权限行为不变。

| ID | 宏 | 含义 | 有效宽度 | 默认值 |
|---|---|---|---|---|
| 139 | `NET_LOCAL_IP` | 本机 IP（W5500 `gIP`） | 4B `{a,b,c,d}` | `192.168.12.112` |
| 140 | `NET_LOCAL_MASK` | 子网掩码（`gMask`） | 4B | `255.255.255.0` |
| 141 | `NET_LOCAL_GW` | 默认网关（`gGW`） | 4B | `192.168.12.1` |
| 142 | `SNMP_TRAP_IP1` | admin 账户 trap 上报目标 IP | 4B | `192.168.12.115` |
| 143 | `SNMP_TRAP_IP2` | USER1 账户 trap 上报目标 IP | 4B | `192.168.12.116` |
| 144 | `SNMP_TRAP_IP3` | USER2 账户 trap 上报目标 IP | 4B | `192.168.12.117` |
| 145 | `SNMP_TRAP_IP4` | USER3 账户 trap 上报目标 IP | 4B | `192.168.12.118` |
| 146 | `SNMP_USER_EN` | **4 账户使能打包**：Byte3=admin / Byte2=USER1 / Byte1=USER2 / Byte0=USER3（各 0=禁用） | 4×1B | `0x01010101` |
| ~~147~149~~ | — | **已释放**（4 个使能合并进 146）| — | — |

### 1.10 SNMP 账户密码（147~171）· 2026-09-23 新增（N15）

| ID | 宏 | 含义 | 有效宽度 | 默认值 |
|---|---|---|---|---|
| **147~170** | `SNMP_PW_ADM_A0` … `SNMP_PW_U3_P2` | **8 个密码 × 12 字符，按 4 字节/ID 切片**：命名 = `SNMP_PW_<账户>_<A=auth\|P=priv><段>`<br>账户：`ADM`(admin) / `U1` / `U2` / `U3`；段：`0`=字符 0~3、`1`=4~7、`2`=8~11<br>⭐ **字节序 = 大端 ASCII（高字节在前 = 字符顺序）**，与 `SYS_FACTORY_NAME` 一致 ✓<br>默认 = 原硬编码密码：`admin` = `"Admin@123456"`、`USER1~3` = `"User@123456"`（均 12 字符 ✓ 满足 RFC 3414 ≥8 ✓） | 4B ASCII ×24 | 见左（与原 `SnmpTask.cpp` 初值逐字节相同 ✓） |
| **171** | `SNMP_PW_CHANGED` | **"已改过默认密码"位图**：bit7=admin.auth / bit6=admin.priv / bit5=USER1.auth … bit0=USER3.priv（1=已改）<br>⭐ 用途：区分"从没改过"与"改成了与默认相同的值"，供审计答复"是否已改为非默认密码" ✓ | 8×1B | `0x00000000`（全未改） |

> **升级兼容**：ID **只增不改** ✓ —— 旧设备升级后读不到 147~171 ⇒ 加载层沿用编译期默认密码 ⇒ **行为与升级前完全一致** ✓
> **生效链路**：`SnmpNetLoadFromParam()` 读出 24 段 → 拼回 8 个 12 字符密码 → `snmp_init_keys()` 重派生 Ku ⇒ **改完立即生效、无需重启** ✓
> **写入接口**（菜单层只走这几个 ✓）：`SnmpGetAcctPwd` / `SnmpSetAcctPwd`（**auth 与 priv 成对提交** ✗→✓）/ `SnmpGetAcctPwdChanged`
> **⚠️ 顺带修复**：`snmp_crypto.c::snmp_init_keys()` 原用 `strlen()` 判断二进制 `auth_key` 是否非空 ✗（首字节为 0 即被跳过 ⇒ "改了密码不生效" ✗），已改为只跳过无用户名的空槽 ✓（记为 N23 ✓）

**IP 存取约定**：`IP4(a,b,c,d) = a | b<<8 | c<<16 | d<<24`（`User/allpara.h`），
与 `u8 ip[4]={a,b,c,d}` 的内存布局一致，故可直接 `*(uint32_t*)ip` 读写。

**生效链路**：

| 参数 | 加载点 | 生效点 |
|---|---|---|
| 139~141 | `FlashParaInit()` 写回 `gIP/gMask/gGW` | `network::Init() → setDefault() → setNetPara()` 下发 W5500（`network.cpp`）；**本次上电不生效，需断电重启** |
| 142~145 | `SnmpNetLoadFromParam()` → `trap_targets[0..3].target_ip` | `snmp_trap_simple.c` 发送 trap 时读取 |
| 146 | `SnmpNetLoadFromParam()` → `users[i].enabled` 且同步 `trap_targets[i].enabled` | ① `snmp_decode.c` 用户匹配处**跳过禁用账户** ⇒ 认证直接失败；② trap 发送处按 `enabled` 过滤 |

> 说明：原先 4 个 trap 目标 IP 是 `SnmpTask.cpp` 的**编译期常量**（现场更换 NMS 必须重新编译烧录），
> 现已全部参数化；`trap_targets[4]` 是历史保留占位（`enabled=0`，不发送），未纳入配置。
> 菜单层通过 `SnmpGetAcctConfig()` / `SnmpSetAcctConfig()` 访问，不直接引用 `_snmp_params` 结构。
> 操作日志名表条目已补（`MenuItem.cpp` 的 `paraSubNameTable` 139~149 行）。

### 1.11 SNMP v1/v2c 共存开关 + 团体字（172~179）· 2026-09-26 新增（N16）

菜单入口：「**系统配置** → **SNMP设置** → **v1/v2c帐户设置**」（协议版本切换在「SNMP设置」主页：list v3 / v1/v2c；N16 页：读/写类型下拉 + 12 位明文输入）。

| ID | 宏 | 含义 | 有效宽度 | 默认值 |
|---|---|---|---|---|
| **172** | `SNMP_V1V2C_EN` | **v1/v2c 共存开关**：1=开启（v1/v2c 团体字接入 + trap 自动补发 v1/v2c 版本）0=仅 v3<br>2026-09-28 起开启即用（无默认团体字闸门），安全边界 = 菜单管理员权限 | 1B | `0`（默认仅 v3） |
| **173~175** | `SNMP_COMM_RO0..2` | **读团体字**：12 字节定长存储（实际 1~12 字符，`\0` 填充），3 段 × 4B，**大端 ASCII**（同密码）；菜单**明文显示、单次输入** | 4B ASCII ×3 | `"public"`（`"publ"\|"ic\0\0"\|\0`） |
| **176~178** | `SNMP_COMM_RW0..2` | **写团体字**：同上 | 4B ASCII ×3 | `"private"`（`"priv"\|"ate\0\0"\|\0`） |
| **179** | `SNMP_COMM_CHANGED` | **"已改过默认团体字"位图**：bit1=写已改 / bit0=读已改（1=已改）<br>⭐ 用途：审计"是否仍为 public/private"（2026-09-28 起不再作为开启闸门） | 2×1B | `0x00000000`（都未改） |

> **升级兼容**：ID **只增不改** ✓ —— 旧设备升级后读不到 172~178 ⇒ 加载层沿用编译期默认（public/private）⇒ 行为与升级前一致 ✓
> **生效链路**：`SnmpNetLoadFromParam()` 读出 6 段 + 开关 → `read/write_community` / `enable_v1v2c` ⇒ **改完立即生效、无需重启** ✓
>   （v1/v2c 报文校验 `snmp_decode.c` 每次 `strcmp` RAM；trap 双发路径 `SnmpTask.cpp` 同样读 RAM）
> **写入接口**（菜单层只走这几个）：`SnmpGetCommConfig` / `SnmpSetCommField`（单团体字，读写相同被拒 -3）/ `SnmpGetCommChanged`（审计）/ `SnmpSetV1v2c`（开启即用）
> **VACM 适配**：`snmp_decode.c` 的 v1/v2c securityName 改为**规范名映射**——匹配读团体字 → `"public"`（roGroup）、匹配写团体字 → `"private"`（rwGroup）、都不匹配 → `""`（默认拒绝）；组表（`snmp_vacm.c`）不变，改名无需动三元模型
> **操作日志**：逐段记录旧→新（`paraOpLog_Write`，`OPLOG_NS_MAIN`，名表 `paraSubNameTable` 172~179 行）；状态未变化不记
> **输入约束**（2026-09-28 修订）：明文显示、**单次输入**直接提交；字符集同 N15（ASCII 可见，排除 `'*'`）；`'*'` = 串尾（可缩短），全 `'*'` = 空串拒绝；读写团体字不允许相同

---

## 2. 错峰域 `parafatPeak`（Flash `0x08081000`，ID 1~8 + 100~224）

| ID | 宏 | 含义 | 有效宽度 | 默认值 |
|---|---|---|---|---|
| 1 | `PEAK_PARA_ENABLE` | 错峰使能（0/1） | **uint8** | 0（关闭） |
| 2 | `PEAK_PARA_SAFE_SOC` | 安全放电 SOC 下限（%） | **uint8** | 50 |
| 3 | `PEAK_PARA_SAFE_VOLT` | 安全放电电压（0.01V） | `uint16` | 4600（46.00V） |
| 4 | `PEAK_PARA_PRICE_PEAK` | 尖峰电价（分/kWh） | `uint16` | 120（1.20 元） |
| 5 | `PEAK_PARA_PRICE_HIGH` | 高峰电价 | `uint16` | 90 |
| 6 | `PEAK_PARA_PRICE_FLAT` | 平段电价 | `uint16` | 60 |
| 7 | `PEAK_PARA_PRICE_VALLEY` | 低谷电价 | `uint16` | 30 |
| 8 | `PEAK_PARA_ACTIVE_SCHED` | 当前编辑时间表（0~4） | **uint8** | 0 |
| `100 + s*25 + h`（s=0~4，h=0~23） | `PEAK_SCHED_SLOT(s,h)` | 时段槽 | **4B 打包 4 个时段**：每时段 4bit 子状态 + 4bit 动作 | 0（低谷+不充不放） |
| `100 + s*25 + 24` | `PEAK_SCHED_DATE(s)` | 日期范围 | 2×uint16：高16=startMMDD、低16=endMMDD | 全年 |

> 时段表（100~224）**不记录操作日志**，故日志名表不为其建条目。

---

## 3. 配电域 `parafatPdu`（Flash `0x08082000`，12 路 × 15 槽 = 180 个 ID）

`PduParaId(u, slot) = 1 + u * 15 + slot`（`u` = 0~11，`slot` = 0~14）

| 槽 | 宏 | 内容与字节布局 | 默认值 |
|---|---|---|---|
| A | `PDU_SLOT_A` | 下电电压(高16) + 下电时间(低16) | `(4700<<16)\|120` |
| B | `PDU_SLOT_B` | **4×1B**：下电类型 / 上电授权 / 单元名称 / 下电使能 | `0x01010101` |
| C | `PDU_SLOT_C` | 供电截止日期：年(高16) + 月(1B) + 日(1B) | 29991231 |
| D | `PDU_SLOT_D` | 过流保护阈值(高16) + 恢复电压(低16) | `(6300<<16)\|5000` |
| G | `PDU_SLOT_G` | 一次下电备电电量(高24) + 用途(低8) | `(100<<8)`（10.0kWh） |
| T0~T4 | `PDU_SLOT_T0`~ | 定时下电 5 段：**使能1B(bit31-24) + 起始11位 + 时长11位** | 0 |
| F0~F4 | `PDU_SLOT_F0`~ | 免责下电 5 段：同上 | 0 |

**PDU 是唯一的「字段级可读日志」实现**（`PowerDistributionUnit.cpp`）：

| 字段类型 | 写入方式 | 日志 `val_type` |
|---|---|---|
| 1 字节字段 | `flushByte(slot, pos, val)` → `setPara(..., pos, 1)` | 1 |
| 2 字节字段 | `flushHalf(slot, pos, val)` → `setPara(..., pos, 2)` | 2 |
| 非字节对齐（24 位电量 / 11 位位域） | `flushSlotQuiet()` 整槽写入 + `pduOpLog()` **手工语义记录** | 按语义赋 pos |

---

## 4. 汇总统计

| 域 | ID 范围 | 定义数 | 注册数 | 备注 |
|---|---|---|---|---|
| 主参数 `parafat` | 1~146 | **138** | **137** | 72~77 已释放（休眠/限流合并）；78/133/147~149 空缺；40 预留未注册；139~146 为 2026-09-21 新增 |
| 错峰 `parafatPeak` | 1~8 + 100~224 | 133 | 133 | 全量注册 |
| 配电 `parafatPdu` | 1~180 | 180 | 180 | 12×15 |
| **合计** | — | **451** | **450** | — |

**注册类型统计**（`InitAllFunAndPara.cpp`）：

| 类型 | 条数 |
|---|---|
| `PARAM_TYPE_4_BYTE` | **132** |
| `PARAM_TYPE_1_BYTE` | 5（`DRY_CONTACT_LVL0~4`） |
| `PARAM_TYPE_2_BYTE` | 0 |

---

## 5. 待处理 / 已知问题清单

| # | 类别 | 明细 | 影响 |
|---|---|---|---|
| 1 | ✅ **已修复（2026-09-18）** 补注册 10 个 | ~~`K_I1_B`(3)、`K_I1_NB`(4)、`ZERO_I1_B`(7)、`ZERO_I1_NB`(8)、`K_I2_B`(13)、`K_I2_NB`(14)、`ZERO_I2_B`(17)、`ZERO_I2_NB`(18)、`K_U2`(19)、`ZERO_U2`(20)~~（均已注册）| 原问题：`User/FunCallBacK.cpp` 的 `calib1SaveCallback`/`calib2SaveCallback` 确实在读写在用，写法为「先 `getPara` 判 `result == GET_PARA_OK` 再 `setPara`」→ ID 未注册使 `getPara` 恒失败 → **`setPara` 永不执行**（静默失效），1B 通道与片2 电压的标定值无法持久化。**修复**：`FlashParaInit()` 补 10 处 `increatePara` + `InGRN8209()` 补 10 处 `getPara`（缺后者会"写了读不回来"）；`increatePara` 内部按 ID 升序插入，故追加注册不影响既有参数的 RAM 地址 |
| 1b | **预留未注册**（无需处理）| `ALARM_EN`(40) | `AlarmConfig.cpp:914/1054` 的读写均已被注释，无实际影响；已在 `allpara.h` 标注「预留未注册」|
| 2 | **注册了但无读写** | `ALARM_PRIO_DEV_AC/DC/BATTERY/MODULE/MONITOR/SWITCH`(29~34) | 死参数，可回收 ID |
| 3 | **单字节数据独占整 ID** | 63、64、67、68、73、74、132（+ 116~120 本身是 1B 注册） | 每个 ID 浪费 3 字节 |
| 4 | **多字节/多位数据独占整 ID** | 62、66、69~72、75~77、131、41、44、121~130 | 2~3 字节数据占 4 字节槽 |
| 5 | **主域下电参数日志不可读** | `DO_DOWN_CH*_PARA3~6`（20 个 ID）整字写入，日志只显示整字 hex | 改"使能/起始/时长"无法区分（PDU 已解决，主域未做） |
| 6 | **未使用 ID 空缺** | 78、133 | 可复用 |

### 5.1 改造优先级建议

| 优先级 | 问题 | 为什么是这个优先级 | 建议动作 | 工作量 |
|---|---|---|---|---|
| **P0** | #5 主域下电参数日志不可读（`DO_DOWN_CH*_PARA3~6`，20 个 ID） | 现场排障时无法判断改的是「使能 / 起始 / 时长」；而 **PDU 已有现成范式**可直接照搬 | 照 PDU 做法：使能 `(pos,1)`、起始/时长 `(pos,2)` 或手工语义记录；名表每行补成 3 列 | 中：`DoConfig.cpp` + `MenuItem.cpp` 名表（可选加手工日志） |
| **P1** | **错峰域 ID 即将耗尽**（已用到 **224**，上限 250） | `PEAK_SCHED_SLOT` 占 100~224；再扩时间表或加参数就会**溢出** | 新增错峰参数前先规划：压缩 slot 编码，或改用独立 ns | 规划级 |
| ~~**P1**~~ ✅ | ~~#1 定义了未注册（11 个：3/4/7/8/13/14/17/18/19/20/40）~~ **已完成（2026-09-18）** | 原本**不只是文档问题**：`FunCallBacK.cpp` 确实在读写在用，ID 未注册导致**静默失效**（`setPara` 永不执行） | ✅ 已补注册 10 个（`FlashParaInit`）+ 补加载（`InGRN8209`）；`ALARM_EN`(40) 标注为「预留未注册」 | 已完成 |
| **P2** | #4 多字节/多位数据独占整 ID（62、66、69~72、75~77、131、41、44、121~130） | 收益仅省不到 100 字节 RAM，却要动多处读写点 | 暂不必；RAM 吃紧时再合并 | 高 |
| **P2** | #3 单字节数据独占整 ID（63、64、67、68、73、74、132 + 116~120） | 同 #4；且 116~120 是「注册即 1 字节」，已是最优形态 | 暂不动 | 高 |
| **P3** | #2 注册了但无读写（29~34 `ALARM_PRIO_DEV_*`） | 死参数但无功能影响；将来若做告警分级还会用到 | 保留 | 低 |
| **P3** | #6 未使用 ID 空缺（78、133） | 无需处理，保留余量即可 | — | — |

**结论**：
- ✅ **P1 已完成**（2026-09-18）—— 10 个标定参数已补注册 + 补加载，消除了「标定值静默无法持久化」的真实缺陷；`ALARM_EN`(40) 确认为预留，不处理。
- ⏳ **P0 待做**（用户决定暂不实现）—— 主域下电参数 `PARA3~6`（20 个 ID）的字段级日志，可照搬 PDU 的 `flushByte/flushHalf` 范式。
- 其余多为「设计取舍」而非缺陷 ✓。
- 另需留意 **错峰域 ID 余量只剩 26 个**（已用到 224 / 上限 250）✓ —— 它会先于主域成为约束 ✓。

---

## 6. 附：本次改造记录（2026-09-18）

### 6.1 ID 22 `PB_SET_THD` 改造为「均充启动/退出电流系数」

| 项 | 改造前 | 改造后 |
|---|---|---|
| 语义 | 绝对电流阈值（0.01A） | **系数（0.01C）** |
| 存储 | 2×`uint16`（高=启动、低=退出） | **2×`uint8`**（Byte3=启动、Byte2=退出） |
| 默认 | `0x019000C8`（400/200） | `0x05010000`（5=0.05C / 1=0.01C） |
| 写入 | `setPara(..., 0/1, 2)` | `setPara(..., 0/1, 1)` |
| 读取 | 取 `>>16` / `&0xFFFF` | 取 `>>24` / `>>16` + **范围钳制 1~250** |
| 判据 | `m_totalChargeCur >= 存储值` | `m_totalChargeCur >= EqCurAbs(系数, GetTotalRatedCap())` |
| 兼容 | — | **不做旧格式迁移**（用户决策）；升级后需核对一次菜单显示 |
| 命名 | `m_equalEnterCurThd` / `m_equalExitCurThd`<br>`SetEqualEnterCurThd` / `SetEqualExitCurThd` | `m_equalStartCoef` / `m_equalExitCoef`<br>`SetEqualStartCoef` / `SetEqualExitCoef` |
| 单位换算 | 存储值随容量变化而漂移 | **与容量解耦**，显示值即存储值；删除 `refresh_equal_cur_pct` |
| 菜单名 | "启动电流系数 %G.2C" / "结束电流系数 %G.2C" | **"均充启动系数 %G.2C" / "均充退出系数 %G.2C"**（编辑宽度改 `SCREEN_ONE_BYTE`） |
| 日志名 | `/*22*/{"均充进入电流阈","均充退出电流阈"}` | **`{"均充启动系数","均充退出系数"}`** |
| SNMP | `batEqualEnterCurThd` / `batEqualExitCurThd`（0.01A） | **`batEqualStartCoef` / `batEqualExitCoef`**（0.01C，OID 9/10 不变），修改见 `D:\desktop\SNMP config\MTS-48-MIB-250724.my` |

### 6.2 ID 63 归位（原被 SOC/SOH 重置日志借用）

| 项 | 说明 |
|---|---|
| 冲突 | 名表 `[63]` 写的是「SOC设定值/SOH设定值」，但 63 号真实参数是 `DO_BATT_DOWN_CH`（0~4） |
| 根因 | SOC/SOH **没有参数实体**（值存 `RTC_BKP1~4` + CRC `BKP5`），日志借用了 63 号 |
| 处置 | SOC/SOH 重置日志迁至 `OPLOG_NS_SYS`；名表 `[63]` 改回 **"电池下电对应DO路"** |

### 6.3 SOC/SOH 重置日志拆成 8 个系统级事件 ID

| 事件 ID | 名称 | 依据 |
|---|---|---|
| 4~7 | `SYS_OPLOG_BAT_SOC1_RESET` ~ `SOC4_RESET` | `Drivers/BSP/ParaLog/ParaLog.h` |
| 8~11 | `SYS_OPLOG_BAT_SOH1_RESET` ~ `SOH4_RESET` | 同上 |
| 1~3 | `SYS_OPLOG_PEAK_IMPORT` / `PARAFAT_IMPORT` / `PDU_IMPORT` | 既有 |

- 名称表：`User/MenuItem/MenuItem.cpp` 的 `sysOpLogNameTable`（索引 4~11）
- 写入：`User/PbBatteryManager.cpp` 的 `BatSocResetOpLogId()` / `BatSohResetOpLogId()`（按通道选 ID）
- 日志值格式保持 `position=0/1` + `val_type=2`，显示层零改动

### 6.4 补注册 10 个标定参数（P1，2026-09-18）

| 项 | 说明 |
|---|---|
| 问题 | `K_I1_B`(3)、`K_I1_NB`(4)、`ZERO_I1_B`(7)、`ZERO_I1_NB`(8)、`K_I2_B`(13)、`K_I2_NB`(14)、`ZERO_I2_B`(17)、`ZERO_I2_NB`(18)、`K_U2`(19)、`ZERO_U2`(20) —— 只有宏定义，**从未 `increatePara`** |
| 根因 | `FunCallBacK.cpp` 的 `calib1SaveCallback` / `calib2SaveCallback`（RN8209 校准回写钩子）写的是「先 `getPara` 判 `GET_PARA_OK` 再 `setPara`」→ ID 未注册 → `getPara` **恒失败** → `setPara` **永不执行**（静默失效，无日志无告警）|
| 影响 | 1B 通道（片1/片2）与第 2 片电压的**标定值无法持久化**；断电重启后回落到结构体初值 |
| 修复 A | `InitAllFunAndPara.cpp` 的 `FlashParaInit()`：校准参数段末追加 **10 处 `increatePara`**，默认值取 `calib_param_1/2` 对应字段（写法与既有 `kia/kina` 一致，`float` 用 `*(uint32_t *)&` 取位模式）|
| 修复 B | `InitAllFunAndPara.cpp` 的 `InGRN8209()`：同步追加 **10 处 `getPara`** —— ⚠️ **缺此步会"写了读不回来"** |
| 为何可安全追加 | `Cparafat.cpp:530-554` 的 `increatePara` 会**按 ID 升序查找插入位置并整体后移**，故注册顺序无关紧要；追加注册**不改变**既有参数的 `RADDR`（先注册者地址不变）|
| 未一起处理 | `ALARM_EN`(40) —— `AlarmConfig.cpp:914/1054` 读写均已被注释，无实际影响；仅在 `allpara.h` 标注「预留未注册」|
| 默认值 | 由 `rn8209d.cpp` 的 `calib_param_1/2` 初值决定（15 个初值已与 15 个字段对位）：`kib=kinb=1.0f`、`ib_zero=inb_zero=0`、`ku=8.644e-006f`、`u_zero=25186` |
| 验证 | Keil MDK 编译 **0 Error**；`Code` 226564 → **226820**（+256B），`RW/ZI` **不变**（`gRamTable` 固定 1024）|
| ⚠️ 现场提示 | 升级后**建议对 1B 通道与片2 电压重新校准一次**（硬件若确实使用这两路），使 Flash 中生成对应记录 —— 此前这些 ID 从未被写入过 |

---

## 7. 存储与写入语义速查

### 7.1 `setPara(id, val, position, type)` 的 position 含义（随 type 变化）

| 写入 `type` | position 语义 | 有效 pos |
|---|---|---|
| **1**（uint8） | `byteIdx = 3 - position` → 0=Byte3、1=Byte2、2=Byte1、3=Byte0 | **0/1/2/3 全部有效** |
| **2**（uint16） | `0` = 高 16 位（Byte3+Byte2）；**其余值一律当低 16 位**（Byte1+Byte0） | **仅 0 和 1** |
| **4**（uint32） | 固定 0，整字覆盖 | 0 |

> 关键结论：名表的「列」= `position`，**不等于物理字节**；在 `type=2` 语境下 pos2/pos3 无意义，写入会覆盖 pos1 的数据。

### 7.2 操作日志（`ParaLog`）如何表达合并 ID

| 环节 | 机制 |
|---|---|
| 记录 | `ParaOpRecord{ paraname, old_value(整字 32 位), new_value(整字), timestamp_min, position, val_type, ns }`；`buf[13]` = `ns(bit7-4) \| position(bit3-2) \| typeCode(bit1-0)` |
| 写入 | `ParaFat::setPara()` 内部自动记录（含整字新值 + 本次的 position/type） |
| 命名 | `[ID][4]` 二维名表：一行的 4 列对应 4 个 position；查不到时**兜底到 `pos=0`**（主段名） |
| 命名空间 | `OPLOG_NS_MAIN/PEAK/PDU/SYS`，查表函数在 `MenuItemCore.cpp` 注册 |
| 显示 | 屏幕 `paraOpLogValText()`、CSV 导出 `AlarmConfig.cpp`：按 `val_type` + `position` 从整字中截取字段值 |
| 代价 | `old/new` 存的是**整字**（含同 ID 其它字段），需配合 pos/type 才能正确解读 |

### 7.3 单字节数据独占整 ID 一览（可优化项）

| 类别 | ID 列表 |
|---|---|
| 注册即 1 字节 | 116、117、118、119、120 |
| 1 字节数据占整字 | 63、64、67、68、73、74、132 |
| 错峰域同类 | `PEAK_PARA_ENABLE`(1)、`PEAK_PARA_SAFE_SOC`(2)、`PEAK_PARA_ACTIVE_SCHED`(8) |

---

## 8. 操作手册与源码速查

### 8.1 新增 / 修改参数的三个步骤

1. **取号**：在 `User/allpara.h` 找一个未占用的 ID（参考 5 #6 空缺清单，或从 `PARA_END`(=139) 之后扩展并同步改 `PARA_END`）。
   ⚠️ 错峰域（`parafatPeak`）已用到 **224**，ID 空间上限 **250，余量仅 26** —— 扩参数前先看 5.1 节 P1。
2. **注册**：在 `User/InitAllFunAndPara.cpp` 的 `FlashParaInit()` 中加一行
   `parafat.increatePara(新宏, PARAM_TYPE_4_BYTE, 默认值);`
   —— **注册顺序必须与 ID 数值顺序一致**（内部按 ID 二分查找）。
3. **使用**：业务代码用 `parafat.getPara(...)` / `parafat.setPara(...)` 读写；多 uint8 用 `position` 分字节（语义见 7.1）。

> 改完跑一次 9.1 的两条刷新命令，同步两份自动文档。

### 8.2 关键源码位置速查

| 内容 | 位置 |
|---|---|
| ParaFat 类声明 / 实现 | `Drivers/BSP/PARAFAT/Cparafat.h:98` / `Cparafat.cpp` |
| 主实例 ID 宏定义（1~138） | `User/allpara.h` |
| 实例定义 + 全部注册点 | `User/InitAllFunAndPara.cpp:36/45/51`、`FlashParaInit():655~841`（**144 处** `increatePara` 调用）|
| 厂家名称读取封装 | `User/InitAllFunAndPara.cpp:638` `SysGetFactoryName()` |
| 下电参数位打包**唯一真源** | `User/PowerDownManager.h` `PackSchedule()` / `UnpackSchedule()` |
| 错峰参数 ID | `User/PeakShavingManager.h` |
| 配电单元参数 ID | `User/PowerDistribution/PduParamDef.h` |
| 操作日志命名空间 / 系统事件 ID | `Drivers/BSP/ParaLog/ParaLog.h` |
| 日志名表（主域 / 系统级） | `User/MenuItem/MenuItem.cpp` `paraSubNameTable` / `sysOpLogNameTable` |
| 主实例读写调用示例 | `User/PbBatteryManager.cpp:1634,1663`（读）、`:1888,2086`（写）|
| 旧版未使用实现（勿用） | `Drivers/BSP/PARAFAT/parafat.h` / `parafat.cpp` |

> ⚠️ **口径说明（易误读）**：`increatePara` 源码调用点共 **144 处**，但实际注册的参数 ID 是 **438 个** ——
> 因为错峰域（133 个）与配电域（180 个）用**循环注册**（`for` 遍历路号/槽位），一处调用会注册多个 ID。
> 所以"注册了多少参数"看 **438**，"改了几行代码"看 **144**。二者不矛盾。

### 8.3 已闭环的历史问题（勿再按旧结论处理）

| 问题 | 旧结论（已失效 ✗） | 现状 ✓ |
|---|---|---|
| **80 号撞号** | `DO_DOWN_CH3_PARA2`(80) 与 `PARA_OP_PDU_IMPORT`(80) 宏重定义，日志语义串台；建议换到 133 | **已解决**：`PARA_OP_PEAK_IMPORT`(78) / `PARA_OP_PDU_IMPORT`(80) 均已从 `allpara.h` 删除，操作日志改用**独立命名空间**（`allpara.h:187-191`）。80 号现在就是干净的 `DO_DOWN_CH3_PARA2` |
| **78 号为日志借号** | 78 被 `PARA_OP_PEAK_IMPORT` 占用 | **已解决**：宏已删除，78 回归**纯空号**（名表第 78 行保留，仅兼容改动前写入的历史日志）|
| **63 号语义串台** | 名表 `[63]` 写"SOC设定值/SOH设定值"，与真实参数 `DO_BATT_DOWN_CH` 不符 | **已解决**：见 6.2 |
| **22 号单位漂移** | 绝对电流阈值（0.01A），存储值随容量变化漂移 | **已解决**：见 6.1 |

---

## 9. 配套文档

| 文档 | 内容 |
|---|---|
| `PARA_ID_INDEX.md`（同目录） | **读写代码位置索引**：每个 ID 对应的 `setPara` / `getPara` / `paraOpLog_Write` 调用点（文件名:行号）—— 由同目录 `gen_para_index.ps1` 自动生成 |
| `PARA_ID_TABLE.md`（同目录） | **参数 ID 数据表**：ID / 宏 / 名称 / 注册类型 / 默认值 / 状态（含未注册、无读写标记）—— 由同目录 `gen_para_list.ps1` 自动生成 |
| `gen_para_index.ps1`（同目录） | 一键刷新读写位置索引 |
| `gen_para_list.ps1`（同目录） | 一键刷新参数数据表 |

### 9.1 刷新命令（在工程根目录执行）

```powershell
powershell -ExecutionPolicy Bypass -File docs\gen_para_list.ps1    # 刷新数据表（PARA_ID_TABLE.md）
powershell -ExecutionPolicy Bypass -File docs\gen_para_index.ps1   # 刷新读写索引（PARA_ID_INDEX.md）
```

> 修改了参数宏、注册项或读写代码后，建议执行以上两条命令刷新两份自动文档。
> 注意：两个 `.ps1` 均含中文并已加 UTF-8 BOM，**请勿用 ANSI/GBK 另存**（否则脚本内中文注释与表头会乱码）。

---

*本清单由代码实测整理；如与源码不一致，以源码为准。*
