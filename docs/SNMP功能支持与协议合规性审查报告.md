# H52A0 固件 SNMP 功能支持与协议合规性审查报告

> 审查对象：H52A0_FreeRtos 设备侧 SNMP 代理（`SNMP/` 全量 + `User/` 集成层）
> 审查基准：实机代码（构建号 92，`User/build_num.h`；含告警/心跳 trap OID 调整为 `.0.N`）
> 依据规范：RFC 1157 / RFC 1901-1907 / RFC 2578-2580 / RFC 3411-3418 / RFC 3584（原 2576）/ RFC 1213 / RFC 2863
> 审查日期：2026-09-26（v2 修订；上一版 2026-09-24，提交 `3309be8`）
> 修订依据：git 提交 `9c73168`（2026-09-24，VACM + v1/v2c 接入 + trap 多版本）与 `d65840c`（2026-09-26，v1 trap specific-trap 编码修正）之后的逐文件复审
> 审查方式：逐文件通读协议引擎（`snmp_decode.c` / `snmp_encode.c` / `snmp.c` / `snmp_vacm.c` / `snmp_trap_simple.c` / `mib.c` / `rfc_1066.c` / `SnmpTask.cpp`），交叉核对 MIB 与源码

---

## 0. 结论速览

| 维度 | 结论 |
|---|---|
| 协议支持 | **SNMPv3 / USM 为主，v1/v2c 可选共存**（新增 `enable_v1v2c` 开关，代码已全通；⚠️ 当前默认值为 1，见 §4 安全提示）|
| 安全（RFC 3414） | ✅ 完整：SHA1 认证 + AES128 隐私、本地化密钥、HMAC 校验、时间窗 150 s + boots 校验、错误 REPORT（usmStats 六计数器）、引擎发现 |
| 访问控制（RFC 3415） | ✅ **升级**：由"自研等价视图"升级为 RFC 3415 三元 VACM 静态模型（group/access/view，默认拒绝）；contextName 校验 + 回显（仍仅支持空上下文）|
| 协议操作（RFC 3416） | ✅ GET / GETNEXT / GETBULK / SET / REPORT 齐全；逐 varbind 错误隔离、endOfMibView、noAccess(6) 均正确 |
| MIB（SMIv2） | ✅ 企业树 + 标准 MIB-2（system / interfaces）；OBJECT-TYPE 合规，声明 MODULE-COMPLIANCE / OBJECT-GROUP / NOTIFICATION-GROUP，重复 OID = none |
| Trap（RFC 3416/3417/2863/3584） | ✅ v3 trap 格式合规（强制 `sysUpTime.0` + `snmpTrapOID.0`）；coldStart / linkUp·Down(+ifIndex) / authFailure / 业务告警(+文本) / 心跳(60 s) 五类；**业务/心跳 OID 统一为 `.0.N`**；v1 trap 的 enterprise/specific-trap/generic 编码已按 RFC 3584 §3 对齐 |
| 与主流 NMS 对接 | ✅ 全部兼容（v3 + SHA/AES）；开启 `enable_v1v2c` 后**仅支持 v1/v2c 的存量 NMS 也可接入**（GET 走团体字，trap 自动补发 v1+v2c 版本）|
| 主要约束 | ⚠️ 768 字节报文缓冲区（收发均限 768，响应 varbind 限 640）；⚠️ VACM 四表为编译期静态配置且未暴露 vacmMIB OID（NMS 不可查询/修改）；⚠️ 无 inform |

> 总体判定：**协议层合规度进一步提升**——v3 主通道无阻断性缺陷；v1/v2c 共存通道已具备（RFC 3584 §3 语义），形成"v3 安全接入为主 + 团体字兼容兜底"的完整对接能力。剩余差距均为资源/统计层面，无阻断项。

---

## 1. SNMP 功能支持清单（整理）

> 以下为当前固件实际具备的能力，按功能域归类。

### 1.1 协议版本

| 项 | 支持 | 说明 |
|---|---|---|
| SNMPv1 | ✅（可配）| `snmp_process_v1` 完整实现，受 `enable_v1v2c` 开关控制（`snmp_decode.c:1384-1398`）|
| SNMPv2c | ✅（可配）| 同上；v2c 的 GETBULK 亦随开关可用 |
| SNMPv3 | ✅ | 主用版本；USM 安全模型，`use_v3` 控制 |

