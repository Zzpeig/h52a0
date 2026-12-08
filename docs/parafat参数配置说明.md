# parafat 参数配置说明

## 概述

项目使用 `ParaFat` 类（日志式追加存储）管理所有配置参数，分为两个独立实例：

| 实例 | Flash基址 | 参数ID范围 | 参数数量 | ID 宏定义位置 |
|------|----------|-----------|---------|--------------|
| `parafat` (主) | `0x08080000` | 1~146（`PARA_END`=147） | 138 个宏 / 137 个已注册 | `User/allpara.h` |
| `parafatPeak` (错峰) | `0x08081000` | 1~8, 100~224 | 133 个 | `User/PeakShavingManager.h` |
| `parafatPdu` (配电单元) | `0x08082000` | 1~180（12 路 × 15 槽） | 180 个 | `User/PowerDistribution/PduParamDef.h` |
| **合计** | - | - | **451 个 ID** | - |

> **未注册的仅剩 1 个**：`ALARM_EN`(40) —— 预留未注册（`AlarmConfig.cpp:914/1054` 的读写均已被注释）。
>
> ✅ **2026-09-18 已补注册 10 个标定参数**（`K_I1_B`(3)、`K_I1_NB`(4)、`ZERO_I1_B`(7)、`ZERO_I1_NB`(8)、`K_I2_B`(13)、`K_I2_NB`(14)、`ZERO_I2_B`(17)、`ZERO_I2_NB`(18)、`K_U2`(19)、`ZERO_U2`(20)）。
> 背景：它们在 `User/FunCallBacK.cpp` 的 `calib1SaveCallback` / `calib2SaveCallback`（RN8209 校准回写钩子）中**一直有读写调用**，
> 写法为"先 `getPara` 判 `GET_PARA_OK` 再 `setPara`"——因 ID 未注册，`getPara` **恒失败** → `setPara` **永不执行**，
> 且无日志无告警（**静默失效**），导致 1B 通道与第 2 片电压的标定值无法持久化。
> 修复内容：`FlashParaInit()` 补 10 处 `increatePara` + `InGRN8209()` 补 10 处 `getPara`（缺后者会"写了读不回来"）。详见 `docs/PARA_ID_LIST.md` 第 5 节。

---

## 接口说明

```cpp
// 读取参数（paraname=参数ID，para=读出缓冲区指针）
int8_t getPara(uint16_t paraname, void *para);

// 写入参数（type: 1=uint8_t, 2=uint16_t, 4=uint32_t）
// position: type=1时0~3字节位置，type=2时0=高16位/1=低16位
int8_t setPara(uint16_t paraname, uint32_t val, uint8_t position = 0, uint8_t type = 4);
```

---

## 一、主 parafat 实例参数列表

### 1.1 校准参数（ID 1~20）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 1 | `K_I1_A` | uint32 | 电流采样1A通道正增益系数 |
| 2 | `K_I1_NA` | uint32 | 电流采样1A通道负增益系数 |
| 3 | `K_I1_B` | uint32 | 电流采样1B通道正增益系数 |
| 4 | `K_I1_NB` | uint32 | 电流采样1B通道负增益系数 |
| 5 | `ZERO_I1_A` | uint32 | 电流采样1A通道正零点 |
| 6 | `ZERO_I1_NA` | uint32 | 电流采样1A通道负零点 |
| 7 | `ZERO_I1_B` | uint32 | 电流采样1B通道正零点 |
| 8 | `ZERO_I1_NB` | uint32 | 电流采样1B通道负零点 |
| 9 | `K_U1` | uint32 | 电压采样1通道增益系数 |
| 10 | `ZERO_U1` | uint32 | 电压采样1通道零点 |
| 11 | `K_I2_A` | uint32 | 电流采样2A通道正增益系数 |
| 12 | `K_I2_NA` | uint32 | 电流采样2A通道负增益系数 |
| 13 | `K_I2_B` | uint32 | 电流采样2B通道正增益系数 |
| 14 | `K_I2_NB` | uint32 | 电流采样2B通道负增益系数 |
| 15 | `ZERO_I2_A` | uint32 | 电流采样2A通道正零点 |
| 16 | `ZERO_I2_NA` | uint32 | 电流采样2A通道负零点 |
| 17 | `ZERO_I2_B` | uint32 | 电流采样2B通道正零点 |
| 18 | `ZERO_I2_NB` | uint32 | 电流采样2B通道负零点 |
| 19 | `K_U2` | uint32 | 电压采样2通道增益系数 |
| 20 | `ZERO_U2` | uint32 | 电压采样2通道零点 |

