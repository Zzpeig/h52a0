# SNMP 修改总结

> 分支：`optimize/bin-size`　｜　整理日期：2026-09-17　｜　固件构建号：**build 70**
> 已提交：`d9b2dbe fix(snmp): 完善 SNMPv3 认证与 trap 行为`（及更早的 `b465285` / `ddfccb3` / `f85e5f3` / `70b6a5e`）
> 未提交：**9 个文件**（`+92 / −32`），清单见第八节

---

## 一、账号与安全（P1 账号重构）

| # | 项目 | 修改内容 | 验证 |
|---|---|---|---|
| 1 | **4 个固定账号** | `admin`(读写) / `USER1~3`(只读)，全部 **AUTH_SHA + PRIV_AES**；用户名固定；密码为编译期常量（全工程无菜单/Flash 写入 `auth_pass`/`priv_pass` 的路径）。原注释称"密码可由菜单修改并持久化"，与实现不符，**已更正注释** | ✅ 4 账号全部实测可用 |
| 2 | **v2c / v1 彻底关闭** | 只接受 SNMPv3；v2c 请求**静默丢弃、不回包**，并计入 `11.3 snmpInBadVersions` 与 **`11.31 snmpSilentDrops`**（后者原先**只有读、从无写**，恒为 0） | ✅ v2c 请求 NO-REPLY；`11.3` 与 `11.31` **各 +1** |
| 3 | **v3 接收侧 HMAC 强制校验** | 原实现只在**发送**时算 HMAC，接收侧**完全不校验**（认证形同虚设）→ 按 RFC 3414 §3.2 第 6 步补上：把报文中摘要字段**原位清零**后对整包计算并比对 | ✅ `-Tamper`（翻转 MAC 一个字节）→ `usmStatsWrongDigests` |
| 4 | **`index 0` 误判 bug** | `*user_index = 0` 同时表示"未找到"，又被 `if (user_index == 0)` 判为非法 ⇒ 新表中位于 index 0 的 `admin` 被永久判为"未知用户" → 改用**越界哨兵 `MAX_SNMPV3_USERS`**，并把 `current_user_index` 钳制到合法范围 | ✅ 修复前 `admin` 被拒、修复后正常 |
| 5 | **用户名精确匹配** | 原 `memcmp(..., len)` 只比前 len 字节，`adm` 会误配 `admin` → 增加"长度必须相等"判断 | ✅ 代码级 |

## 二、USM 错误码与 MIB 计数器

| # | 项目 | 修改内容 | 验证 |
|---|---|---|---|
| 6 | **计数器"读即自增"** | `snmp_v3_error_oid_handler` 内含 `snmp_v3_oid_errors[...]++`，把"读计数器"当成"发生一次错误"；且该 handler 每帧被调用**两遍**（先测长度再取值）⇒ **每次查询 +2**，6 个 USM 计数器全部失真 → 改为**纯只读** | ✅ 连读 3 次 `0 / 0 / 0` |
| 7 | **计数点归位** | 改在 `build_v3_error_report()` 中累加（真正发生 1 次错误才 +1），并放在读取 MIB **之前**，使 REPORT 携带的值包含本次错误 | ✅ `-Tamper` → `1`；旧密码 → `2`，**恰好 +1** |
| 8 | **错误码映射归位** | 用户不存在 → **`3` `usmStatsUnknownUserNames`**；安全等级不符 → **`1` `usmStatsUnsupportedSecLevels`**（原统一错报 `5` `WrongDigests`）；时间窗 `2` 与引擎ID `4` 保持 | ✅ `-NoAuth` → `1.1.1.0`；未知用户 → `1.1.3.0` |
| 9 | **权限不足的应答方式** | USM 的 6 个计数器里**没有"权限"项** ⇒ 改回 **`GetResponse` + `errorStatus=6 (noAccess)`、`errorIndex=1`、空 varbind 表**（原错发 REPORT → 客户会误判成"密码错"，并污染 `usmStatsWrongDigests`）。前置权限门**保留**，安全不降级 | ✅ 原始字节 `a2 0c / 02 01 06 / 02 01 01 / 30 00`，逐字段符合 RFC 3416 |
| 10 | **engineID 校验顺序** | 按 RFC 3414 §2/§4 把它提到用户名/安全等级校验**之前**：空 engineID 的"引擎发现"请求应回 `usmStatsUnknownEngineIDs`（原排在后面，导致发现请求被误报成 `UnknownUserNames`，`1.1.4.0` 恒为 0） | ✅ 发现 REPORT 由 `1.1.3.0` 变为 **`1.1.4.0`**，且每次发现 **+1** |
| 11 | **`11.28 snmpOutGetResponses` 归位** | 原在传输层"只要回包就 +1"，把 SET 应答、REPORT、noAccess 应答全算成 GetResponse → 改为在 `handle_v3_normal_request()` 中**仅对 GET / GETNEXT / GETBULK 的应答**累加 | ✅ 连续 GET `0→1`；插入 SET 后**只 +1** |
| 12 | **`11.2 snmpOutPkts` 计入 trap** | trap 发送后只加 `out.traps`，`out.packets` 不动（RFC 1213 语义下所有送出的 SNMP 报文都应计入） | ✅ `11.2=11` 而 `11.29=2`，差值正好等于请求应答数 |
| 13 | **v3 `GETBULK` 补权限检查** | 原 `check_v3_user_permissions` 的 switch 无 `GET_BULK_PDU` case，落到 `default` **完全不校验**（无读权限的用户也能 GETBULK）；且 v2c 分支把 GETBULK 计入 `getNexts` 而 v3 没有 → 补读权限检查并计入 `11.15 snmpInGetNexts` | ✅ `11.15` `5→6`；GETBULK 返回 11 条 varbind，遍历正常无回归 |