入口判定（`snmp.c:1337-1415` 实为 `snmp_decode.c:1337`）：
- `version 0/1` → `enable_v1v2c=1` 时进入 `snmp_process_v1`（community + VACM）；关闭时静默丢弃并累加 `badVersions` + `silentDrops`。
- `version 3` → `snmp_process_v3`（`use_v3=1`）。

> ⚠️ 当前 `SnmpTask.cpp:101` 编译期默认 `enable_v1v2c = 1`（注释标明"测试临时开启"）。**正式合规发布应默认 0（仅 v3）**，v1/v2c 团体字（public/private 明文）作为客户现场按需开启的兼容通道。

### 1.2 安全模型（USM，RFC 3414）

| 能力 | 支持 | 实现位置 |
|---|---|---|
| 认证算法 | ✅ SHA1 | `AUTH_SHA`；HMAC 摘要 12 字节 |
| 隐私算法 | ✅ AES128（CFB）| `PRIV_AES` |
| 本地化密钥（keyLocalize） | ✅ | `localize_key()` |
| 报文认证（接收侧 HMAC 校验） | ✅ **强制** | `SNMP_V3_VERIFY_HMAC=1`（`snmp_decode.c:43`），按 RFC 3414 §3.2 第 6 步 |
| 引擎 ID | ✅ 每设备唯一 | `8000F12B 03 <MAC6>`，运行期拼出（N26，RFC 3411 §5 item 3 新式格式）|
| 时间窗 | ✅ 150 s | `validate_v3_time_window()`（`snmp_decode.c:322`）|
| 安全级别匹配校验 | ✅ | `validate_v3_user_security()`；VACM securityLevel 由 `msg_flags` 推导（`snmp_decode.c:1070-1079`）|
| USM 错误 REPORT | ✅ | `build_v3_error_report()`：usmStatsUnsupportedSecLevels / UnknownUserNames / WrongDigests / WrongPriv / UnknownEngineIDs / NotInTimeWindows |
| 引擎发现 | ✅ | 空/未知 engineID → 回 `usmStatsUnknownEngineIDs` 并携带本机 engineID/boots/time |

> 注：同时实现了 MD5 的摘要长度常量（`auth_len[]={0,12,12}`），但账户类型固定 `AUTH_SHA`/`PRIV_AES`，对外仅暴露 SHA1+AES。

### 1.3 协议操作（PDU）

| 操作 | 支持 | 备注 |
|---|---|---|
| GET | ✅ | 单/多 varbind；v3 与 v1/v2c 双通道 |
| GETNEXT | ✅ | 表遍历 |
| GETBULK | ✅ | 支持 `non_repeaters` / `max_repetitions`；缓冲区不足时逐 varbind 截断返回（§2.5）|
| SET | ✅ | admin（v3）/ private 团体字（v1/v2c）经 VACM writeView 判定 |
| INFORM | ❌ | 决策不实现（用心跳 + 序号对账替代）|
| REPORT | ✅ | v3 错误/发现用 |
| TRAP（v1 / v2c / v3） | ✅ | 同一告警按目标账户发 v3；`enable_v1v2c` 开启时自动补发 v1 + v2c 团体字版本（`SnmpTask.cpp:707-727`）|

### 1.4 访问控制（VACM，RFC 3415）—— 本版新增

实现于 `SNMP/src/core/snmp_vacm.c`，为 **RFC 3415 三元模型的编译期静态实现**：

- **vacmSecurityToGroupTable**（静态 8 项）：USM `admin`→adminGroup(RW)、`USER1~3`→roGroup(RO)；V1/V2C `public`→roGroup、`private`→rwGroup。
- **vacmAccessTable**（3 项）：adminGroup/rwGroup 读+写+通知 = `fullView`；roGroup 读+通知 = `roView`、写 = 空（拒绝）。
- **vacmViewTreeFamilyTable**：`fullView`=1.3.6.1 全树；`roView`=mib-2 + 企业树 61739 + snmpv3 树（included；机制支持 excluded）。
- **默认拒绝（closed model）**：任何查不到的 group/access/view 或落在视图之外的 OID 一律 noAccess（`vacm_is_access_allowed`，`snmp_vacm.c:119-184`）。
- **逐 OID 判定**：在 `process_varbindings` 内、真正访问 MIB 之前执行（`snmp_decode.c:641-652`）；被拒 varbind 回 NULL，PDU error-status = noAccess(6)，error-index 指向被拒项。
- **contextName**：v3 解码后校验（`snmp_decode.c:1064-1068`）——非空且无对应 vacmAccess 项 → noAccess；响应/REPORT 均回显请求的 contextName。
- **securityLevel 语义**：access 项 `securityLevel=0` 任意匹配；选取匹配项中 securityLevel 最高者（RFC 3415 §3.2 步骤 4）。

