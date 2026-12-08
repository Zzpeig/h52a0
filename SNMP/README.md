# SNMP 协议实现模块

> **简介**：本模块实现 SNMP **v1 / v2c / v3** 协议栈（含 Trap），支持 MD5 / SHA-1 认证与 DES / AES 加密。
> 采用**端口层解耦**设计：协议栈核心只依赖标准库 + 端口契约，可整体移植到其它工程 / 硬件。

---

## 文档目录

- [模块简介](#模块简介)
- [模块结构](#模块结构)
- [文件组织](#文件组织)
- [模块功能说明](#模块功能说明)
- [移植与解耦](#移植与解耦)
- [接口使用指南](#接口使用指南)
- [注意事项](#注意事项)
- [参考文档](#参考文档)

---

## 模块简介

本模块是 SNMP 协议的完整实现，具有以下特点：

| 特性 | 说明 |
|:-----|:-----|
| **协议支持** | SNMP v1 / v2c / v3（USM，authPriv 安全级别） |
| **认证机制** | MD5、SHA-1（HMAC-*-96，RFC 3414） |
| **加密功能** | DES-CBC（56bit）、AES-128-CFB128 |
| **访问控制** | 基于视图的 VACM（RFC 3415） |
| **Trap** | 标准 Trap（coldStart / warmStart / linkDown / linkUp / authFailure）+ 自定义 varbind |
| **ASN.1 编解码** | 完整实现基本编码规则（BER） |
| **MIB 管理** | 标准 MIB-2 最小集 + 私有 MIB（节点注册表 + 回调分发） |
| **可移植性** | 收发经 `network_interface_t` 抽象；类型自包含（`snmp_types.h`）；外部依赖收口到 `snmp_port.h` / `snmp_agent.h` |

> **提示**：本实现专为嵌入式系统设计，适用于 FreeRTOS 环境下的网络监控应用。

---

## 模块结构

SNMP 协议实现采用以下模块化设计：

```
SNMP 协议栈
├── asn1     → ASN.1(BER) 编解码
├── crypto   → MD5 / SHA-1 / HMAC / DES / AES
├── core     → SNMP v1/v2c/v3 核心（编解码 / USM / VACM / Trap / 统计）
├── mib      → MIB 树 + 标准与私有节点分发
├── network  → 网络接口抽象（network_interface_t，不感知具体网卡）
└── port     → 端口契约（snmp_port.h）+ MIB 业务接口（snmp_agent.h）
```

---

## 文件组织

```
SNMP/
├── inc/                       # 头文件目录
│   ├── asn1/                  # ASN.1 编解码头文件
│   ├── core/                  # SNMP 核心头文件（含自包含类型头 snmp_types.h）
│   ├── crypto/                # 加密算法头文件（md5/ sha1/ aes/ des/ hmac/）
│   ├── mib/                   # MIB 管理头文件
│   └── network/               # 网络接口抽象头文件
├── src/                       # 源文件目录（与 inc/ 同构）
│   ├── asn1/
│   ├── core/
│   ├── crypto/
│   ├── mib/
│   └── network/
├── snmp_agent.h               # MIB 业务回调接口（纯声明，随协议栈）
├── snmp_agent.c               # MIB 业务实现（工程侧，读实时数据）
├── snmp_port.h                # 端口层契约（移植接口）
├── SnmpAcct.h                 # 账户 / 团体字配置接口
├── SnmpTask.h / SnmpTask.cpp  # 工程侧 SNMP 任务（收发循环 + 业务编排）
├── PORTING.md                 # 独立移植指南
└── README.md                  # 本文档
```

### 核心文件列表

| 模块 | 头文件 | 源文件 | 说明 |
|:----|:------|:------|:-----|
| **asn1** | `asn.1.h` | `asn.1.c` | ASN.1 编解码实现 |
| **core** | `snmp.h`、`snmp_types.h`、`snmp_decode.h`、`snmp_encode.h`、`snmp_crypto.h`、`snmp_vacm.h`、`snmp_trap_simple.h` | `snmp.c`、`snmp_decode.c`、`snmp_encode.c`、`snmp_crypto.c`、`snmp_vacm.c`、`snmp_trap_simple.c` | SNMP 核心协议处理 |
| **crypto** | `md5/md5.h`、`sha1/*.h`、`aes/snmp_aes.h`、`des/*.h`、`hmac/hmac_md5.h` | 对应 `.c` | 安全认证与加密 |
| **mib** | `mib.h`、`rfc_1066.h`、`oid_signal_mib.h` | `mib.c`、`rfc_1066.c`、`oid_signal_mib.c` | MIB 节点管理 |
| **network** | `network_interface.h` | `w5500_network_interface.c` | 网络接口抽象（可替换） |

---

## 模块功能说明

### asn1 模块
> **ASN.1 编解码功能**
>
> - 实现 ASN.1 基本编码规则（BER）
> - 提供 OID（对象标识符）的编码和解码
> - 支持 TLV（Tag-Length-Value）结构的解析

### core 模块
> **SNMP 核心协议处理**
>
> - SNMP 消息的解析和构建（v1 / v2c / v3）
> - PDU 处理（Get / GetNext / GetBulk / Set / Response / Trap / Report）
> - 变量绑定处理
> - USM 认证 / 加密与 VACM 访问控制
> - **`snmp_types.h`**：协议栈自包含类型别名（`u8/u16/u32`、`uint8/uint16/uint32`），
>   使核心无需依赖工程的 `BSP/NET/types.h`

### crypto 模块
> **安全认证与加密**
>
> - MD5 和 SHA-1 哈希算法实现
> - HMAC-MD5 / HMAC-SHA1 认证算法
> - DES 和 AES 加密算法实现
> - 密码转密钥（Password-to-Key）与密钥本地化

### mib 模块
> **MIB 节点管理**
>
> - MIB 节点注册和管理机制（`g_snmp_node_list[]`）
> - RFC 1066 标准 MIB 实现（`sysUpTime` / `ifTable` 等）
> - 私有 MIB 节点分发（`oid_signal_mib.c`）
> - OID 匹配和查找算法

### network 模块
> **网络接口抽象**
>
> - `network_interface_t` 抽象层（12 个方法，见 `inc/network/network_interface.h`）
> - UDP 数据包的发送和接收
> - 网络 / 链路状态检查与 MAC 读取（用于生成 engineID）
> - 当前实现对接 W5500（`w5500_network_interface.c`），换网卡只需替换该文件

---

## 移植与解耦

本模块已做**端口层解耦**，协议栈核心（`src/*` + `inc/**` + `snmp_agent.h`）满足：

- **零工程依赖**：核心只 `#include` 标准库与模块内部头，不再引用工程 `BSP/NET/types.h`（类型由 `inc/core/snmp_types.h` 自包含）；
- **收发抽象**：核心通过 `netif->xxx` 调用，不感知 W5500 / LAN8720 / 裸 socket；
- **依赖收口**：所有外部依赖集中在 `snmp_port.h`（(1)~(5) 类符号）与 `snmp_agent.h`（(6) 类 MIB 业务回调）。

移植到新工程时，需在**工程侧**提供以下 6 类符号：

| # | 符号 | 位置 | 说明 |
|:-:|:-----|:-----|:-----|
| 1 | `network_interface_t` 实例 | `snmp_port.h` | 网卡收发实现（如 `w5500_network_interface`） |
| 2 | `_snmp_params snmp_parameters` | `snmp_port.h` / `rfc_1066.h` | 运行参数（engineID / USM 用户 / 团体字 / trap 目标） |
| 3 | `gtimeCount1s++` | 1s 时基处 | sysUpTime 与 v3 引擎时间节拍（**必须喂**） |
| 4 | 3 个事件回调 | `snmp_port.h` | `snmp_notify_auth_failure` / `snmp_notify_link_change` / `wdg_diag_get` |
| 5 | 9 个 SnmpAcct 接口 | `SnmpAcct.h` | 账户 / 团体字读写（对接参数存储） |
| 6 | MIB 业务回调 | `snmp_agent.h` | `g_snmp_node_list[]` / `g_snmp_node_cnt` / `ScalarGlobalGet` / `ScalarGlobalSet` / `TableGlobalGet` / `TableGlobalSet` |

> 详细步骤、初始化流程与检查清单见 **[PORTING.md](PORTING.md)**。

---

## 接口使用指南

### 1. SNMP 代理初始化

```c
_snmp_params snmp_parameters = {
    .enabled            = 1,
    .use_v3             = 1,               /* 1=SNMPv3 */
    .enable_v1v2c       = 0,               /* 1=同时允许 v1/v2c */
    .read_community     = "public",
    .write_community    = "private",
    .engine_id          = {0x80,0x00,...}, /* 建议由 MAC 派生，见 snmp_build_engine_id() */
    .engine_id_len      = 11,
    .boots              = 0,
    .traps_enabled      = 1,               /* trap 总开关 */
    .authen_traps_enabled = 1,             /* 11.30：仅认证失败 trap */
    .users = {
        /* username, auth_pass, priv_pass, auth_type, priv_type, {auth_key},{priv_key}, level, enabled */
        {"admin", "Admin@123456", "Admin@123456", AUTH_SHA, PRIV_AES, {0},{0}, USER_LEVEL_READ_WRITE, 1},
        {"USER1", "User@123456",  "User@123456",  AUTH_SHA, PRIV_AES, {0},{0}, USER_LEVEL_READ,       1},
    },
    .trap_targets = {
        {{192,168,12,100}, 162, 1, 0},     /* ip, port, enabled, user_index */
    },
};

snmp_init(&snmp_parameters);   /* 内部会调用 snmp_setup()，两者择一即可 */
```

### 2. 收发循环（经 `network_interface_t`，不碰网卡寄存器）

```c
const network_interface_t *netif = &w5500_network_interface;

netif->init(SOCK_SNMP_V3, SNMP_PORT);
netif->open(SOCK_SNMP_V3, SNMP_PORT);          /* 创建 UDP 监听 socket */

while (1) {
    if (netif->rx_pending(SOCK_SNMP_V3) > 0) {
        uint8_t  rx[SNMP_MAX_LEN], ip[4]; uint16_t port;
        int len = netif->receive(SOCK_SNMP_V3, rx, sizeof(rx), ip, &port);
        if (len > 0) {
            /* 处理请求 → 得到响应长度，原址回填 */
            int out = snmp_process(rx, len, rx);   /* 见 SnmpTask.cpp 的实际调用 */
            if (out > 0) netif->send(SOCK_SNMP_V3, rx, out, ip, port);
        }
    }
    vTaskDelay(5 / portTICK_RATE_MS);
}
```

### 3. 运行时节拍（sysUpTime / v3 引擎时间）

```c
gtimeCount1s++;   /* uint32_t，每 1s 自增一次；
                     本工程已在 Drivers/BSP/TIMER/timer.c 的 TIMER6_IRQHandler() 中完成 */
```

### 4. MIB 业务回调（工程侧 `snmp_agent.c`）

```c
const SnmpGlobalNode g_snmp_node_list[] = {
    {NODE_SCALAR, SNMP_IDENT,       9},
    {NODE_SCALAR, SNMP_SYSTEM,      9},
    {NODE_TABLE,  SNMP_RECTIFIER_TABLE, 8, 16},
    /* ... */
};
const int g_snmp_node_cnt = sizeof(g_snmp_node_list) / sizeof(g_snmp_node_list[0]);

RetType ScalarGlobalGet(uint8_t branch_id, uint8_t leaf, void **data, int *len) {
    static int num;
    switch (branch_id) {
        case SNMP_SYSTEM: /* ... */ num = BattVolt; *data = &num; return RET_INT;
        /* ... */
    }
    return RET_NULL;
}
```

### 5. 发送 Trap

```c
_oid cold_start = {SNMPTRAP_COLDSTART_OID};   /* 1.3.6.1.6.3.1.1.5.1 */

/* 简化 trap：自动携带 sysUpTime.0 + snmpTrapOID.0 两个 varbind */
trap_send_simple(&cold_start, 3, auth);

/* 自定义 varbind 的 trap */
_trap_varbinding vbs[] = {
    { .oid = {{1,3,6,1,4,1,61739,1,1,1,1}, 11}, .data = "H52A0", .data_length = 5, .type = ASN_OCTET_STRING }
};
trap_send(vbs, 1, &cold_start, 3, auth);
```

---

## 注意事项

> **重要提示**
>
> 1. **1s 时基必须喂入**：`gtimeCount1s` 若不递增，`sysUpTime` 恒为常量，且 SNMPv3 时间窗口校验
>    （|engineTime 差| ≥ 150s）会在约 150s 后开始静默丢弃报文。
> 2. **engineID 唯一性**：`engine_id` 必须由网卡 MAC 派生（`snmp_build_engine_id()`），确保每台设备唯一。
> 3. **内存管理**：嵌入式环境中注意 SNMP 任务的栈空间分配，建议最小 512 字节。
> 4. **网络接口**：收发基于 `network_interface_t` 抽象层，移植到其它平台只需实现该接口。
> 5. **任务优先级**：FreeRTOS 环境中 SNMP 任务优先级建议设置为 3。
> 6. **类型自包含**：协议栈类型定义在 `inc/core/snmp_types.h`，不再依赖工程的 `BSP/NET/types.h`。
> 7. **移植**：完整移植步骤见 [PORTING.md](PORTING.md)。

---

## 参考文档

- RFC 3410 - Introduction and Applicability Statements for Internet-Standard Management Framework
- RFC 3411 - An Architecture for Describing Simple Network Management Protocol (SNMP) Management Frameworks
- RFC 3412 - Message Processing and Dispatching for the Simple Network Management Protocol (SNMP)
- RFC 3413 - Simple Network Management Protocol (SNMP) Applications
- RFC 3414 - User-based Security Model (USM) for version 3 of the Simple Network Management Protocol (SNMP)
- RFC 3415 - View-based Access Control Model (VACM) for the Simple Network Management Protocol (SNMP)