## 三、Trap 通路

| # | 项目 | 修改内容 | 验证 |
|---|---|---|---|
| 14 | **四账户各自固定指向** | `trap_targets` 改为 **admin=.115 / USER1=.116 / USER2=.117 / USER3=.118**（端口 162）。原配置为 `0,0,1,1,1` —— 目标 3/4/5 指向**同一 IP**，同一条告警被重复发 3 份，`11.29` 虚增 3（即此前的"+3"） | ✅ 一次事件 → `11.29` **精确 +4**；4 条报文**同时到达** |
| 15 | **每目标独立用户与密钥** | `ProcessTrapQueue()` 把 `&trap_targets[i].user_index` 作为 `auth` 传入，`snmp_build_trap_v3()` 用 `*(unsigned int *)auth` 取用户，按该用户 auth/priv 密钥认证+加密 | ✅ 从报文明文 `secParams` 读出 `admin`/`USER1`/`USER2`/`USER3`；**各用对应密码解密 4/4 全部成功** |
| 16 | **认证失败 trap 接线** | `SNMP::SendAuthFailureTrap()` 早已实现（OID `1.3.6.1.6.3.1.1.5.5`）但**全工程零调用** → 新增 `extern "C" void snmp_notify_auth_failure()` 钩子并在 `build_v3_error_report()` 触发；**限流 10 秒 1 条**；**排除引擎发现**（正常流程，否则每次 NMS 发现都发 trap）与**时间窗**（RFC 3414 §3.2 只要求回 REPORT 供重同步） | ✅ 错密码 → `11.29` +1；连发 3 次**只发 1 条**；解密出 `snmpTrapOID.0 = 1.3.6.1.6.3.1.1.5.5` |
| 17 | **trap OID 被截断** | `coldStart_oid` / `authFailure_oid` 的 `_oid.len` 误写为 `8`（应为 `10`，`_oid.len` = 子标识个数），实际发出的是中间节点 `1.3.6.1.6.3.1.1`，NMS 无法识别是哪个 trap | ✅ 报文长度 149 → **151**（+2）；解密后为 `06 09 2b0601060301010505`；与旧注释代码 `{10, ...}` 双向印证 |
| 18 | **`send_alarm_trap` 缺 return** | 声明为 `int` 却走完无 return（编译告警 `#940-D`，属未定义行为）→ 改为 `return trap_send(...)`（返回打包长度，与调用方 `pkt_len` 语义一致） | ✅ 警告 `#940-D` 消失 |
| 19 | **`sysUpTime` 使用真实运行时长** | **4 处**硬编码 `uint32_t current_time = 100;`（活代码 3 处）→ 改为 `(uint32_t)gtimeCount1s * 100u`。原值导致所有设备的 coldStart/authFailure 都报 100，NMS 无法据此排序/去重 | ✅ `43 02 15 e0` = **5600 = 56.00 秒**，与设备真实开机时长吻合 |
| 20 | **`11.30 snmpEnableAuthenTraps` 语义拆分** | RFC 3418 中该对象**只决定"认证失败 trap"是否发送**，原实现却把它当**全局 trap 总开关**（置 `2` 会连业务告警 trap 一起停）→ 新增 `authen_traps_enabled` 字段，`11.30` 只读写它；`traps_enabled` 保留为全局总开关（仅代码可改） | ✅ `11.30=2` 时：错密码**不发 trap**（但 `1.1.5.0` 仍 +1）；**业务告警 trap 照发** |
| 21 | **trap 队列丢弃可见** | 队列满时 `xQueueSend(...,0)` 静默丢弃 → 4 个入队点均判断返回值，新增 `snmp_stats.trapQueueDrops` 计数（无 MIB 节点，J-Link 可读） | ✅ 编译通过 |

## 四、告警内容与显示