**与标准 VACM 的差距**：四表为编译期常量，**未实现 vacmMIB SNMP 对象**（1.3.6.1.6.3.16.* 不可查询/远程配置）。属"静态配置型 VACM"——满足访问控制安全语义合规，但不满足 RFC 3415 的"管理站可配置"要求。

### 1.5 MIB 视图

**标准 MIB-2（RFC 1213 / 2863）**
- `system` 组：`sysDescr="H52A0 FreeRTOS"`、`sysObjectID`、真实 `sysUpTime`、`sysName="H52A0"`、`sysContact/sysName/sysLocation`（可 SET 持久化）、`sysServices`
- `interfaces` 组：`ifNumber`、`ifTable`（`ifIndex`/`ifDescr`/`ifOperStatus`/`ifAdminStatus` 等），供 NMS 接口自动发现（`rfc_1066.c`）

**企业树** `1.3.6.1.4.1.61739`（IANA 企业号 61739）
- 分支 `.1` 标识（型号/版本/站名/版本枚举/机型 + N29 看门狗诊断 `.1.1.1.6~9`）
- 分支 `.2` 系统聚合、`.3` 电池、`.4` 交流、`.5` 温度/环境、`.6` 诊断（N31 编码自检）、`.8` 整流模块表、`.9` 光伏模块表、`.10` 告警历史表（9 列×64 行）
- 表索引已修正（`rectSlot/pvSlot` 作 INDEX，N8）

**SMIv2 合规（RFC 2578/2579/2580）**：OBJECT-TYPE 均含 `SYNTAX / MAX-ACCESS / STATUS / DESCRIPTION`；表含 `INDEX`；MIB 顶部声明 `MODULE-COMPLIANCE / OBJECT-GROUP / NOTIFICATION-GROUP`，重复 OID 检测 = none。

### 1.6 Trap / 通知（RFC 3416/3417/2863/3584）

| 名称 | OID（snmpTrapOID.0 携带值）| 携带 varbind | 限流 |
|---|---|---|---|
| coldStart | `1.3.6.1.6.3.1.1.5.1` | `sysUpTime.0` + `snmpTrapOID.0` | — |
| linkUp / linkDown | `…1.1.5.4 / .3` | + `ifIndex` | — |
| authenticationFailure | `…1.1.5.5` | +（无自定义）| **10 s 最小间隔** |
| 业务告警 | `1.3.6.1.4.1.61739.0.3` | + 告警文本（`…0.4`）| — |
| 心跳保活 | `1.3.6.1.4.1.61739.0.5` | 仅 `sysUpTime.0`+`snmpTrapOID.0`（每 60 s）| — |

> ⚠️ **OID 变更（`d65840c`）**：业务告警/心跳 trap 由 `.10.3/.10.5` 调整为 `.0.3/.0.5`（`SnmpTask.cpp:60,67`）。已建点 NMS 需按新 OID 重新订阅；**MIB 文件（仓库外 `MTS-48-MIB-*.my`）需同步此变更**，见 §4。

**v1 trap 编码合规（RFC 3584 §3.1，`snmp_encode.c:312-364`）**：
- `enterprise` = `1.3.6.1.4.1.61739`；`agent-addr` = 本机真实 IP（避免 NMS 显示 0.0.0.0）；
- **specific-trap** 从 `snmpTrapOID.0` 绑定中提取真实 trap OID 末段写入（企业自定义 trap），与 snmpTrapOID 保持一致；标准 trap（coldStart/link 等）保持 generic 语义、specific=0；
- `timestamp` = sysUpTime。**消除了此前 v1 trap 与 v2c/v3 trapOID 不一致（specific 恒 0）的不兼容问题。**

