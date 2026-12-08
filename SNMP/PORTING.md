# SNMP 模块独立移植指南

本指南说明如何把 `SNMP/` 下的 SNMP 协议栈（v1/v2c/v3 + Trap）移植到新工程 / 新硬件，
而不牵连工程内的业务处理代码。

---

## 1. 模块边界

| 类别 | 位置 | 是否随移植带走 |
|------|------|----------------|
| 协议栈（封包 / 解包 / USM / VACM / Trap 打包 / MIB 注册） | `SNMP/src/core/*.c`、`SNMP/src/mib/*.c`、`SNMP/inc/**`（含自包含类型头 `inc/core/snmp_types.h`） | **是** |
| 收发抽象层 | `SNMP/inc/network/network_interface.h` + 你的网卡驱动实现 | **是**（驱动需按新硬件重写） |
| MIB 业务回调接口（纯声明，零业务依赖） | `SNMP/snmp_agent.h` | **是** |
| 工程适配层（端口层） | `SNMP/snmp_port.h` + `SNMP/SnmpTask.cpp` 中"提供符号"的部分 | **改写**（对接你的参数区 / RTOS / 网卡） |
| 业务处理（响应构造、读 `gPdu`、告警/心跳 trap 编排） | `SNMP/SnmpTask.cpp` 的 `OnTick` / 各回调实现 | 保留在工程内，**不外移** |
| MIB 业务实现（节点注册表 `g_snmp_node_list[]` + 全局读/写回调，依赖工程实时数据） | `SNMP/snmp_agent.c` | 保留在工程内，**按新工程业务重写** |

核心结论：协议栈只依赖标准库 + `snmp_port.h` / `snmp_agent.h` 声明的符号，
不感知 W5500、FreeRTOS 或业务数据；类型别名由 `inc/core/snmp_types.h` 自包含
（不再依赖工程的 `BSP/NET/types.h`）。

---

## 2. 移植方必须提供的符号（端口层契约）

其中 (1)~(5) 类符号集中在 `SNMP/snmp_port.h`；(6) 类为 MIB 业务回调，声明在 `SNMP/snmp_agent.h`。
移植时需在工程适配层提供以下 6 类符号：

### (1) 网络收发层实例 —— `network_interface_t`
```c
extern const network_interface_t w5500_network_interface;
```
实现 `network_interface_t`（见 `inc/network/network_interface.h`）的 12 个方法：
`init/receive/send/is_connected/is_link_up/check_network_status/ckeck_reset/open/close/poll_state/rx_pending/get_eth_mac`。
移植到其他网卡（LAN8720、裸 socket 等）只要换一份实现，协议栈通过 `netif->xxx` 调用，无需改动。

### (2) SNMP 运行参数实例 —— `_snmp_params snmp_parameters`
声明在 `inc/mib/rfc_1066.h`（无需在 `snmp_port.h` 重复）。必须由工程从参数区加载并初始化：
- `engine_id[11]` + `engine_id_len=11`：**必须基于网卡 MAC 派生**（见 `snmp_build_engine_id()`），确保每台设备唯一；
- `users[MAX_SNMPV3_USERS]`：USM 用户名 / 密码 / `auth_type` / `priv_type` / `enabled`；
- `read_community` / `write_community` / `enable_v1v2c`：v1/v2c 团体字与开关；
- `trap_targets[MAX_TRAP_TARGETS]`：每个 NMS 的 IP / 端口 / `user_index` / `enabled`；
- `traps_enabled` / `authen_traps_enabled`：trap 总开关与认证失败 trap 开关。
注入方式：启动时调用 `snmp_init(&snmp_parameters)` / `snmp_setup(&snmp_parameters)`。

### (3) 运行时节拍喂入 —— `gtimeCount1s`
定义在 `src/core/snmp.c`（`uint32_t`，初值 10），协议栈读它作为 `sysUpTime` 与 v3 引擎时间。
**必须在 1 秒周期的节拍里自增**，否则 v3 时间窗口校验（|engineTime 差| ≥ 150s）会在约 150s 后
静默丢弃报文：
```c
gtimeCount1s++;   /* 每 1s 调用一次；类型为 uint32_t */
```
- **本工程已实现**：`Drivers/BSP/TIMER/timer.c` 的 `TIMER6_IRQHandler()` 中，TIMER6 每 500ms 进一次中断、
  每 2 次（即 1s）执行一次 `gtimeCount1s++`，无需移植方额外处理。
- 移植到新硬件时，需在等价的 1s 时基（SysTick / 定时器 ISR / RTOS tick hook）里同样自增。
> `gtimeCount10ms` 为历史占位符号，当前代码已改用 `gtimeCount1s`，**无需提供**。

### (4) 事件回调（OBSERVE 钩子）—— 必须实现
```c
void snmp_notify_auth_failure(void);   /* 认证失败：入队 authenticationFailure trap */
void snmp_notify_link_change(int link_up); /* link_up=1 入队 linkUp，=0 入队 linkDown */
void wdg_diag_get(unsigned int *out4);     /* 返回 4 字节看门狗/诊断量（diag MIB 读取） */
```