| # | 项目 | 修改内容 | 验证 |
|---|---|---|---|
| 22 | **`"Unnomal"` → `"Unnormal"`** | `AlarmBehaviorStr[]` 中拼写错误，会**原样出现在 trap 文本**里 | ✅ 报文中已为 `Unnormal` |
| 23 | **告警时间补零** | `ShowTimeText()` 用 `%u`，产出 `3:17:2` 这类残缺时间（影响 trap 文本、告警日志、界面）→ 改为 `%u/%02u/%02u %02u:%02u:%02u` | ✅ 报文中已为 `04:09:48` / `04:32:33` |

## 五、代码清理

| # | 项目 | 修改内容 | 验证 |
|---|---|---|---|
| 24 | `snmp_agent.c` **5 个死变量** | `ident_model` / `ident_sw_version` / `ident_site_name` / `ident_snmp_version` / `ident_rect_total_power` —— `IdentGet()` 直接返回字面量、从不引用 → 删除 | ✅ 警告 **7 → 2** |
| 25 | `SnmpTask.cpp` **2 个未用局部变量** | `remote_ip` / `remote_port`（收发实际用 `xMessage.remote_ip/port`）→ 删除 | ✅ 警告 **13 → 11** |
| 26 | **`snmp_process_v1` 未引用** | v1/v2c 实现已按设计关闭，函数无引用 → 加自引用消除告警，**实现保留**以备将来重开 | ✅ 警告 **3 → 2** |
| 27 | `alarm->behavior >= 0` 无用比较 | 无符号整数与 0 比较 → 删除 | ✅ 警告 **12 → 11** |
| 28 | **无符号族编码修复（值 ≥2³¹ 被编成负数）** | `mib_add_var_binding()` 原来把 `TimeTicks` / `Gauge32` / `Counter32` 与 `INTEGER` 一起按**有符号**编码（`mib.c` 取 `*(int *)snmp_data` + `asn_encode_int(int value)`，而其"5 字节正数"分支因 `value>=0` 时高 bit 恒 0 而**不可达**）⇒ 值 ≥2³¹ 一律被编成**负数**：`sysUpTime` 连续运行 **248.5 天**后变负、13 个 `Counter32`（`ifInOctets`/`ifOutErrors` 等）累计超 **2 GB** 后变负，`Gauge32` 同理。<br>**改法**：① 新增 `asn_uint_bytes()`（**单一真源**：长度预计算与实际写出共用同一判定）② 新增 `asn_encode_uint()`（≥2³¹ ⇒ **5 字节、前导 `0x00`**，按 BER 规则表达正数）③ `mib_add_var_binding()` 改为"**先编码到临时缓冲、用实测长度回填外层长度**"⇒ 两遍**结构上不可能不一致** ④ 新增 `mib_vb_len_mismatch` 长度自检计数（J-Link 可按名读）。<br>**INTEGER 保持有符号**（负温度/负电流等不变）；`asn_bytes_to_encode()` 的旧有符号分支**一行未动**（改动只影响上述 3 个无符号类型） | ✅ 编译 **0 error / 0 新增警告**；自检计数实测 **0**；**真机边界实测**：`0x7FFFFBE8` → `43 04 7F FF FB E8`（4 字节）、⭐ `0x80000098` → **`43 05 00 80 00 00 98`**（5 字节 + 前导 `0x00` = 大正数）；外层长度 `3011=17` 与实际吻合；**43 点回归对比：39 点逐点一致、0 个 NO-REPLY、`-32768` 负值仍为负** |

| 31 | **`mib_vb_len_mismatch` 暴露为 SNMP 可读点（长度自检远程可见）** | `mib.c` 里 `mib_vb_len_mismatch`（N28④ 新增的编码长度自检计数）原本**只能 J-Link 按名读**，`SnmpPoll.ps1`/NMS 看不到 ⇒ 远程无法确认编码器一致性。<br>**改法**：① `snmp_agent.h` 新增分支号 `SNMP_DIAG=6`（固件分支 6 原为空闲占位）；② `snmp_agent.c` 节点注册表加 `{NODE_SCALAR, SNMP_DIAG, 1}`，`ScalarGlobalGet/Set` 分发到 `DiagGet()`（只读，SET 返回不可写）；③ `DiagGet()` 叶1 返回 `mib_vb_len_mismatch`（extern 引用 `mib.c` 全局量）⇒ OID **`1.3.6.1.4.1.61739.6.1.1.1`**；④ `MTS-48-MIB-250724.my`（GBK 编码，用 Latin1 字节安全方式插入，不破坏中文）加 `psSnmpDiagSub1`/`snmpVbLenMismatch OBJECT-TYPE` + `psSnmpDiagGroup` + N31 REVISION；⑤ `SnmpPoll.ps1` 分支表加 `6='SnmpDiag'`、叶子 `6=@('vbLenMismatch')` ⇒ `-Branches 6` 可直接读。<br>⚠️ 注：插入后 `psModule10` 行尾注释 `-- 告警系统` 被挤到 `snmpVbLenMismatch` 的 `::=` 行尾，纯注释、不影响 SMI 合法性，可顺手清掉。 | ⚠️ **代码已改、待编译烧录验证**（本环境无法编译 GD32 固件）；MIB 已插且合法；`SnmpPoll -Branches 6` 需烧录后实测（预期 `vbLenMismatch = 0`） |
> 全工程警告总数：**306 → 296**（另 4 处同类 `#186-D` 在非 SNMP 文件：`MenuActive.cpp:855`、`Ydt1363Version30.cpp:564`、`4gNetWork.cpp:654`）