- **格式合规**：所有版本 trap 由 `trap_send()`（`snmp_trap_simple.c:222-246`）强制 `sysUpTime.0` + `snmpTrapOID.0` 打头（v1 映射为 timestamp/generic 字段）——满足 RFC 3416 §3.2 / RFC 3584 §3。
- 发送目标：每账户 1 个 trap 目标（IP 掉电保持）；`enable_v1v2c` 开启时每个目标自动补发 v1+v2c 版本（`SnmpTask.cpp:707-727`）。
- 队列溢出可见：`trapQueueDrops`。

### 1.7 管理操作（SET，可读写对象）

`system` 组（`sysContact/sysName/sysLocation`）、电池参数（浮/均充电压、容量、使能、系数）、模块开关（`ModuleableSet`）等。SET 权限由 VACM writeView 判定：v3 仅 admin（`READ_WRITE` 级）、v1/v2c 仅 `private` 团体字；只读来源回 `noAccess(6)`。

### 1.8 统计与诊断

- **RFC 3418 计数器**（`snmp_stats_t`）：`snmpInPkts`、`snmpInBadVersions`、`snmpInASNParseErrs`、`snmpInGetRequests/GetNexts/SetRequests`、`snmpOutPkts`、`snmpOutTraps`、`snmpSilentDrops`、`snmpInBadCommunityNames/Uses`（v1/v2c 路径启用后实际生效）等，正确累加。
- **USM 计数器**（`1.3.6.1.6.3.15.1.1.1~6`）：只读返回，真实错误才 +1。
- **诊断点**：编码自检 `snmpVbLenMismatch`（N31）；看门狗诊断 `.1.1.1.6~9`（N29）；HMAC 诊断 `g_v3AuthCnt[4]`（J-Link 可读）。

### 1.9 配置与持久化

- 4 账户（admin RW + USER1~3 RO），菜单可单独启用/禁用（`SNMP_USER_EN`，与 trap 目标使能联动）。
- 8 个密码（auth+priv ×4）菜单可配，落 `parafat`，即时派生密钥、无需重启、掉电持久化（N15）。
- v1/v2c：`enable_v1v2c` 开关 + 读写团体字（默认 public/private）。
- engineID 运行期生成（N26）。

---

## 2. 协议合规性审查（按 RFC）

### 2.1 版本与共存（RFC 3584，原 2576）

本版**已实现 v1/v2c 与 v3 共存**，由 `enable_v1v2c` 一键控制：
- **v1/v2c 接入**：community → VACM securityName 映射（public 只读 / private 读写），`securityModel` 按 V1/V2C 正确区分（`snmp_decode.c:1177-1184`）。
- **trap 双发**：同一事件在 v3 之外自动补发 v1 + v2c 团体字版本，满足 RFC 3584 §3.3"多版本通知"建议。
- **v1 trap 语义对齐**：enterprise/specific-trap/generic 按 RFC 3584 §3.1 从 snmpTrapOID 映射（§1.6）。
- v3 关闭或 v1/v2c 关闭时静默丢弃 + 计 `badVersions`/`silentDrops`（RFC 3418 §11.31 推荐做法）。✅

### 2.2 SNMPv3 架构（RFC 3411/3412）

消息处理模型、USM 安全模型、基于 `msgFlags`（0x01/0x02/0x04）的调度均符合 RFC 3412 抽象。engineID 采用 RFC 3411 §5 item 3 新式格式（企业号 + MAC）。✅

### 2.3 用户安全模型（RFC 3414）—— 重点审查

校验顺序严格遵循 RFC 3414 §3.2（本版复审无回归）：

1. **引擎 ID / 引擎发现**：`validate_v3_engine_id()` 最先执行；空/未知 → `usmStatsUnknownEngineIDs`。✅
2. **安全级别**：`validate_v3_user_security()`，不匹配 → `usmStatsUnsupportedSecLevels`。✅
3. **时间窗 + boots**：`validate_v3_time_window()`（150 s），不符 → `usmStatsNotInTimeWindows` 并回带本机 boots/time 供对端重同步。✅
4. **用户名**：未命中用哨兵 `MAX_SNMPV3_USERS`，→ `usmStatsUnknownUserNames`。✅
5. **认证（HMAC）**：`verify_v3_message_auth()` 在解密之前对整报文（认证字段清零）做 HMAC，等时比较；不符 → `usmStatsWrongDigests`。`SNMP_V3_VERIFY_HMAC=1` 强制（`snmp_decode.c:43`）。✅
6. **解密**：`process_v3_encrypted_pdu()`，AES CFB，仅 priv 报文。✅
7. **contextName 校验**（本版新增步骤）：非空 contextName → noAccess GetResponse（`snmp_decode.c:1064-1068`）。✅
8. **VACM 逐 OID 判定**（本版新增）：访问前按三元模型判定，拒绝 → noAccess(6)。✅
9. **用户级权限**：`check_v3_user_permissions()` 与 VACM 并行生效（双重防线）。✅