### (5) 账户 / 团体字配置接口（SnmpAcct 契约）—— 必须对接参数存储
```c
void SnmpGetAcctConfig(uint8_t idx, uint8_t *ip4, uint8_t *en);
void SnmpSetAcctConfig(uint8_t idx, const uint8_t *ip4, uint8_t en);
void SnmpGetAcctPwd(uint8_t acct, uint8_t isPriv, uint8_t *out13);
uint8_t SnmpGetAcctPwdChanged(uint8_t acct);
int SnmpSetAcctPwd(uint8_t acct, const uint8_t *auth12, const uint8_t *priv12);
void SnmpGetCommConfig(char *ro13, char *rw13, uint8_t *en);
uint8_t SnmpGetCommChanged(void);
int SnmpSetCommField(uint8_t isWrite, const char *comm12);
int SnmpSetV1v2c(uint8_t en);
```
移植时须把这些函数接到自己的参数存储（Flash / EEPROM / 菜单），否则 SNMP 账户与团体字无法持久化与读取。

### (6) MIB 业务回调（`snmp_agent.h` 契约）—— 必须提供
```c
/* MIB 节点注册表（协议栈遍历它来分发 OID） */
extern const SnmpGlobalNode g_snmp_node_list[];
extern const int          g_snmp_node_cnt;

/* 标量读 / 写 */
RetType ScalarGlobalGet(uint8_t branch_id, uint8_t leaf, void **data_ptr, int *len);
int     ScalarGlobalSet(uint8_t branch_id, uint8_t leaf, int val);

/* 表格读 / 写 */
RetType TableGlobalGet(uint8_t branch_id, uint8_t col, uint8_t row, void **val, int *len);
int     TableGlobalSet(uint8_t branch_id, uint8_t col, uint8_t row, int val);
```
本工程实现在 `SNMP/snmp_agent.c`（读电池 / 温度 / 整流 / 光伏 / 告警等实时业务数据）。
移植时按新工程的业务数据重写该文件即可，协议栈核心（`oid_signal_mib.c`）无需改动。

---

## 3. 编译文件清单

**随协议栈带走：**
- `SNMP/src/core/`：`snmp.c` `snmp_decode.c` `snmp_encode.c` `snmp_crypto.c` `snmp_trap_simple.c` `snmp_vacm.c`
- `SNMP/src/mib/`：`mib.c` `rfc_1066.c` `oid_signal_mib.c`
- `SNMP/inc/**`（所有头文件，含自包含类型头 `core/snmp_types.h`）
- `SNMP/snmp_agent.h`（MIB 业务回调接口）

**移植方提供 / 改写：**
- 你的网卡 `network_interface_t` 实现（如 `w5500_network_interface.c`）
- 工程侧 `snmp_port.h` 的实现（(1)~(5) 类符号）
- 工程侧 `snmp_agent.c`（(6) 类 MIB 业务回调）

> 协议栈内部不应再直接或间接 `#include` 工程的业务头文件；类型别名已由 `inc/core/snmp_types.h`
> 自包含（不再依赖工程 `BSP/NET/types.h`），所有外部依赖已收口到 `snmp_port.h` / `snmp_agent.h`。

---

## 4. 初始化流程

```c
/* 1. 网卡驱动完成底层初始化（MAC 就绪） */
/* 2. 从参数区加载 snmp_parameters（含基于 MAC 的 engine_id） */
SnmpNetLoadFromParam();          /* 本工程示例 */
/* 3. 注入参数并初始化协议栈 */
snmp_init(&snmp_parameters);
/* 4. 打开 SNMP 监听 socket（通过 netif->open） */
netif->open(SOCK_SNMP_V3, SNMP_PORT);
/* 5. 业务任务循环里：netif->poll_state / rx_pending / receive / 处理 / send。
      （gtimeCount1s 的自增已由 timer.c 的 TIMER6 中断完成，无需在此处理） */
```

---

## 5. 扩展 MIB（可选）

MIB 注册表 `g_snmp_node_list[]` 定义在**工程侧** `snmp_agent.c`（协议栈只通过 `snmp_agent.h` 引用它）。
要新增私有 MIB 节点，只需在 `g_snmp_node_list` 中追加 `SnmpGlobalNode` 项，
实现对应的 `handler` 即可，无需改动协议栈核心。

---

## 6. 移植检查清单

- [x] 提供 `network_interface_t` 实现并 `netif->open()` 成功
- [x] `snmp_parameters` 已加载且 `engine_id` 基于 MAC 唯一
- [x] `snmp_init(&snmp_parameters)` 已调用
- [x] 1s 节拍里 `gtimeCount1s++` 已实现（本工程在 `timer.c` 的 `TIMER6_IRQHandler`）
- [ ] 3 个回调（auth_failure / link_change / wdg_diag）已实现
- [ ] 9 个 SnmpAcct 配置接口已对接参数存储
- [ ] MIB 业务回调（`g_snmp_node_list` + 4 个 Global Get/Set）已按新工程实现
- [ ] 工程侧 `#include "snmp_port.h"` 且未出现协议栈对业务头的残留依赖