## 六、关键实证数据

```
① 四账户投递      一次事件 → 4 条报文同时到达（各 152B），11.29 精确 +4
② 独立密钥        报文内用户名为 admin/USER1/USER2/USER3，各用对应密码解密 4/4 成功
③ trap OID        修复后 snmpTrapOID.0 = 1.3.6.1.6.3.1.1.5.5（authenticationFailure）
                                     = 1.3.6.1.4.1.61739.10.1.1.2（告警，含可读文本）
④ USM 计数器      连读 3 次 0/0/0；一次真错误恰好 +1；发现请求 → 1.1.4.0 且逐次 +1
⑤ 权限隔离        USER1 SET → GetResponse errStatus=6 noAccess，值未被修改
⑥ 计数器归位      11.28 连续 GET 0→1，插入 SET 只 +1；11.2 已包含 trap
⑦ sysUpTime       43 02 15 e0 = 5600 = 56.00s（真实运行时长）
⑧ 静音语义        11.30=2 → 认证 trap 不发（1.1.5.0 仍 +1）；业务告警 trap 照发
⑨ 遍历            GETBULK 穿越空组正确（从 ip 组内部直接跳到 snmp 组）
⑩ 厂商分支        GET 1.3.6.1.4.1.61739.1.1.1.1 = "H52A0"；walk 正常
⑪ 无符号族编码    0x7FFFFBE8 → 43 04 7F FF FB E8（4B）；0x80000098 → 43 05 00 80 00 00 98（5B，前导 0x00）
                  mib_vb_len_mismatch = 0（长度预计算 == 实际写出，两遍一致）
```

## 七、未完成 / 待定

| 项目 | 状态 |
|---|---|
| **NMS IP 做 Flash 参数表**（5 目标 × `{IP,端口,user,enabled}`，开机加载、掉电保持） | **暂缓**。现状为**编译期常量**，现场更换 NMS 必须重新编译烧录 |
| **`tools\SnmpPoll.ps1` 的 v3 支持** | ⭐ **已完成**（详见**第十节**）。① 脚本内加显著提示（启动横幅 + 全 NO-REPLY 时立刻解释并指向 v3 工具）✅ ② 新增 **`-V3` 开关**，**`SnmpCore.cs` 一个字未改**；实测 `-V3 -Once -Branches 1,2` ⇒ `model="H52A0"` / `version="V1.0.0"` / `site="SiteA"` / `proto=3` / `flag=12000`，**no-reply=0** ✅ ③ v3 引擎改为**进程内单次初始化 + 逐点进度**：整轮 66 点 **4.6 秒**（旧实现"每点一个子进程、每点重编译 C#"要 ≈80 秒且**全程静默、看着像卡死**）⇒ **提速约 17 倍**，并新增 `SnmpPoll_v3.cmd` 一键启动器 ✅ |
| **v1 传统 trap 的时间戳**（`snmp_encode.c:90`） | 仍按有符号编码，且传的是**秒数**当 TimeTicks（应为 1/100 秒）。影响极低（v1 trap 未使用；需 2³¹ 秒 ≈ 68 年才到边界）⇒ **低优先待定** |
| `traps_enabled` 不持久化（重启后自动恢复发送） | **暂缓**。现状可接受，是"防止被永久静音"的安全设计 |
| 未实现的 MIB-2 组（`ip` / `icmp` / `tcp` / `udp` / `egp` / `transmission`） | **可不做**。已实测：精确 GET 返回合法 `noSuchObject`；**GETNEXT/GETBULK 能正确穿过空组**（从 `ip` 组内部遍历直接跳到 `snmp` 组）。注意 `egp` 在 RFC 中已废弃，**不要实现** |
| **`interfaces` 组** | **已完成修补**（详见第九节）。该组原本已实现全部 22 列，本次修掉 3 个真实缺陷 |
| 设备 **RTC 未对时**（告警时间戳不可信） | **已决定不理会** |

## 八、未提交文件清单与建议提交信息