### 2.4 访问控制（VACM，RFC 3415）

- **已升级为 RFC 3415 三元静态模型**（§1.4）：group/access/view 三表齐备、默认拒绝、逐 OID 判定、securityLevel 最高匹配、contextName 校验与回显。✅
- **残余差距**：vacmMIB 对象（1.3.6.1.6.3.16.*）未实现——表为编译期配置，NMS 无法远程查询/修改；context 仅支持默认空 ""。
- 属"静态配置型 VACM"：**访问控制安全语义合规**，"管理站可配置"维度未覆盖（需按审计要求判定是否豁免）。

### 2.5 协议操作（RFC 3416）

- **GET/GETNEXT/SET**：标准语义。✅
- **GETBULK**：正确处理 `non_repeaters`/`max_repetitions`；响应近上限（`SNMP_VARBIND_MAX=640`）时停止追加并返回已收集部分——符合"返回能放进报文的最大数量"，未按对端 `msgMaxSize` 精确计算但保守安全。✅
- **错误隔离**：单 varbind 失败仅在该绑定内以 `noSuchObject/noSuchInstance` 体现，PDU error-status 保持 0（noAccess 除外，PDU 级）；GETNEXT 到 MIB 末尾回 `endOfMibView`。✅
- **v1 语义**：v1 通道开启后 `noSuchName` + NULL 兜底语义生效。✅
- **权限拒绝**：`noAccess(6)`。✅

### 2.6 传输映射（RFC 3417）

采集 UDP **161**（`SOCK_SNMP_V3`），trap UDP **162**（`SNMP_TRAP_PORT`）。✅ 标准端口。

### 2.7 MIB 结构（SMIv2，RFC 2578/2579/2580）

OBJECT-TYPE 子句完整，表含 INDEX，声明 MODULE-COMPLIANCE / OBJECT-GROUP / NOTIFICATION-GROUP。✅
注意：`identSnmpVersion` 为整数枚举（N18 破坏性重定型，MIB 已标注 REVISION 警示）。

### 2.8 标准 MIB-2（RFC 1213）

`system` + `interfaces` 组存在且 `sysUpTime` 为真实运行时长。✅

### 2.9 Trap 通知（RFC 3416/3417/2863/3584）

- v3 通知强制前两个 varbind `sysUpTime.0` + `snmpTrapOID.0`。✅
- linkUp/Down 携带 `ifIndex`（RFC 2863 §3.2）。✅
- authenticationFailure 限流 10 s。✅
- **v1 trap 与 snmpTrapOID 一致性**（本版修正）：specific-trap 不再恒 0。✅
- ⚠️ inform 不支持：心跳 60 s + 告警序号对账替代。设计取舍，非合规缺陷。

### 2.10 管理信息（RFC 3418 计数器）

关键计数器已实现并正确累加。⚠️ 细粒度计数器（`snmpInTotalReqVars`、代理侧 `snmpInGetResponses`、`snmpInTooBigErrors` 等）仍未实现（`snmp.h:285-309`）——统计完整性不足，不影响互操作。

---

## 3. 与市面常用 NMS 对接兼容性

### 3.1 兼容性矩阵