### 1.2 电池参数（ID 21~28）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 21 | `PB_EN_PARA` | uint32 | 铅酸电池设置使能参数 |
| 22 | `PB_SET_THD` | 2×uint8 | **均充启动/退出电流系数**（0.01C）：Byte3=启动（默认 5 = 0.05C）、Byte2=退出（默认 1 = 0.01C），范围 1~250；绝对电流 = 系数 × 总额定容量(Ah) |
| 23 | `PB_SET_DELAY` | uint32 | 铅酸电池设置延时值 |
| 24 | `PB_RATE_CAP` | uint32 | 电池1~4额定容量 |
| 25 | `PB_CUR_EN` | uint32 | 电池电流1~4通道显示 |
| 26 | `PB_CUR_RANGE` | uint32 | 电池分流器1~4设置 |
| 27 | `PB_FLOAT_EQUAL` | uint32 | 浮均充参数 |
| 28 | `PB_TEST_LOW` | uint32 | 测试电压最低下限电压 |

### 1.3 告警优先级参数（ID 29~34）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 29 | `ALARM_PRIO_DEV_AC` | uint32 | 交流类告警优先级 |
| 30 | `ALARM_PRIO_DEV_DC` | uint32 | 直流类告警优先级 |
| 31 | `ALARM_PRIO_DEV_BATTERY` | uint32 | 电池类告警优先级 |
| 32 | `ALARM_PRIO_DEV_MODULE` | uint32 | 模块类告警优先级 |
| 33 | `ALARM_PRIO_DEV_MONITOR` | uint32 | 监控类告警优先级 |
| 34 | `ALARM_PRIO_DEV_SWITCH` | uint32 | 开关类告警优先级 |

### 1.4 告警阈值参数（ID 35~44）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 35 | `AC_VOLT_THD` | uint32 | 交流电压阈值 |
| 36 | `AC_FRQ_THD` | uint32 | 交流频率阈值 |
| 37 | `TEMP_THD` | uint32 | 温度阈值 |
| 38 | `HUMI_THD` | uint32 | 湿度阈值 |
| 39 | `DC_VOLT_THD` | uint32 | 直流电压阈值 |
| 40 | `ALARM_EN` | uint32 | 告警使能 |
| 41 | `DI_MODE_CONFIG` | uint32 | DI工作模式配置 |
| 42 | `DI_ALARM_TYPE1` | uint32 | DI1/DI2/DI3/DI4 告警类型 |
| 43 | `DI_ALARM_TYPE2` | uint32 | DI5/DI6/DI7/DI8 告警类型 |
| 44 | `DI_ALARM_TYPE3` | uint32 | DI9/DI10 告警类型 |

### 1.5 通道1下电参数（ID 45~51）

| ID | 宏名 | 数据映射 |
|----|------|----------|
| 45 | `DO_DOWN_CH1_PARA1` | 高16位: 下电电压 / 低16位: 恢复电压 |
| 46 | `DO_DOWN_CH1_PARA2` | 高16位: 电量 / 低16位: 容量 |
| 47 | `DO_DOWN_CH1_PARA3` | 定时1: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 48 | `DO_DOWN_CH1_PARA4` | 定时2: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 49 | `DO_DOWN_CH1_PARA5` | 免责1: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 50 | `DO_DOWN_CH1_PARA6` | 免责2: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 51 | `DO_DOWN_CH1_PARA7` | 高16位: 工作模式 / 低16位: 下电延时 |

### 1.6 通道2下电参数（ID 52~58）

| ID | 宏名 | 数据映射 |
|----|------|----------|
| 52 | `DO_DOWN_CH2_PARA1` | 高16位: 下电电压 / 低16位: 恢复电压 |
| 53 | `DO_DOWN_CH2_PARA2` | 高16位: 电量 / 低16位: 容量 |
| 54 | `DO_DOWN_CH2_PARA3` | 定时1: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 55 | `DO_DOWN_CH2_PARA4` | 定时2: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 56 | `DO_DOWN_CH2_PARA5` | 免责1: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 57 | `DO_DOWN_CH2_PARA6` | 免责2: bit31-24=使能, bit21-11=起始分钟, bit10-0=持续分钟 |
| 58 | `DO_DOWN_CH2_PARA7` | 高16位: 工作模式 / 低16位: 下电延时 |