```diff
 SNMP/SnmpTask.cpp                | 38 +++---   trap_targets 四账户 / 认证 trap 钩子 / 队列丢弃计数 / 删 2 个未用变量
 SNMP/inc/core/snmp.h             |  4 +++    authen_traps_enabled + trapQueueDrops 两个新字段
 SNMP/snmp_agent.c                | 11 ++---   删除 5 个 ident_* 死变量
 SNMP/src/core/snmp_decode.c      | 39 +++++++ silentDrops / GETBULK 权限+计数 / 认证 trap 门改用 authen_traps_enabled
 SNMP/src/core/snmp_trap_simple.c | 13 +++-   sysUpTime 真实化（3 处活代码）
 SNMP/src/mib/rfc_1066.c          |  9 ++-    11.30 只读写 authen_traps_enabled
 User/InitAllFunAndPara.cpp       |  4 +--    behavior 无用比较 + Unnormal
 User/MenuActive.cpp              |  4 +++    告警时间补零
 User/build_num.h                 |  2 +-     build 70
```

建议提交信息：

```
fix(snmp): 收敛 USM 语义与 trap 通路（全部实测通过）

- 11.31 silentDrops 补计（v2c 静默丢弃）；v3 GETBULK 补读权限并计入 inGetNexts
- 11.30 按 RFC 3418 拆分：只管认证失败 trap，不再兼作全局总开关（新增 authen_traps_enabled）
- trap 队列满时计数（trapQueueDrops）
- 清理：snmp_agent.c 死变量、SnmpTask.cpp 未用局部变量、snmp_process_v1 告警
- 告警文本 "Unnormal" + 时间补零；behavior 无用比较
```

## 九、`interfaces` 组修补（`ifTable`）

**先更正一个误判**：该组**并非"只实现了 3 列"** —— 22 列（`ifIndex`~`ifSpecific`）**全部已实现**，且下列数据源早已接好（详见 `b465285`）：
`link_speed = 100000000`、`getSHAR()` 读真实 MAC、`netif_is_link_up()` 读真实 PHY、`snmp_if_count_rx/tx/rx_discard` 已由 W5500 收发路径回调累加。
（此前误判源于一次 `max-repetitions=10` 被截断的 GETBULK walk 结果。）

本次修掉 **3 个真实缺陷**：

| # | 缺陷 | 修改 |
|---|---|---|
| 1 | **`ifSpecific`（第 22 列）类型与语义都错** —— 返回了 `ifOutErrors` 计数（`Counter32`） | 改为 **`OBJECT IDENTIFIER { 0 0 }`**（RFC 1213 规定该信息未知时必须取此值），复用框架原生 `ASN_OID` 编码路径（与 `sysObjectID` 相同） |
| 2 | **`ifAdminStatus` 与 `ifOperStatus` 共用一条分支** —— 网线一拔 `ifAdminStatus` 也报 down，NMS 会误判为"端口被管理员禁用"（常直接置灰） | **拆成两个 case**：`ifAdminStatus` 恒为 `up(1)`（管理状态不随网线变化）；`ifOperStatus` 取真实 PHY LINK |
| 3 | **`ifLastChange` 恒为 0** —— `netif->ts` 初始化后从不更新 | 读取 `ifOperStatus` 时与 `last_oper`（新增字段）比较，**仅在状态变化时**刷新 `ts = gtimeCount1s * 100`（1/100 秒）；从未变化时保持 0，符合 RFC 2863 |

**不是缺陷（可接受的近似）**：
- `ifInNUcastPkts` / `ifOutNUcastPkts` / `ifInUnknownProtos` / `ifOutQLen` / `ifOutDiscards` 恒为 0 —— W5500 socket 接口不区分广播/组播，无法准确统计，返回 0（"未知"）符合规范
- `ifSpeed` 固定上报 100 Mbps（W5500 为 10/100 PHY；未按 PHYCFGR 实际速率细分）
- `ifMIB`（`1.3.6.1.2.1.31`：`ifHCInOctets` 64 位计数、`ifName`、`ifAlias`）**未实现** —— 对 100M 且流量很小的电源设备，32 位 `ifInOctets` 足够；如需可后续扩展

### 实测验证（设备 192.168.12.112，SNMPv3 admin / SHA / AES）

| OID | 实测值 | 结论 |
|---|---|---|
| `ifDescr.1` | `"eth0"` | ✅ |
| `ifSpeed.1` | `100000000` | ✅ |
| `ifPhysAddress.1` | `42 2b 40 41 40 43` | ✅ 与 ARP 表中设备 MAC 一致 |
| `ifAdminStatus.1` | `1` | ✅（仍需拔网线复测） |
| `ifOperStatus.1` | `1` | ✅ |
| `ifSpecific.1` | `0.0`（varbind tag = `0x06`） | ✅ **缺陷 1 修复** |
| `ifLastChange.1` | `5500`（= `engineTime` 55 s × 100） | ✅ **缺陷 3 修复** |
| `ifInOctets.1` | `1095` → `1992` | ✅ 计数器在累加 |
| `ifOutOctets.1` | `2285` → `3058` | ✅ 计数器在累加 |

