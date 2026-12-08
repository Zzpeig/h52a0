# SNMP 功能移植到 STM32F105 工程评估

> **记录时间**：2026-09-22
> **移植对象**：`E:\H52A0_FreeRtos\SNMP\` 全部 SNMP 功能（SNMPv3 Agent + trap）
> **目标平台**：**STM32F105**（Cortex-M3，72 MHz，无 FPU，Flash 64~256 KB / RAM 通常 64 KB）
> **依据**：本工程源码实测 + `GD32F470.map` 编译产物统计 + 实机验证记录（见 `仿真下载环境说明.md` §11）
>
> **结论速览**：
> - **协议栈约 85% 的代码是纯 C、零平台依赖，可直接搬**
> - **难度不在协议栈，而在：① MIB 数据源的业务耦合（最大）② 网络接口适配 ③ F105 的硬件约束**
> - **最小可用 ≈ 5 天；完整采集 ≈ 10~16 天**

---

## 一、结论速览

| 移植模式 | 范围 | 工作量 | 适合场景 |
|---|---|---|---|
| **A 最小可用** | 只要 **v3 采集**（3~5 个关键 OID），无 trap | **≈ 5 天（1 周）** | 只要能读到几个量 |
| **B 完整采集** | **全 MIB 分支** + trap 上报（不含业务告警联动）| **10~16 天（2.5~3.5 周）** | 常规 NMS 对接 |
| **C 完整移植** | 采集 + trap + **告警联动** + 参数持久化 + 菜单 | **14~18 天（3~4 周）** | 与现有工程同等能力 |

---

## 二、SNMP 栈的真实体积（本工程 map 实测）

| 模块 | Code | RO Data | RW | ZI | 说明 |
|---|---|---|---|---|---|
| `snmp_sha1.o` | **5072** | 28 | 0 | 0 | SHA1 + SHA256 + HMAC-MD5 |
| `snmp_decode.o` | **4058** | 232 | 12 | 40 | 报文解码（源码 54 KB）|
| `rfc_1066.o` | **2246** | 168 | 260 | 956 | 标准 MIB-2 |
| `snmp_encode.o` | **2238** | 46 | 28 | 0 | 报文编码 |
| `snmptask.o` | **1308** | 128 | 508 | 1192 | 任务与调度（含 4 账户参数）|
| `snmp_agent.o` | **1248** | 182 | 132 | 28 | **业务 MIB（高耦合）** |
| `snmp_aes.o` | **1040** | 14 | 267 | 0 | AES-128-CFB |
| `oid_signal_mib.o` | **1024** | 20 | 0 | 132 | 企业树分发 |
| `snmp_crypto.o` | **916** | 26 | 0 | 224 | 密钥派生 |
| `snmp_des.o` | **748** | 18 | 0 | 0 | DES（本工程未启用）|
| `mib.o` | **730** | 24 | 4 | 0 | MIB 注册/遍历 |
| `snmp_trap_simple.o` | **300** | 38 | 0 | 372 | trap 构造 |
| `snmp.o` | **136** | 18 | 44 | 144 | 入口与配置 |
| **合计** | **21,064** | **942** | **1,255** | **3,088** | |

- **Flash 占用 ≈ 22.0 KB**（Code 21 KB + RO Data 0.9 KB）
- **RAM 占用 ≈ 4.3 KB**（RW 1.3 KB + ZI 3.1 KB）
- **再加 SNMP 任务栈 + trap 队列 ⇒ 实际 RAM ≈ 6~8 KB**

**源码规模**：**40 个文件，合计 304.4 KB**（`.c` / `.cpp` / `.h`）

---

## 三、可移植性分级（三层）

### 3.1 🟢 第一层：纯协议栈 —— 零改动直接搬（约占 70% 代码）

| 文件 | 平台依赖 | 备注 |
|---|---|---|
| `src/core/snmp_decode.c` | ❌ 无 | 仅 `<string.h>/<stdio.h>/<stdlib.h>` |
| `src/core/snmp_encode.c` | ❌ 无 | 同上 |
| `src/core/snmp_crypto.c` | ❌ 无 | 密钥派生 |
| `src/core/snmp_trap_simple.c` | ❌ 无 | trap 构造 |
| `src/core/snmp.c` | ❌ 无 | 入口与配置 |
| `src/asn1/asn.1.c` | ❌ 无 | ASN.1 编解码 |
| `src/crypto/aes/snmp_aes.c` | ❌ 无 | 纯算法 |
| `src/crypto/des/snmp_des.c` / `des.c` | ❌ 无 | 纯算法 |
| `src/crypto/sha1/snmp_sha1.c` / `sha256.c` | ❌ 无 | 纯算法 |
| `src/crypto/md5/md5.c` / `hmac_md5.c` | ❌ 无 | 纯算法 |
| `src/mib/mib.c` | ❌ 无 | MIB 注册与遍历 |
| `inc/**` 全部头文件 | ❌ 无 | — |

⇒ **这 13 个 `.c` 直接复制即可编译，只需处理编译器差异。**

### 3.2 🟡 第二层：接口适配层 —— 需对接 F105 设施

| 依赖 | 本工程实现 | F105 需要做什么 | 工时 |
|---|---|---|---|
| **网络收发** | `src/network/w5500_network_interface.c`（**仅 3.5 KB**）实现 `network_interface_t` 的 7 个函数 | **写一个等价文件**对接 F105 网口（W5500 / LwIP+MAC / 其他）| **1~2 天** |
| **1 秒时基** | `gtimeCount1s` | 提供同名 1s 累加变量 | **0.2 天** |
| **`boots`（引擎重启计数）** | **backup SRAM**（`SNMP_BOOTS_IDX 4`）| ⚠️ **F105 无 backup SRAM** ⇒ 改用 **RTC 后备寄存器 BKP_DRx** 或 Flash 计数器 | **0.5 天** |
| **参数持久化**（账户 / trap IP）| `parafat` | 对接 F105 参数系统；**或直接写死默认值**（0 成本）| **0~1 天** |
| **FreeRTOS 任务/队列** | `xTaskCreate` / `xQueueCreate` | 同 FreeRTOS 则零改动；裸机需改轮询 | **0~1 天** |

> ✅ `network_interface_t` 只有 **7 个函数指针**，适配面很小。

```6:16:SNMP/inc/network/network_interface.h
typedef struct
{
    int (*init)(uint8_t socket, uint16_t port);
    int (*receive)(uint8_t socket, uint8_t *buffer, uint16_t len, uint8_t *remote_ip, uint16_t *remote_port);
    int (*send)(uint8_t socket, uint8_t *buffer, uint16_t len, uint8_t *remote_ip, uint16_t remote_port);
    int (*is_connected)(uint8_t socket);
    int (*is_link_up)(void);                                    // 链路检测
    int (*check_network_status)(uint8_t socket, uint16_t port); // 统一网络状态检查
    int  (* ckeck_reset)(void);
    const char *name;
} network_interface_t;
```

> ⚠️ `socket` 是 W5500 概念。若 F105 用 MAC + LwIP，可忽略该参数或做映射。

### 3.3 🔴 第三层：业务耦合层 —— 必须重写（最大工作量）

| 文件 | 耦合内容 | 处理方式 | 工时 |
|---|---|---|---|
| **`snmp_agent.c`** ★ | **直接引用约 40 个业务全局变量**：`BattVolt`、`showBatt1/2`、`gmoduleAC->Vac[]`、`tempVal[]`、`gRecData[]`、`gPvData[]`、`gRecMange`、`gPvMange`、`SnmpGetBattPara()`、`SnmpSetBattPara()`、`SnmpGetBattStatus()`、`snmpGetBattSoc()`、`SnmpAlarmHistGet()` … | **按 F105 实际变量逐个替换**；不需要的分支直接删 | **3~5 天** |
| `oid_signal_mib.c` | MIB 分发框架（**低耦合**）| 基本可复用，只需与新的 `snmp_agent.c` 对齐叶子数 | **0.5 天** |
| **`rfc_1066.c`**（59 KB，最大文件）| **lwIP 相关**：`netif_list`、`arp_table`、`netif->hwaddr`、`ifTable` | 替换成 F105 网口信息；**或用精简版**（只留 `sysDescr` / `sysObjectID` / `sysUpTime` / `sysContact`）| **1~2 天** |
| **`SnmpTask.cpp`** | 告警结构 `Alarm`、`AlarmToString()`、`SendAlarmToQueue()`、菜单接口 | 对接 F105 告警系统；**或先整体去掉 trap** | **0~3 天** |
| `snmp.cpp` | 任务封装（2.1 KB）| 视 F105 任务模型调整 | **0.2 天** |

---

## 四、STM32F105 硬件约束（⚠️ 最需要提前确认）

| 项目 | STM32F105 | 本工程（GD32F470）| 影响 |
|---|---|---|---|
| **内核** | Cortex-**M3**，72 MHz，**无 FPU** | Cortex-M4F，240 MHz，带 FPU | ⚠️ **SHA1/AES 纯软件实现在 72 MHz 下慢约 3~4 倍**；单次认证约几百 µs，**仍可接受** |
| **Flash** | **64~256 KB**（F105RB=128K / RC=256K）| 2 MB（App 用 245 KB）| ⚠️ **SNMP 要 22 KB** ⇒ 若工程已用 80% 会放不下 ⇒ **需精简（见附录 C）** |
| **RAM** | **通常 64 KB** | 704 KB | ⚠️ **SNMP 要 6~8 KB（含栈/队列）** ⇒ 需确认剩余 RAM；`SNMP_MAX_LEN` 已是 768，不算大 |
| **backup SRAM** | ❌ **无** | ✅ 有 | **`boots` 需改用 BKP 寄存器或 Flash** |
| **编译器** | 可能 **AC5** 或 **AC6(clang)** | ARMCC **5.05** | ⚠️ AC6 更严格，可能需修若干告警/错误 |

> **性能预估**（72 MHz Cortex-M3）：AES-128-CFB 加密 768 B ≈ **1~3 ms**；HMAC-SHA1 ≈ **0.3~0.8 ms** ⇒ 对秒级轮询无影响。

---

## 五、工作量分解

### 5.1 模式 A：最小可用（≈ 5 天）

| # | 阶段 | 工时 |
|---|---|---|
| 1 | 源码提取（只搬 13 个纯协议文件 + 精简 MIB）| 0.5 天 |
| 2 | 编译打通 | 1 天 |
| 3 | 网络接口（7 个函数）| 1 天 |
| 4 | 时基 + boots（BKP）| 0.5 天 |
| 5 | **MIB 只做 3~5 个 OID**（如型号/版本/1 个测量值）| 1 天 |
| 6 | 测试 | 1 天 |
| | **合计** | **≈ 5 天** |

### 5.2 模式 B：完整采集 + trap（推荐基准，10~16 天）

| # | 阶段 | 内容 | 工时 |
|---|---|---|---|
| 1 | 源码提取与工程集成 | 建 `SNMP/` 目录，复制 40 个文件，加入 `.uvprojx`，配 include 路径 | 0.5 天 |
| 2 | 编译打通 | 解决 AC5/AC6 差异、补 `extern`、去掉 GD32 专有头文件引用 | 1~2 天 |
| 3 | 网络接口适配 | 实现 `network_interface_t` 的 7 个函数 | 1~2 天 |
| 4 | 时基与 boots | `gtimeCount1s` 接入；`boots` 改用 BKP 寄存器 | 0.7 天 |
| 5 | `rfc_1066.c` 适配 | 精简为标准 MIB-2 最小集 | 1 天 |
| 6 | **MIB 数据源重建** ★ | 按 F105 业务重写 `snmp_agent.c` 的分支与叶子 | **3~5 天** |
| 7 | trap 适配 | `ProcessTrapQueue` + 目标 IP 管理（可先写死 1 个目标）| 1~2 天 |
| 8 | 测试与调优 | v3 认证、三种请求、trap、内存/栈溢出、72 MHz 性能 | 2~3 天 |
| | **合计** | | **10.2~16.2 天** |

### 5.3 模式 C：完整移植（14~18 天）

在模式 B 基础上追加：

| # | 阶段 | 工时 |
|---|---|---|
| 9 | 告警系统对接（`Alarm` 结构 / `AlarmToString` / 入队）| 2~3 天 |
| 10 | 参数持久化（账户 / trap IP / 使能）| 1~2 天 |
| 11 | 菜单界面（可选）| 1~2 天 |

---

## 六、风险与应对

| 风险 | 概率 | 应对 |
|---|---|---|
| **F105 Flash 放不下 22 KB** | 🟡 中 | **精简**：删 DES（−0.8 KB）、简化 `rfc_1066`（−2 KB）、减 MIB 分支（−0.5~2 KB）⇒ **可压到 15~17 KB** |
| **F105 RAM 不足** | 🟡 中 | `SNMP_MAX_LEN` 768 → **512**（省 ~0.5 KB）；`SNMPV3_BUF_MAX` 同步降 |
| **72 MHz 下加解密慢** | 🟢 低 | 见第四章性能预估，对秒级轮询无影响 |
| **AC6 编译错误多** | 🟡 中 | 优先用 **AC5**（与本工程一致）；必须 AC6 则预留 1 天 |
| **`snmp_agent.c` 业务语义对不上** | 🔴 高 | **先做"最小 OID 集"跑通**，再逐步加分支，避免一次性全改 |
| **无 backup SRAM** | 🟢 低 | 用 F105 的 **BKP_DR1~DR10**（RTC 后备寄存器，有电池时保持）存 `boots` |
| **trap 需 4 目标但 F105 只需 1 个** | 🟢 低 | 简化为单目标写死 |

---

## 七、建议路径（两阶段，降风险）

> **阶段 1（≈ 5 天）**：先做**模式 A** —— 把纯协议栈搬过去 + 跑通 **v3 采集 5 个 OID**。
> 这一步即可验证四个关键假设：
> **① 编译器/工程集成没问题 ② F105 的 Flash/RAM 够用 ③ 网络接口通 ④ 72 MHz 性能可接受**
> 四个假设一旦验证，后续工作量就变成**线性填充 MIB**，风险与工时都能准确估出。
>
> **阶段 2（5~11 天）**：再按需补全 MIB 分支 + trap（+ 告警联动）。

---

## 八、待确认信息清单（影响估算精度）

| # | 待确认 | 为什么重要 |
|---|---|---|
| 1 | **F105 具体型号**（F105RB / RC / VC？）| 决定 Flash（128/256 KB）与 RAM（64 KB）|
| 2 | **现有 F105 工程的 Flash/RAM 占用率** | 决定 22 KB 能否直接加 |
| 3 | **F105 工程的网口方案**（W5500 / LwIP+MAC / 其他？）| 决定网络接口适配工时 |
| 4 | **是否使用 FreeRTOS** | 决定任务/队列改造量 |
| 5 | **编译器是 AC5 还是 AC6** | 决定编译打通工时 |
| 6 | **需要哪些 MIB 数据点**（列清单）| **直接决定第 6 阶段工时（3~5 天）** |
| 7 | **是否需要 trap / 告警联动** | 决定是否要碰告警系统 |

---

## 附录 A：完整文件清单（40 个文件 / 304.4 KB）

### A.1 🟢 纯协议栈（可直接搬）

| 文件 | 大小 | 说明 |
|---|---|---|
| `src/core/snmp_decode.c` | 54,685 B | 报文解码（最大）|
| `src/core/snmp_encode.c` | 18,297 B | 报文编码 |
| `src/asn1/asn.1.c` | 13,386 B | ASN.1 编解码 |
| `src/core/snmp_trap_simple.c` | 10,434 B | trap 构造 |
| `src/crypto/aes/snmp_aes.c` | 10,547 B | AES-128-CFB |
| `src/crypto/des/snmp_des.c` | 9,169 B | DES（未启用，可删）|
| `src/core/snmp_crypto.c` | 7,799 B | 密钥派生 |
| `src/mib/mib.c` | 7,768 B | MIB 注册/遍历 |
| `src/crypto/md5/md5.c` | 8,410 B | MD5 |
| `src/crypto/sha1/sha256.c` | 6,861 B | SHA256 |
| `src/crypto/des/des.c` | 6,826 B | DES 核心（可删）|
| `src/crypto/sha1/snmp_sha1.c` | 5,786 B | SHA1 + HMAC |
| `src/core/snmp.c` | 5,187 B | 入口与配置 |
| `src/crypto/hamc/hmac_md5.c` | 1,506 B | HMAC-MD5 |

### A.2 🟡 接口适配层

| 文件 | 大小 | 移植处理 |
|---|---|---|
| **`src/network/w5500_network_interface.c`** | **3,491 B** | ★ **必须替换成 F105 网络实现** |
| `inc/network/network_interface.h` | 696 B | 保持（接口定义）|

### A.3 🔴 业务耦合层

| 文件 | 大小 | 移植处理 |
|---|---|---|
| **`src/mib/rfc_1066.c`** | **59,166 B** | ★ 替换 lwIP 依赖 / 精简 |
| **`SnmpTask.cpp`** | **23,350 B** | ★ 对接 F105 任务与告警 |
| **`src/mib/oid_signal_mib.c`** | **11,104 B** | 基本可复用 |
| **`snmp_agent.c`** | **9,639 B** | ★ **按 F105 业务重写** |
| `snmp.cpp` | 2,120 B | 视任务模型调整 |

### A.4 头文件（17 个，共约 20 KB）

`snmp.h`(581 B) / `SnmpTask.h`(1,554 B) / `snmp_agent.h`(2,036 B) /
`inc/core/snmp.h`(11,378 B) / `snmp_encode.h`(676 B) / `snmp_decode.h`(1,264 B) /
`snmp_crypto.h`(876 B) / `snmp_trap_simple.h`(1,124 B) /
`inc/mib/mib.h`(1,303 B) / `oid_signal_mib.h`(2,249 B) / `rfc_1066.h`(3,329 B) /
`inc/asn1/asn.1.h`(3,468 B) /
`inc/crypto/aes/snmp_aes.h`(772 B) / `des/snmp_des.h`(548 B) / `des/des.h`(1,185 B) /
`sha1/snmp_sha1.h`(775 B) / `sha1/sha256.h`(1,299 B) /
`md5/md5.h`(531 B) / `hmac/hmac_md5.h`(548 B) /
`inc/network/network_interface.h`(696 B)

---

## 附录 B：需在 F105 上实现的网络接口（7 个函数）

参考本工程的 W5500 实现（`src/network/w5500_network_interface.c`，仅 3.5 KB）：

| 函数 | 职责 | 关键点 |
|---|---|---|
| `init(socket, port)` | 打开 socket 并绑定 `port`（161）| F105 若用 LwIP 则创建 UDP PCB |
| `receive(socket, buf, len, remote_ip, remote_port)` | 收报文并回填对端地址 | 阻塞或带超时，需与任务循环配合 |
| `send(socket, buf, len, remote_ip, remote_port)` | 发报文到指定对端 | trap 用 162 端口 |
| `is_connected(socket)` | socket 是否就绪 | — |
| `is_link_up()` | 物理链路状态 | 用于 linkUp/linkDown trap（可选）|
| `check_network_status(socket, port)` | 统一状态检查 | 在 send 前调用 |
| `ckeck_reset()` | 复位网卡 | 视硬件 |

> 另需在 `SnmpTask.cpp` 附近提供 `extern const network_interface_t xxx_network_interface;`

---

## 附录 C：Flash / RAM 精简方案（若 F105 空间紧张）

| 精简项 | 节省 | 影响 |
|---|---|---|
| **删除 DES 与 DES 相关代码** | **≈ 0.8 KB Code + 0.8 KB RO** | 本工程账户只用 AES，无影响 |
| **删除 MD5 / HMAC-MD5** | ≈ 1.0 KB | 账户只用 SHA，无影响（需同步删 `snmp.h` 的 include）|
| **`rfc_1066.c` 只留 `sysDescr`/`sysObjectID`/`sysUpTime`/`sysContact`** | **≈ 2.0 KB** | 失去 `ifTable`/ARP 表；多数 NMS 只需前 4 个 |
| **MIB 分支按需裁剪**（如只要 Ident + System + Battery）| **≈ 0.5~2 KB** | 由需求清单决定 |
| **`SNMP_MAX_LEN` 768 → 512** | RAM ≈ **0.5 KB** | 大表 GETBULK 需更多次往返 |
| **`SNMPV3_BUF_MAX` 768 → 512** | RAM ≈ **0.3 KB** | 同上 |
| **trap 目标从 4 个减为 1 个** | RAM ≈ 0.1 KB | 单 NMS 场景够用 |
| **`MAX_SNMPV3_USERS` 4 → 2** | RAM ≈ 0.1 KB | 只留 admin + 1 个只读账户 |
| **合计可压至** | **Flash ≈ 15~17 KB，RAM ≈ 3~5 KB** | — |

---

## 附录 D：源码出处与参考索引

| 内容 | 位置 |
|---|---|
| 网络接口定义 | `SNMP/inc/network/network_interface.h` |
| W5500 适配实现（移植参考模板）| `SNMP/src/network/w5500_network_interface.c` |
| 配置结构（账户/引擎/团体字）| `SNMP/inc/core/snmp.h`（`_snmp_params` / `_snmpv3_user`）|
| 报文长度与缓冲宏 | `SNMP/inc/core/snmp.h:20-25`（`SNMP_MAX_LEN` 等）|
| 算法与权限常量 | `SNMP/inc/core/snmp.h:38-58` |
| 版本分流点（v1/v2c 关闭处）| `SNMP/src/core/snmp_decode.c:1290-1368` |
| v1/v2c 接收处理（完整保留未调用）| `SNMP/src/core/snmp_decode.c:1072-1288` |
| v1/v2c trap 构建（现成）| `SNMP/src/core/snmp_encode.c:319` / `:345` |
| 告警 trap 构造 | `SNMP/SnmpTask.cpp:251-272` |
| 企业 OID 宏 | `SNMP/SnmpTask.cpp:37-38` |
| 业务 MIB 叶子定义 | `SNMP/snmp_agent.c` |
| 企业树分发框架 | `SNMP/src/mib/oid_signal_mib.c` |
| 标准 MIB-2 | `SNMP/src/mib/rfc_1066.c` |
| 编译体积统计 | `D:\H52A0_KeilOutPut\List\GD32F470.map`（`Image component sizes` 段）|
| 对接与验证记录 | `IO-Platform对接评估.md`、`仿真下载环境说明.md` §11 |

---

*文档结束。若确认了第八章的 7 项信息，请更新「一、结论速览」与「五、工作量分解」两处的工时估算。*