### 1.7 密码参数（ID 59）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 59 | `PASS_WORD_FLASH` | uint32 | 用户密码（Flash持久化） |

### 1.8 运行监控参数（ID 60~62）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 60 | `PARA_RUNMON_EN` | uint32 | 运行监控使能位图 |
| 61 | `PARA_EVENTMON_EN` | uint32 | 事件监控使能位图 |
| 62 | `PARA_RUNMON_INTERVAL_S` | uint32 | 采样间隔（秒） |

> 注：ID **63** 已启用 = `DO_BATT_DOWN_CH`（电池下电对应 DO 路，取值 0~4，**数据仅 1 字节**，默认 1=第2路）。
> SOC/SOH 重置日志已迁至独立命名空间 `OPLOG_NS_SYS`（`SysOpLogId` 索引 4~11），**不再占用参数 ID**。

### 1.9 网络/TCP参数（ID 64~66）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 64 | `NET_TCP_ENABLE` | uint32 | TCP连接使能 |
| 65 | `NET_TCP_IP` | uint32 | TCP IP地址 |
| 66 | `NET_TCP_PORT` | uint32 | TCP端口号 |

### 1.10 休眠控制参数（ID 67~72）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 67 | `SLEEP_ENABLE` | uint32 | 休眠使能 |
| 68 | `SLEEP_MIN_COUNT` | uint32 | 最小保留模块数 |
| 69 | `SLEEP_LOAD_RATIO` | uint32 | 休眠带载率阈值（千分比） |
| 70 | `WAKE_LOAD_RATIO` | uint32 | 唤醒带载率阈值（千分比） |
| 71 | `SLEEP_ROTATE_TIME` | uint32 | 轮换时间（分钟） |
| 72 | `SLEEP_DISCHARGE_TIME` | uint32 | 电池放电异常唤醒时间（分钟） |

### 1.11 整流模块限流参数（ID 73~77）

| ID | 宏名 | 类型 | 描述 |
|----|------|------|------|
| 73 | `MODULE_LOAD_FACTOR` | uint32 | 模块负载率（1~150%） |
| 74 | `MODULE_EFFICIENCY` | uint32 | 模块效率（1~100%） |
| 75 | `MODULE_POWER_LIMIT_A` | uint32 | A相限功率（0.1kW） |
| 76 | `MODULE_POWER_LIMIT_B` | uint32 | B相限功率（0.1kW） |
| 77 | `MODULE_POWER_LIMIT_C` | uint32 | C相限功率（0.1kW） |

### 1.12 操作日志专用 ID（已废弃）

> **ID 78 已废弃**：原 `PARA_OP_PEAK_IMPORT`（以及 80 的 `PARA_OP_PDU_IMPORT`）全工程无引用，已从 `allpara.h` 删除。
> 操作日志改用**独立命名空间**方案：`OPLOG_NS_MAIN / PEAK / PDU / SYS`（见 `Drivers/BSP/ParaLog/ParaLog.h`）；
> 系统级事件使用 `SysOpLogId`（1~3 = 导入类，4~11 = SOC/SOH 分路重置），不再占用主参数 ID。
> 注：主参数名表 `paraSubNameTable` 中 78 / 80 两行仍保留，用于兼容改动前写入的历史日志。

### 1.13 通道3下电参数（ID 79~85）

| ID | 宏名 | 数据映射 |
|----|------|----------|
| 79 | `DO_DOWN_CH3_PARA1` | 高16位: 下电电压 / 低16位: 恢复电压 |
| 80 | `DO_DOWN_CH3_PARA2` | 高16位: 电量 / 低16位: 容量 |
| 81 | `DO_DOWN_CH3_PARA3` | 定时1 |
| 82 | `DO_DOWN_CH3_PARA4` | 定时2 |
| 83 | `DO_DOWN_CH3_PARA5` | 免责1 |
| 84 | `DO_DOWN_CH3_PARA6` | 免责2 |
| 85 | `DO_DOWN_CH3_PARA7` | 高16位: 工作模式 / 低16位: 下电延时 |