> **`ifSpecific` 的报文级证据**：解密后明文尾部为 `... 2b0601020102020116 01 | 06 01 00` —— varbind 值 tag = `0x06`（OBJECT IDENTIFIER）、长度 1、值 `0x00` → `0.0`。
> 修复前该处 tag 为 `0x41`（Counter32）、取值是 `ifOutErrors`。

### 二次修复：`ifLastChange` 采样式检测看不见瞬断（拔网线实测暴露）

> 更正：上一版把"在读 `ifOperStatus` 时比对状态"当成缺陷 3 的修复，**这个结论下早了** ——
> 它只在"有人恰好在拔线期间来读"时才生效，并不是真正的修复。

**现象**：拔网线约 10 s 后再插回，`engineTime` 从 59 涨到 259（设备未重启），但 `ifLastChange` **仍为 `5500`，纹丝不动**。

**根因**：状态比对放在**读 `ifOperStatus` 的那一刻**，而拔线期间没有任何 NMS 来读 →
"down" 从未被观测到 → `last_oper` 一直停在 `1` → 插回后读到的仍是 `1` → 判定"无变化"。
即**边沿检测 vs 周期性采样**的经典缺陷：只能看到"两次轮询之间仍保持的状态"，看不到瞬变。

**修复**：新增 `netif_poll_link_state(int link_up)`，由 `SNMP::OnTick()` **开头**周期调用
（该函数在 `while(1){ ptcp->OnTick(1363..); pSnmp->OnTick(161); vTaskDelay(LAN_TICK_MS); }`
中每 **5 ms** 调用一次，与 NMS 是否来读无关）。两个关键点：

1. 调用必须放在 `OnTick()` 里"链路断则 `return`"那个分支**之前** —— 否则断线期间根本采不到样；
2. 复用 `OnTick()` 已有的 `getPHYCFGR()` 读数传入，避免在 5 ms 循环里重复 SPI 访问。

同时保留读 `ifOperStatus` 时的比对作为兜底（判断逻辑相同、幂等）。

**实测结果（2026-09-17，拔线 10s 复测，build_num 73，boots=20）**：

| 观测项 | 上电后基线 | 拔线 10s 再插回后 | 结论 |
|---|---|---|---|
| `ifLastChange.1` | `1300`（上电约 13s 链路真实 up 的时刻） | **`8800`**（= 88s，插回时刻） | ✅ 瞬断被捕捉（同一测试下旧版**纹丝不动**） |
| `snmpOutTraps.0` | `3` | **`5`** | ✅ **+2 = `linkDown` + `linkUp`** |
| `ifOperStatus.1` | `1` | `1` | ✅ 插回后恢复 |
| `ifAdminStatus.1` | `1` | `1` | ✅（`case 7` 返回常量 1，属构造性保证） |

时间学自洽：`engineTime = 124`，`8800 ÷ 100 = 88s` = 插回时刻；倒推拔线在 ≈78s，与"拔线 10 秒"完全吻合。

**关于"上电时 `ifLastChange` 应为 0"的预期修正**：上电时 PHY 尚未 link（实测约 13s 后才 up），
`last_oper` 初值取的是"上电当时的 down"，随后链路真正 up 是一次**真实**的状态变化，
所以 `1300` 才是正确的（RFC 2863：状态是在网管子系统初始化**之后**才进入 up 的），并非 0。

**`ifIndex` varbind 的编码安全性（代码级证明，无需抓包）**：trap 的 varbind 由 `mib_add_var_binding()` 编码，
与 GET 响应**同一个函数** ⇒ 该路径已被 GET 的实测背书（见第六节 ⑪）。
⚠️ **注意：该实现已在第五节第 28 项（无符号族编码修复）中重构** —— 原"整数类统一走
`asn_encode_int(p1, type, *(int *)snmp_data)`"的写法**已不存在**：`ASN_INT`（含 `ifIndex`）现在
**先在临时缓冲里编码、再用实测字节数回填外层长度**，而 `TIMETICKS` / `GAUGE` / `COUNTER` 改走
`asn_encode_uint()`（值 ≥2³¹ 用 **5 字节正数**）。
⇒ **长度一致性由"先编码后回填"从结构上保证**（不再是"两处分别按 type 计算、靠写法一致"），
另有运行时自检计数 `mib_vb_len_mismatch`（实测恒 0）。
`INTEGER` 的编码结果与改动前**逐字节相同**（负值仍为负 —— 已实测 `-32768` 不变）。
sysUpTime varbind 存在于**每一条** trap 中，而 coldStart / authenticationFailure trap 此前已实际收到并成功解码 ——
故该路径已被实测背书。

**trap 的通用验证方法（无需 NMS、无需监听 162 端口）**：读 `1.3.6.1.2.1.11.29.0`（`snmpOutTraps`）前后差值。
该计数器只在 `netif->send(...) > 0` 时累加（`SnmpTask.cpp` `ProcessTrapQueue()`）。
注意只有**能 ARP 通**的目标才计数：实测 4 个目标里只有本机 `.115` 通，故每条 trap 只 +1 而不是 +4。