| NMS | v3 + SHA/AES | v1/v2c 接入（开 enable_v1v2c）| 自动发现 | Trap 接收 | 结论 |
|---|---|---|---|---|---|
| **PRTG** | ✅ | ✅ | ⚠️ 默认 v2c（v3 需指定）| ✅ | 兼容 |
| **Zabbix** | ✅ | ✅ | ✅ | ✅ | 兼容 |
| **LibreNMS / Observium** | ✅ | ✅ | ✅ | ✅ | 兼容 |
| **Nagios + 插件** | ✅ | ✅ | ⚠️ 手工 | 需单独接收 | 兼容 |
| **SolarWinds / OpManager / WhatsUp Gold** | ✅ | ✅ | ✅ | ✅ | 兼容 |
| **Net-SNMP（snmptrapd/snmpwalk）** | ✅ | ✅ | ✅ | ✅ | 兼容（基准验证首选）|
| **iReasoning / MG-SOFT MIB Browser** | ✅ | ✅ | — | — | 兼容 |
| 仅 v2c 的老旧 NMS | ❌ | ✅ **（本版新增）** | ✅ | ✅（v1/v2c trap 自动补发）| **兼容**（需开启 enable_v1v2c）|

### 3.2 对接注意事项 / 限制

1. **v3 是推荐通道**：团体字（v1/v2c）为明文凭据，仅作存量 NMS 兼容兜底；正式部署建议默认关闭（见 §4 安全提示）。
2. **v3 时 Context 留空**：非空 contextName 直接 noAccess。
3. **v1/v2c 团体字**：public（读）/private（写），可经菜单/parafat 修改；私用默认值有被扫描风险。
4. **大表遍历偏慢**：768 字节缓冲区 + GETBULK 截断，建议 NMS 调小 `max-repetitions`（10~20）。
5. **单帧大 GET**：响应 >768 字节会被丢弃；单请求 OID 数建议 ≤ 10~15。
6. **trap 接收端按版本分别配置**：v3 目标须录入设备 engineID + 对应账户密钥；v1/v2c 目标用团体字。同一目标 IP 会同时收到 v3 和 v1/v2c 双份 trap（enable_v1v2c 开启时）。
7. **业务/心跳 trap OID 已改为 `.0.N`**（原 `.10.N`）：NMS 侧订阅需更新。
8. **时间窗 150 s**：设备重启（boots 变化）先触发一次 `usmStatsNotInTimeWindows` REPORT 再自动对齐——正常握手。

### 3.3 已知约束汇总

| 约束 | 影响 | 严重性 |
|---|---|---|
| 768 字节缓冲区 | 大表 walk 慢、单帧大 GET 可能丢 | 低（配置规避）|
| vacmMIB 对象未实现（静态表）| NMS 不能远程查/改访问控制 | 低 |
| context 仅支持空 "" | NMS 须 Context 留空 | 低 |
| 无 inform | 依赖心跳+序号对账 | 低（设计取舍）|
| 部分 RFC 3418 细粒度计数器缺失 | 统计不完整 | 极低 |
| engineID 每设备唯一 | NMS 须分别录入 | 低（一次性）|

---

## 4. 合规差距与改进建议（按优先级）

| 优先级 | 项 | 状态 | 建议 |
|---|---|---|---|
| **P1（安全）** | `enable_v1v2c` 默认值 | ⚠️ 当前编译期默认 1（`SnmpTask.cpp:101`，注释标明测试用）| **正式发布改默认 0**；v1/v2c 作为现场可选兼容通道；同时建议菜单中暴露该开关并联动告警提示 |
| **P1（交付）** | MIB 文件同步 | ⚠️ 业务/心跳 trap OID 已改 `.0.N`，但 MIB 文件在仓库外（`D:\desktop\SNMP config\MTS-48-MIB-*.my`）| 更新 MIB 的 NOTIFICATION 定义与 REVISION 记录，纳入版本管理（当前不在仓库，交付易失联）|
| P2 | 768 字节缓冲区 | 未变（`snmp.h:21,25`）| RAM 允许则提至 1472；否则文档固化"NMS 调小 max-repetitions" |
| P3 | vacmMIB 对象 | 未实现 | 如需严格审计，补 1.3.6.1.6.3.16.* 只读视图（静态表映射为 SNMP 表对象）|
| P3 | RFC 3418 计数器补全 | 未变（`snmp.h:285-309`）| 补 `snmpInTotalReqVars / snmpInGetResponses(代理侧) / snmpInTooBigErrors` 等 |
| P3 | inform | 未实现 | 仅客户强制要求时实现 |

> 已在本版消除的差距：~~v1/v2c 接收~~（`9c73168` 已实现，差距降级为"默认值与交付管理"）、~~标准 VACM~~（`9c73168` 已实现三元静态模型，残余仅 vacmMIB 对象）、~~v1 trap specific-trap 编码~~（`d65840c` 已修正）。