### 1.14 通道4下电参数（ID 86~92）

| ID | 宏名 | 数据映射 |
|----|------|----------|
| 86 | `DO_DOWN_CH4_PARA1` | 高16位: 下电电压 / 低16位: 恢复电压 |
| 87 | `DO_DOWN_CH4_PARA2` | 高16位: 电量 / 低16位: 容量 |
| 88 | `DO_DOWN_CH4_PARA3` | 定时1 |
| 89 | `DO_DOWN_CH4_PARA4` | 定时2 |
| 90 | `DO_DOWN_CH4_PARA5` | 免责1 |
| 91 | `DO_DOWN_CH4_PARA6` | 免责2 |
| 92 | `DO_DOWN_CH4_PARA7` | 高16位: 工作模式 / 低16位: 下电延时 |

### 1.15 通道5下电参数（ID 93~99）

| ID | 宏名 | 数据映射 |
|----|------|----------|
| 93 | `DO_DOWN_CH5_PARA1` | 高16位: 下电电压 / 低16位: 恢复电压 |
| 94 | `DO_DOWN_CH5_PARA2` | 高16位: 电量 / 低16位: 容量 |
| 95 | `DO_DOWN_CH5_PARA3` | 定时1 |
| 96 | `DO_DOWN_CH5_PARA4` | 定时2 |
| 97 | `DO_DOWN_CH5_PARA5` | 免责1 |
| 98 | `DO_DOWN_CH5_PARA6` | 免责2 |
| 99 | `DO_DOWN_CH5_PARA7` | 高16位: 工作模式 / 低16位: 下电延时 |

**下电参数通用位域格式（PARA3~PARA6 定时/免责）：**

```
bit31-24: 使能标志（1字节）
bit23-22: 保留（恒 0）
bit21-11: 起始分钟（11位，0~2047）
bit10-0:  持续分钟（11位，0~2047）
```

> ⚠️ **该格式的唯一真源是 `User/PowerDownManager.h` 的 `PackSchedule()` / `UnpackSchedule()`**
> （`SCH_EN_SHIFT=24`、`SCH_MIN_SHIFT=11`、`SCH_MIN_MASK=0x7FF`）。
> 任何读写都必须经过这两个函数，禁止散写位魔法数字。
> 早期版本文档曾误写为 `bit23-13 / bit12-2`，按旧文档改代码会踩坑。

### 1.16 干接点参数（ID 100~120）

| ID | 宏名 | 描述 |
|----|------|------|
| 100~115 | `DRY_CONTACT_RULE0` ~ `RULE15` | 告警联动规则，每题 4 字节：`enable / node / index / doCh`（默认全禁用 0） |
| 116~120 | `DRY_CONTACT_LVL0` ~ `LVL4` | 干接点常态电平，**1 字节**（0=常态低/触发高，1=常态高/触发低） |

### 1.17 计量硬件补偿（ID 121~130）

| ID | 宏名 | 描述 |
|----|------|------|
| 121~126 | `DC_OFFSET_1_A/B/U`、`DC_OFFSET_2_A/B/U` | RN8209 ADC 偏置（**20 位**有符号补码，占 4 字节容器） |
| 127~130 | `RMSOS_I1_A/I1_B/I2_A/I2_B` | 有效值 Offset（IARMSOS/IBRMSOS，`int16`，占 4 字节容器） |

### 1.18 周期均充与厂家名称（ID 131~138）

| ID | 宏名 | 描述 |
|----|------|------|
| 131 | `PB_SET_EQUAL_PERIOD` | 周期均充周期（0.1 天精度，默认 1800 = 180 天，范围 5~3650） |
| 132 | `PB_SET_AUTO_EQUAL_EN` | 周期均充使能（**1 字节**，0=禁用/1=使能，默认 1） |
| 133 | — | **空缺（未使用）** |
| 134~138 | `SYS_FACTORY_NAME0` ~ `NAME4` | 厂家名称（20 字节 ASCII，默认 `"Mentech-power"`，供 CID2=51H 上报与系统信息页显示） |

### 1.19 本机网络 + SNMP 账户（ID 139~146，2026-09-21 新增）