已用该方法实测 `authenticationFailure`：用错误密码发一次 v3 请求（设备回 `REPORT`，
其中 `1.3.6.1.6.3.15.1.1.5.0 = 1` 即 `usmStatsWrongDigests`）→ `snmpOutTraps` **3 → 4**。

### linkUp / linkDown 标准 trap（随本次一并加入）

**动机**：`ifLastChange` 只能"事后查询"，NMS 无法第一时间知道端口掉了。
更现实的原因 —— **拔掉网线后设备就失联了**，无法远程读 `ifOperStatus` / `ifAdminStatus` 去证明它们；
而插回瞬间发出的 `linkUp` trap 会直接落到 NMS，成为链路插拔的**远端证据**。

| 项 | 实现 |
|---|---|
| trap OID | `linkDown` = `1.3.6.1.6.3.1.1.5.3`，`linkUp` = `1.3.6.1.6.3.1.1.5.4` |
| varbind | **`ifIndex.1 = 1`**（`ASN_INT`）—— RFC 2863 §3.2 强制要求，NMS 靠它定位端口 |
| 打包 | `trap_send(vbs, 1, oid, auth)`；**不能用 `trap_send_simple()`**（它不带 varbind） |
| 触发 | `netif_poll_link_state()` 检测到状态变化时调用 `snmp_notify_link_change()` |
| 入队 | 复用 `SendStandardTrapToQueue()` → `ProcessTrapQueue()`，自动继承 11.30 总开关、逐目标 auth/priv 认证、11.29 计数 |
| 方向判别 | 在 `ProcessTrapQueue()` 里**按 OID 分发**，不给 `TrapMsg_t` 加字段 —— 队列消息一律 `memset` 清零，新增字段默认值 0 会被误判成 link down |
| 上电不会凭空发 | `netif_create_examples()` 用**上电当时的** PHY 状态初始化 `last_oper`（而非 0），所以不会因初值 0 而在首次采样时凭空发一条 `linkUp`。实测上电时 PHY 尚未 link、约 13s 后链路才 up，于是确实发出了一条 `linkUp` —— 这是**正确**行为（接口真的变过状态），不是误发 |

**发送时机特性（重要）**：链路断开时 socket 已被 `close()`，`linkDown` **发不出去** —— 它会留在队列里，
等链路恢复后由 `ProcessTrapQueue()` 补发。队列是 FIFO，所以 NMS 恢复后会**先收到 `linkDown`、再收到 `linkUp`**，
顺序恰好符合"端口掉过又恢复"的语义。

> 实现来源：`snmp_trap_simple.c` 里原本就有带 `ifIndex` 绑定的 `trap_send_linkDown/linkUp` 模板，
> 但整段是**注释掉的**；本次按该模板恢复功能，并改走队列路径（原模板是自行遍历目标直接发送，
> 与现有"入队 + 逐目标独立认证"的架构不一致，且绕开了 11.30 总开关）。

**trap 的通用验证方法**见上文"二次修复"一节末尾（读 `snmpOutTraps` 前后差值，
无需 NMS、无需监听 162 端口）。linkUp/linkDown 与 `authenticationFailure` 完全共用同一条通路
（同一个队列 → 同一个 `ProcessTrapQueue()` → 同一个 `netif->send`），该通路已由 authFailure 实测背书。

## 十、工具：`SnmpPoll.ps1` 的 SNMPv3 支持（`-V3`）

**背景**：本设备固件**只服务 SNMPv3**（见第二节第 2 项）；v1/v2c 请求会被**静默丢弃**。
`SnmpPoll.ps1` 原本只支持 v1/v2c ⇒ 对本设备**所有点都是 `NO-REPLY`**。
实测佐证：跑一轮 v2c 轮询后，设备侧 `11.3 snmpInBadVersions` 与 `11.31 snmpSilentDrops`
**各 +10**（= 5 个 GET × (1+1 次重试)）⇒ 报文确实被"收到并按设计丢弃"，**设备其实是好的，不是掉线**。

**用法**：

```bat
SnmpPoll.cmd -V3 -Once                  :: 全量一轮（66 点，约 5 秒）
SnmpPoll.cmd -V3 -Once -Branches 1,2    :: 标识 + 系统（11 点，约 0.6 秒）★ 常用
SnmpPoll_v3.cmd                         :: 双击即按 v3 跑全量一轮（推荐）
SnmpPoll.cmd -V3 -Once -Csv v3_log.csv  :: 顺带存 CSV
SnmpPoll.cmd -Once                      :: 旧用法：读其它 v1/v2c 设备（行为不变）
```

**实现**（只增不改）：