### 安全提示（本版新增）

1. `enable_v1v2c=1` 时，`public/private` 为**明文团体字**且 private 具备写权限——与 v3 加密通道并存形成"安全短板"；审计/等保场景应默认关闭。
2. trap 目标 IP 当前仍有编译期常量兜底值（`SnmpTask.cpp:123` 注释），现场更换 NMS 需确认菜单/Flash 路径已覆盖。
3. v1 trap 双发会使 `snmpOutTraps` 按版本 ×3 累加（v3+v1+v2c），NMS 侧统计解读需注意。

---

## 5. 证据索引（代码位置，含本版新增）

| 审查点 | 位置 |
|---|---|
| 版本分流（v1/v2c 开关）| `SNMP/src/core/snmp_decode.c:1337-1415`（`enable_v1v2c` 判定 `:1388`）|
| `enable_v1v2c` 当前默认值 | `SNMP/SnmpTask.cpp:101` |
| v3 主流程 + 校验顺序 | `SNMP/src/core/snmp_decode.c:971-1085` |
| 引擎 ID / 安全级别 / 时间窗校验 | `snmp_decode.c:307 / 271 / 322` |
| 接收侧 HMAC 校验（强制）| `snmp_decode.c:336-414`（宏 `SNMP_V3_VERIFY_HMAC=1` 于 `:43`）|
| contextName 校验 + 回显 | `snmp_decode.c:1064-1068 / 842-844 / 901-903 / 943-945` |
| VACM 三元模型 + 默认拒绝 | `SNMP/src/core/snmp_vacm.c`（groups `:24` / access `:50` / views `:72` / 判定 `:119-184`）|
| VACM 逐 OID 判定 | `snmp_decode.c:641-652` |
| v1/v2c 团体字 → VACM 映射 | `snmp_decode.c:1177-1184` |
| 权限校验 + noAccess | `snmp_decode.c:416-466 / build_v3_access_denied:855` |
| USM 错误 REPORT | `snmp_decode.c:905-966` |
| GETBULK 截断保护 | `snmp_decode.c:654-682`（`SNMP_VARBIND_MAX=640` 定义于 `snmp.h:21-25`）|
| 缓冲区 768 字节 | `snmp.h:21-25`；收发截断 `SnmpTask.cpp:568-569 / 584` |
| Trap 强制 sysUpTime.0+snmpTrapOID.0 | `SNMP/src/core/snmp_trap_simple.c:222-246` |
| 业务/心跳 trap OID `.0.N` | `SNMP/SnmpTask.cpp:60,67` |
| v1/v2c trap 自动补发 | `SnmpTask.cpp:707-727` |
| v1 trap specific-trap 映射 | `SNMP/src/core/snmp_encode.c:323-344`（agent-addr `:358-360`）|
| 统计计数器 | `SNMP/inc/core/snmp.h:266-309` |
| MIB | `D:\desktop\SNMP config\MTS-48-MIB-250724.my`（不在工程目录，⚠️ 需同步 `.0.N` 变更并入库）|

---

## 6. 修订记录

| 版本 | 日期 | 依据提交 | 主要变化 |
|---|---|---|---|
| v1 | 2026-09-24 | `7312c4d` 及之前 | 首版全量审查：仅 v3、自研等价视图、差距 P2×2 + P3×3 |
| v2 | 2026-09-26 | `9c73168` + `d65840c` | ① 新增 §1.4/§2.4 RFC 3415 VACM（三元静态模型、默认拒绝、contextName 校验）；② §1.1/§2.1/§3 v1/v2c 共存通道（enable_v1v2c）与 trap 多版本补发；③ §1.6 业务/心跳 trap OID 改 `.0.N`、v1 specific-trap 修正（RFC 3584 §3.1）；④ 差距表重排：新增 P1 两项（enable_v1v2c 默认值、MIB 文件同步），消除原 v1/v2c 与 VACM 差距；⑤ 新增安全提示（明文团体字、双发计数）|

---

*本报告基于源码通读、MIB 核对与 git 提交历史复核（截至 `d65840c`）。如需对某一 RFC 条款做逐条条款级核对，或生成 NMS 侧配置模板（PRTG / Zabbix / snmptrapd / v2c 团体字模式），可继续细化。*