| ID | 宏名 | 描述 | 默认值 |
|----|------|------|--------|
| 139 | `NET_LOCAL_IP` | 本机 IP（W5500 `gIP`） | `192.168.12.112` |
| 140 | `NET_LOCAL_MASK` | 子网掩码（`gMask`） | `255.255.255.0` |
| 141 | `NET_LOCAL_GW` | 默认网关（`gGW`） | `192.168.12.1` |
| 142 | `SNMP_TRAP_IP1` | admin 账户 trap 上报目标 IP | `192.168.12.115` |
| 143 | `SNMP_TRAP_IP2` | USER1 账户 trap 上报目标 IP | `192.168.12.116` |
| 144 | `SNMP_TRAP_IP3` | USER2 账户 trap 上报目标 IP | `192.168.12.117` |
| 145 | `SNMP_TRAP_IP4` | USER3 账户 trap 上报目标 IP | `192.168.12.118` |
| 146 | `SNMP_USER_EN` | **4 账户使能打包**：Byte3=admin / Byte2=USER1 / Byte1=USER2 / Byte0=USER3 | `0x01010101` |

**存储约定**：IP 类参数按 `IP4(a,b,c,d) = a \| b<<8 \| c<<16 \| d<<24` 打包（`User/allpara.h`），
与 `u8 ip[4]={a,b,c,d}` 内存布局一致，可直接 `*(uint32_t*)ip` 读写。

> ⚠️ **上位机工具（`param_config.html`）加 IP 参数时必须注意**：框架是**标准位偏移**语义
> （`v = (raw >>> shift) & mask`，渲染顺序 = `fields` 数组顺序）。
> 因为 IP 的 `a` 被放在**最低字节**，所以**界面最左边那一段要用 `shift:0`**，依次 `8 / 16 / 24`：
> ```js
> const IP4F=(a,b,c,d)=>[
>   {label:'IP:',bits:8,shift:0, defVal:a,unit:'.'},   // a 在最低字节
>   {label:'',  bits:8,shift:8, defVal:b,unit:'.'},
>   {label:'',  bits:8,shift:16,defVal:c,unit:'.'},
>   {label:'',  bits:8,shift:24,defVal:d,unit:''}      // d 在最高字节
> ];
> const IP4R=(a,b,c,d)=>((a|(b<<8)|(c<<16)|(d<<24))>>>0);
> ```
> 写成 `shift:24` 会导致**点分段显示顺序颠倒**（如 `192.168.12.112` 显示成 `112.12.168.192`）。
> 反之，**位域类参数**（如 ID21 `PB_EN_PARA`、ID146 `SNMP_USER_EN`）的字节语义是"Byte3 为第一个字段"，
> 这类用 `shift:24 / 16 / 8 / 0` 才对 —— 两类参数约定不同，改动时务必对照固件的实际打包宏。

**账户使能**（ID 146）：索引与 `setPara(..., pos, 1)` 的 `position` 一一对应
（`idx 0(admin)→pos0→Byte3` … `idx 3(USER3)→pos3→Byte0`），单独改某账户**只需写对应字节**，无需读-改-写。

**生效条件**：139~141 需**断电重启**（`network::Init() → setDefault()` 下发 W5500）；142~146 **改完立即生效**（认证与 trap 发送时实时读取）。
当前 SNMP 拒绝 v1/v2c，仅接受 v3；**请求响应与来源 IP 无关**（唯一门槛是 v3 用户认证），而 **trap 只发往 142~145 指定的地址**。

### 1.20 边界定义

| ID | 宏名 | 描述 |
|----|------|------|
| 147 | `PARA_END` | 参数最大边界（=`SNMP_USER_EN + 1`） |

> 另注：ID **78 / 80** 在 `allpara.h` 中**没有定义**（原 `PARA_OP_PEAK_IMPORT` / `PARA_OP_PDU_IMPORT` 全工程无引用，已删除）；
> 操作日志改用**独立命名空间**方案（`OPLOG_NS_MAIN/PEAK/PDU/SYS`），不再占用主参数 ID。

---

## 二、parafatPeak 错峰参数实例

### 2.1 基础参数（ID 1~8）