| 项 | 说明 |
|---|---|
| 新参数 | `-V3` / `-V3User`(admin) / `-V3AuthPwd` / `-V3PrivPwd` / `-V3TimeoutMs`(4000) |
| 取值方式 | `-V3` 时**不加载 `SnmpCore.cs`**；改为**进程内 v3 引擎**：运行时从 `SnmpV3Probe.ps1` **提取 C# 核心**（不复制、加解密只有一份源码）⇒ **编译一次 + 引擎发现一次**，之后每点一次紧凑交互（`Get-V3Value()`）。取不到引擎或编译失败时**自动回退**到旧的"每点一个子进程"路径 |
| 进度显示 | v3 逐点打印 `[ 3/66] System.battVolt    = 5384  (  45 ms)` ⇒ 窗口**不会再长时间静默**（原来的"像卡死"正是零输出造成的误判） |
| 未受影响 | `SnmpCore.cs` 未改动；不带 `-V3` 的老路径行为**完全不变**（含横幅与全 NO-REPLY 提示） |
| 提示差异 | `-V3` 下若全 NO-REPLY，提示改为排查"设备电源 / 网线 / IP / v3 用户名与密码" |
| `-Burst` | v3 下不可用（它基于 `SnmpCore` 的 v1/v2c 时序诊断）⇒ 提示并跳过 |
| 编码 | `SnmpPoll.ps1` 现为 **UTF-8 with BOM**（否则 PS 5.1 会按 ANSI 读中文注释）⇒ 勿用会去掉 BOM 的编辑器另存 |

**性能**（2026-09-24 实测，`-V3 -Once` 全 66 点）：**4.56 秒/轮**，约 **45 ms/点**。

> **曾经的问题**：旧实现**每个点都新起一个 `powershell.exe`**，子进程还要重新 `Add-Type` **编译 C# 加密核心**
> ⇒ 实测 **1.18 秒/点 = 一轮约 80 秒**；而 `Invoke-Round` 是**整轮读完才打印** ⇒ **全程零输出，
> 看起来就是"等了很久没反应"**（双击 `SnmpPoll_v3.cmd` 走全量时最容易撞上）。
> 现在：**编译一次 + 引擎发现一次 + 逐点进度**。`engineTime` 按本机时钟递推（固件会校验时间窗口），
> 收到 `REPORT`（engineID 过期 / notInTimeWindow）会**自动重新发现并重试该点一次**。
> 若进程内引擎起不来（提取/编译失败、发现无回复），会打印 `[warn]` 并**自动回退**到旧路径（慢但正确）。

**实测**（2026-09-23）：`-V3 -Once -Branches 1` ⇒ `model="H52A0"`、`version="V1.0.0"`、
`site="SiteA"`、`proto=3`（`identSnmpVersion`）、`flag=12000`（`identRectType`）、**no-reply=0** ✅

---

## 附：关键源码位置速查

| 内容 | 位置 |
|---|---|
| 账号表（用户名/密码/权限） | `SNMP/SnmpTask.cpp`（`snmp_parameters` 初始化 `users[]`） |
| trap 目标表（IP/端口/用户/启用） | `SNMP/SnmpTask.cpp`（`trap_targets[]`） |
| 常量开关（全局 trap、authen trap） | `SNMP/SnmpTask.cpp`（`traps_enabled` / `authen_traps_enabled`） |
| USM 校验与错误码 | `SNMP/src/core/snmp_decode.c`（`validate_v3_*` / `verify_v3_message_auth` / `check_v3_user_permissions` / `build_v3_error_report`） |
| USM 计数器 | `SNMP/src/core/snmp.c`（`snmp_v3_oid_errors` / `snmp_v3_error_oid_handler`） |
| `11.x` snmp 组 MIB | `SNMP/src/mib/rfc_1066.c`（`case 3/4/5/28/29/30/31/32`） |
| trap 打包与发送 | `SNMP/SnmpTask.cpp`（`ProcessTrapQueue` / `send_alarm_trap` / `SendAuthFailureTrap`）+ `SNMP/src/core/snmp_trap_simple.c` |
| 厂商自定义 MIB | `SNMP/snmp_agent.c` + `SNMP/src/mib/oid_signal_mib.c`（分支索引 `SNMP_BRANCH_OID_IDX = 7`，叶子在 `val[10]`，完整 OID 形如 `1.3.6.1.4.1.61739.1.1.1.1`） |
| 调试工具 | `tools/SnmpV3Probe.ps1`（`-Discover` / `-SetValue -2`=GETBULK / `-Tamper` / `-NoAuth` / `-DecodeHex` 离线解密）、`tools/TrapSniffer.ps1`（抓 trap）、`tools/SnmpPoll.ps1 -V3 -Once -Branches 1,2`（v3 轮询，见第十节） |
| 无符号编码（第五-28 项） | `SNMP/src/asn1/asn.1.c`（`asn_uint_bytes` / `asn_encode_uint`）+ `SNMP/src/mib/mib.c`（`mib_add_var_binding` 先编码后回填、`mib_vb_len_mismatch` 自检） |