| ID | 宏名 | 描述 |
|----|------|------|
| 1 | `PEAK_PARA_ENABLE` | 错峰使能（0/1） |
| 2 | `PEAK_PARA_SAFE_SOC` | 安全放电SOC下限（%） |
| 3 | `PEAK_PARA_SAFE_VOLT` | 安全放电电压（0.01V） |
| 4 | `PEAK_PARA_PRICE_PEAK` | 尖峰电价（分/kWh） |
| 5 | `PEAK_PARA_PRICE_HIGH` | 高峰电价（分/kWh） |
| 6 | `PEAK_PARA_PRICE_FLAT` | 平段电价（分/kWh） |
| 7 | `PEAK_PARA_PRICE_VALLEY` | 低谷电价（分/kWh） |
| 8 | `PEAK_PARA_ACTIVE_SCHED` | 当前编辑的时间表（0~4） |

### 2.2 时段表参数（ID 100~224）

```
PEAK_SCHED_SLOT(s, h): ID = 100 + s*25 + h
  s=0~4 (5个时间表)
  h=0~23 (24个小时slot，每个slot打包4个时段为1个uint32)

PEAK_SCHED_DATE(s): ID = 100 + s*25 + 24
  每个时间表的日期范围（uint32）
```

---

## 三、关键源文件

| 文件 | 作用 |
|------|------|
| `Drivers/BSP/PARAFAT/Cparafat.h` | `ParaFat` 类定义、全局 extern 声明 |
| `Drivers/BSP/PARAFAT/Cparafat.cpp` | `ParaFat` 类实现（Flash读写、CRC校验、dirty-flag缓存） |
| `User/allpara.h` | 主 `parafat` 全部参数ID宏定义 |
| `User/PeakShavingManager.h` | `parafatPeak` 全部参数ID宏定义 |
| `User/InitAllFunAndPara.cpp` | `parafat` 和 `parafatPeak` 实例化与注册 |
| `User/DoConfig.cpp` | 下电参数读写逻辑 |
| `User/AlarmConfig.cpp` | 告警阈值参数读写逻辑 |
| `User/PeakShavingManager.cpp` | 错峰参数读写逻辑 |

---

---

## 四、parafatPdu 配电单元参数实例

ID 由 `PduParaId(u, slot) = 1 + u*15 + slot` **运行时计算**（`u` = 0~11 共 12 路，`slot` = 0~14 共 15 槽）。

| 槽 | 内容（字节布局） | 默认值 |
|----|------|------|
| A | 下电电压(高16) + 下电时间(低16) | 4700 / 120 |
| B | **4×1B**：下电类型 / 上电授权 / 单元名称 / 下电使能 | `0x01010101` |
| C | 供电截止日期：年(高16) + 月(1B) + 日(1B) | 29991231 |
| D | 过流保护阈值(高16) + 恢复电压(低16) | 6300 / 5000 |
| G | 一次下电备电电量(高24) + 配电单元用途(低8) | `(100<<8)` |
| T0~T4 | 定时下电 5 段：使能1B + 起始11位 + 时长11位 | 0 |
| F0~F4 | 免责下电 5 段：同上 | 0 |

> PDU 是当前**唯一实现「字段级可读操作日志」**的域：1 字节字段用 `flushByte()`、2 字节用 `flushHalf()`、
> 非字节对齐字段（24 位电量 / 11 位位域）用 `flushSlotQuiet()` 整槽写 + `pduOpLog()` **手工语义记录**。
> 主域的下电参数 `PARA3~6`（20 个 ID）仍为整字写入，日志只显示整字 hex —— 属已知待改进项。

---

## 五、Flash 持久化机制

### 5.1 三层结构

```
increatePara()      → 仅登记（gparatable 表 + RAM 内存块），把默认值放进 RAM
        ↓
setPara()           → 改 RAM + 标记 dirty（DIRTY_SET）+ 启动提交倒计时（COMMIT_TIMEOUT_S）
        ↓
commitDirtyParams() → 遍历 dirty 参数，逐条「追加」写 Flash 记录
```

### 5.2 核心结论：**默认值不会写进 Flash**

| 阶段 | 行为 | 依据 |
|------|------|------|
| 上电 `initParaData()` | 若 Flash 首字 ≠ 魔数 `0x5A5A5A5A` → **只擦除该页**，**不写默认值** | `Cparafat.cpp:460-466` |
| 上电 `loadParaFromFlash()` | 逐条读记录 + 校验，坏的跳过 → **读到 0 条即空 Flash**，RAM 保持 `increatePara` 的默认值 | `Cparafat.cpp:564-650` |
| 提交 `commitDirtyParams()` | `if (!DIRTY_ANY()) return FLASH_OK;` → **没有脏数据绝不碰 Flash** | `Cparafat.cpp:762-764` |
| 定时提交 | `tickCommitCountdown()` 每 1 秒递减，归零才批量提交 | `Cparafat.cpp:786-795` |

⇒ **从未被设置过的参数，Flash 里不会留下任何记录** ✓
⇒ 新扩容的参数（例如本期新增的 ID 131~138）靠**注册默认值**即可正常工作，**无需预先烧写** ✓

### 5.3 ⚠️ 四类「会主动写 Flash」的场景

| # | 场景 | 位置 |
|---|------|------|
| 1 | **显式立即提交**（不等倒计时）| 改密码 `MenuActive.cpp:150`；按键 enter `InitAllFunAndPara.cpp:85` |
| 2 | **任何 `setPara` 调用**（含代码内部的自动修正）| SNMP / YDT1363 写参数、电池参数加载校正、**ID 22 读回越界时的静默钳制回写** |
| 3 | **记录写满 → 重新格式化** | `flashPoint >= MAX_PARA_RECORD` → `reFormatFlashInClass()`（`Cparafat.cpp:216-221`）|
| 4 | **参数导入（U 盘）** | 整页写入后 `loadParaFromFlash()`（`MenuActive.cpp:3465-3474`）|

> ⚠️ `setPara()` 内部是**无条件** `DIRTY_SET(id)` —— **即使设成与当前相同的值，也会写一次 Flash**。

### 5.4 Flash 记录形态

| 特性 | 说明 |
|------|------|
| 记录方式 | **追加式**：`flashPoint++`，每次改动**新增一条**记录，**不原地覆盖** |
| 有效性 | 每条记录带校验；`loadParaFromFlash()` 逐条校验，损坏的跳过并计数 |
| 空间回收 | 记录数达 `MAX_PARA_RECORD` 才**整页擦除 + 重写当前有效值**（简易 wear leveling）|
| 首字魔数 | `0x5A5A5A5A`；不匹配即判为"首次/损坏" → 擦除重建 |
| 查找方式 | 按参数 ID **二分查找** |
| 命名空间 | 三个实例各自独立（`parafat` / `parafatPeak` / `parafatPdu`）；`setOpLogNamespace()` 给操作日志打标签 |

### 5.5 写参数的推荐写法

```cpp
// 1) 常规设置：交给倒计时批量提交（减少 Flash 擦写次数）
parafat.setPara(PB_SET_DELAY, val, 0, 4);

// 2) 需要立即落盘（例如密码）
parafat.setPara(PASS_WORD_FLASH, (uint32_t)p1);
parafat.commitDirtyParams();

// 3) 静默写入（不产生操作日志，例如上电自动修正）
parafat.setOpLogEnabled(false);
parafat.setPara(PB_SET_THD, fixed);
parafat.setOpLogEnabled(true);
```

---

## 六、相关文档索引（2026-09-18）

| 文档 | 内容 |
|------|------|
| `docs/PARA_ID_LIST.md` | 参数架构、问题清单、改造优先级、改造记录 |
| `docs/PARA_ID_TABLE.md` | 自动生成的数据表（脚本 `docs/gen_para_list.ps1`）|
| `docs/PARA_ID_INDEX.md` | 自动生成的读写调用点索引（脚本 `docs/gen_para_index.ps1`）|
| ~~`ParaFat参数ID清单.md`~~ | **已于 2026-09-18 删除**：其独有内容（操作手册 / 源码速查）并入 `docs/PARA_ID_LIST.md` 第 8 节；ID 数据表以自动生成的 `docs/PARA_ID_TABLE.md` 为准 |
| `SPI_Flash_Layout.md` | Flash 空间布局 |
| `Cparafat检.txt` | ParaFat 历史 Bug 分析（部分结论可能已修复，需以当前代码为准）|

---

> 生成时间：2026-07-16
> 更新时间：**2026-09-18** —— 补 `parafatPdu` 章节；**修正下电参数位域格式（原误写 bit23-13/bit12-2）**；补 100~138 参数；新增「Flash 持久化机制」章节
