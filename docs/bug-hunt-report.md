# 嵌入式 Bug 排查报告（H52A0 / GD32F470）

> 生成方式：`embedded-bug-hunter` skill（候选扫描 + 人工深读）
> 标签：`confirmed_issue` / `suspicious_pattern` / `design_smell` / `needs_runtime_evidence` / `false_positive_risk`
> 说明：本报告为**静态读码**结论，未做硬件/时序/压力验证，**不声称**已完成根因确认或回归闭环。

---

## 1. 范围与证据

| 项目 | 值 |
| --- | --- |
| 工程根目录 | `E:\H52A0_FreeRtos` |
| 范围 | whole project（GD32F470ZI · FreeRTOS · Keil AC5） |
| 已审查证据 | source（候选扫描 251 文件 / 175 源文件 / 60 候选命中） |
| 深入阅读文件 | `Drivers/SYSTEM/uart/uart.cpp`、`uart.h`、`Drivers/BSP/4G/4gNetWork.cpp`、`4G/4gNetWork.h`、`4G/MQTT.cpp`、`Drivers/BSP/alarmType.cpp`、`alarmType.h`、`GeneralData.h`、`Middlewares/MALLOC/malloc.c/.h`、`Drivers/BSP/TIMER/timer.c`、`User/FreeRTOSConfig.h`、`User/main.cpp`、`User/InitAllFunAndPara.cpp`、`Projects/MDK-ARM/GD32F470.uvprojx`、`docs/USB_PORTING.md` |
| 证据缺口 | 无运行时/硬件/时序证据；未读全部 175 源文件；GBK 文件扫描存在漏报 |

扫描数据（原始 JSON）：`tools/_bughunt.json`

---

## 2. 高风险区域

| 区域 | 证据 | 为什么重要 |
| --- | --- | --- |
| `Drivers/BSP/4G/4gNetWork.cpp`（score 64 / 31 命中） | 串口发送忙等 + 队列 memcpy + 循环解码 | 4G 通信主干，异常时阻塞面大 |
| `Drivers/SYSTEM/uart/uart.cpp` | `isSendComplete()` 软件标志依赖 TC 中断 | 发送时序对中断零容忍，易自锁 |
| `Drivers/BSP/GeneralData.h`（score 22 / 8 命中） | 临界区封装（`USE_RTOS=1` → mutex 分支） | 原"分支选错"判断**已撤回**，见 Finding 3 |

---

## 3. 发现

### Finding 1 — 4G 发送忙等：秒级冻结，且存在"条件性软件自锁"（非无条件自锁）

| 字段 | 值 |
| --- | --- |
| Type | `confirmed_issue` |
| Severity | **high** |
| Confidence | high |
| Location | `Drivers/BSP/4G/4gNetWork.cpp:399-410`、`435-444`（另 739 / 934 / 1403 同型）；`Drivers/SYSTEM/uart/uart.cpp:390-424/569-574` |
| Code clue | `while(UART4G.isSendComplete()==false){ if(Uart4Gtimeout==10) break; }`；`isSendComplete()` 返回软件标志 `m_transmitComplete` |
| Risk reason | `m_transmitComplete` 唯一置 `true` 点是 USART **TC 中断**（`uart.cpp:574`），唯一置 `false` 点是 `send()`（`uart.cpp:402`），`send()` 前置要求它为真（`:392`）。**关于可恢复性**：TC 标志是**硬件保持位**，中断若仅被**屏蔽/延迟**，标志会保留 → 中断**补触发** → `m_transmitComplete` 回到 `true`（**自动恢复**）；故"丢一次中断即永久自锁"**不成立**。**仅当** ① 发送物理未完成导致 TC **永不置位**，或 ② TC 标志被清而 `m_transmitComplete` 未置位（处理被打断）时，才进入 `false → send 被拒 → 无新 DMA → 无新 TC` 的**软件自锁**，此时软件层无自愈路径（**仅系统复位可恢复**）。 |
| Conditions | ① 串口/DMA 发送**实际未完成**（TC 永不置位）；② TC 处理被打断致标志清而未置位。**单纯的屏蔽/延迟不会自锁，会自行恢复。** |
| Possible impact | 首要（确定）：4G 任务（`Net4GTask`，`4gNetWork.cpp:1517-1524`）忙等 **约 5–10 秒**（`Uart4Gtimeout` 由 `timer.c` TIMER6 周期性递增，阈值 10），期间 4G/MQTT/HTTP/TCP 全停。次要（**条件性**）：若落入上述两种自锁情形，发送能力失效直至复位。 |
| False-positive risk | medium —— 触发需"发送真未完成"；TC 中断已使能（`SetSendInterrupt()`→`uart.cpp:385`；NVIC 由 `init()→initInterrupt()`：`uart.cpp:191-195/374`）。**常规中断屏蔽/延迟会自行恢复，不应夸大。** |
| Recommended validation | J-Link 读 `UART4G.m_transmitComplete`，在 4G 异常时确认是否为 `false`；统计忙等退出耗时。 |

### Finding 2 — 【已撤回 RETRACTED】USART 中断优先级与 FreeRTOS 阈值"不匹配"（实为正常配置）

| 字段 | 值 |
| --- | --- |
| Type | `false_positive_risk`（原判 `confirmed_issue`） |
| Severity | low |
| Confidence | high（复核依据充分） |
| Location | `Drivers/SYSTEM/uart/uart.h:140`（prio=6）；`User/FreeRTOSConfig.h:102`（configMAX_SYSCALL=5） |
| Code clue | `port.c:791` `configASSERT( ucCurrentPriority >= ucMaxSysCallPriority )`；`ucMaxSysCallPriority=0x50`（`port.c:352`）。USART prio 6 → 寄存器值 `0x60 ≥ 0x50` → **断言通过** |
| Risk reason | **原判断方向错误**。FreeRTOS 规则：中断优先级数值 **≥ configMAX_SYSCALL(5) 才允许调用 `...FromISR()` API**。USART(6) 正在**合法侧**——既允许 `xEventGroupSetBitsFromISR`（`FunCallBacK.cpp:129`），又会被内核临界区屏蔽（`vPortRaiseBASEPRI` 写 `0x50`，`portmacro.h:183-197`）。**被临界区短暂屏蔽是标准机制，非缺陷。** |
| Conditions | — |
| Possible impact | 无（正常设计）；内核临界区为 µs 级，对 UART 影响可忽略。 |
| False-positive risk | **已确认为误报**（原"API 误用/违规"结论错误） |
| Recommended validation | 已复核 FreeRTOS 端口层断言方向（`port.c:791`）。与 `docs/USB_PORTING.md:56` 的 TIMER2 事故**不同型**（那是"被屏蔽的中断被忙等依赖"，靠**提升优先级到 ≤4** 解决，代价是不能调 API）。 |

### Finding 3 — 【已撤回 RETRACTED】`USE_RTOS` 宏从未定义（误判）

| 字段 | 值 |
| --- | --- |
| Type | `false_positive_risk`（原判 `design_smell`） |
| Severity | low |
| Confidence | high（撤回依据充分） |
| Location | `Drivers/BSP/GeneralData.h:5` |
| Code clue | **实际已定义**：`#define USE_RTOS 1   // 0=裸机场景，1=FreeRTOS场景`；`#if USE_RTOS` 走 **RTOS 分支**（`GeneralData.h:8-13` 引入 FreeRTOS；`alarmType.cpp:143` `pvPortMalloc`；`alarmType.cpp:754` `xSemaphoreTake`） |
| Risk reason | 原判"走裸机 `__disable_irq`+`malloc`"**错误**。误判原因：该定义行含 GBK 中文注释，被按 UTF-8 处理的 ripgrep 跳过；依赖 `findstr` 复核才暴露。 |
| Conditions | — |
| Possible impact | 无（原结论作废；不存在"RTOS 分支为死代码"之说） |
| False-positive risk | **已确认为误报** |
| Recommended validation | 已用 `findstr` 复核确认（`Drivers/BSP/GeneralData.h:5`） |

### Finding 4 — `SetSendInterrupt()` 声明 `bool` 却无 `return`

| 字段 | 值 |
| --- | --- |
| Type | `confirmed_issue` |
| Severity | low |
| Confidence | high |
| Location | `Drivers/SYSTEM/uart/uart.cpp:382-386` |
| Code clue | `bool UART<BUFFER_SIZE>::SetSendInterrupt(void){ usart_interrupt_enable(...); }` 无 return |
| Risk reason | 未定义行为/编译告警（与编译日志 `#940-D missing return` 同族）。 |
| Conditions | 每次调用。 |
| Possible impact | 调用方（`main.cpp:147`、`InitAllFunAndPara.cpp:1188`）未用返回值 → 实际影响低。 |
| False-positive risk | low |
| Recommended validation | 查阅编译告警确认。 |

### Finding 5 — 全局超时标志 `Uart4Gtimeout` 被多个循环复用

| 字段 | 值 |
| --- | --- |
| Type | `suspicious_pattern` |
| Severity | medium |
| Confidence | medium |
| Location | `4gNetWork.cpp:397/400`、`434/435`、`736/739`、`929/934`、`1403/1409`；`MQTT.cpp:163/165` |
| Code clue | 同一 `volatile s8` 在 6+ 处各自 `=0` → 判 `==10` → `=-1`，由 1Hz ISR 递增 |
| Risk reason | 一处 `=-1` 会重置另一路径正在进行的计时 → 超时判定提前/延后、并发不确定。 |
| Conditions | 多路径并发调用。 |
| Possible impact | 超时行为不一致；极端下加剧 Finding 1。 |
| False-positive risk | medium —— 若这些路径永不并发则影响有限。 |
| Recommended validation | 梳理调用时序，确认是否并发。 |

### Finding 6 — 队列 `memcpy` 长度校验充分（扫描误报）

| 字段 | 值 |
| --- | --- |
| Type | `false_positive_risk` |
| Severity | low |
| Confidence | high |
| Location | `4gNetWork.cpp:290-293`、`325-328` |
| Code clue | 入队前 `if(len>USART_TX_SIZE) return false;`（`:282`）/`if(len>UART0_TX_SIZE) return false;`（`:317`）；缓冲同为 1028（`4gNetWork.h:43/62/70`） |
| Risk reason | 校验在拷贝前，`len ≤ 缓冲尺寸` ⇒ 不溢出。 |
| False-positive risk | low（结论为良性） |

### Finding 7 — `EnterCritical/ExitCritical` 用法正确（扫描误报）

| 字段 | 值 |
| --- | --- |
| Type | `false_positive_risk` |
| Severity | low |
| Confidence | high |
| Location | `alarmType.cpp:410-440`、`499-594`、`623-678` |
| Code clue | 均 `if(!EnterCritical(...)) return ...;` 检查返回值后再 `ExitCritical`，并用 `do{}while(0)` 防漏退出 |
| Risk reason | 无"获取失败仍释放"路径。 |
| False-positive risk | low（结论为良性） |

### Finding 8 — `printf` 的 `isr_delay_or_blocking` 命中（扫描误报）

| 字段 | 值 |
| --- | --- |
| Type | `false_positive_risk` |
| Severity | low |
| Confidence | medium |
| Location | `GeneralData.h:240/249/269`、`alarmType.h:508/514` |
| Code clue | 这些 `printf` 位于 **EnterCritical 失败分支（任务上下文）**，非 ISR；真正 ISR（TIMER6/UART）未发现 printf |
| False-positive risk | low（结论为误报） |

### Finding 9 — 【已撤回 RETRACTED】标准库 `malloc` 与 FreeRTOS 堆混用

| 字段 | 值 |
| --- | --- |
| Type | `false_positive_risk`（原判 `needs_runtime_evidence`） |
| Severity | low |
| Confidence | high（撤回依据充分） |
| Location | `alarmType.cpp:142-146` |
| Code clue | `USE_RTOS=1` → 实际走 `#if` 分支 `pvPortMalloc`（`:143`）；`:145` 的 `malloc` 属**未编译的 `#else` 分支**，**不混用** |
| Risk reason | 原判基于"`USE_RTOS` 未定义"（见 Finding 3 误判），前提不成立 |
| Conditions | — |
| Possible impact | 无（原结论作废） |
| False-positive risk | **已确认为误报** |
| Recommended validation | 已复核 `USE_RTOS=1` |

---

## 4. 设计异味

| 设计异味 | 证据 | 风险 | 建议下一步 |
| --- | --- | --- | --- |
| 发送完成靠**软件标志 + 单一中断**，软件层无自愈路径 | `uart.cpp:402/423/574`；`send()` 前置 `:392` | 发送**真未完成**时进入软件自锁（仅复位可恢复）；常规中断屏蔽/延迟会自行恢复 | 增加软件可恢复路径（校验 DMA 计数 / 重初始化 / 超时后重同步状态） |
| 多循环共享单一超时全局量 | `4gNetWork.cpp` 6+ 处；`MQTT.cpp` | 计时互相干扰（Finding 5） | 改为按队列/调用者独立的超时上下文 |
| 临界区包住重计算（**互斥锁**保护，非关中断） | `alarmType.cpp:750/1030`（`xSemaphoreTake`/`xSemaphoreGive`，`USE_RTOS=1`） | 持锁期间其他任务可能等锁至 100ms 超时 | 缩短持锁段，只保护共享数据写 |

---

## 5. 推荐下一步

| 优先级 | 步骤 | 目标 | Tool/skill |
| --- | --- | --- | --- |
| P0 | J-Link 读 `UART4G.m_transmitComplete`，在 4G 异常时确认是否停在 `false` | confirm/disprove Finding 1 | `debug-jlink` |
| P1 | 测 `alarmType.cpp:750→1030` 的**互斥锁持有时长** | 评估持锁时间（Finding 3 已撤回，转为性能观察） | 逻辑分析仪/示波器 |
| P1 | 对 `uart.cpp`/`4gNetWork.cpp`/`alarmType.cpp` 跑静态检查 | 补充证据 | `static-analysis` |
| P1 | `rtos-debug` 观察任务栈/水位/死锁 | RTOS 运行时证据（Finding 9 已撤回） | `rtos-debug` |
| P2 | 确认后再改码（4G 忙等/自锁恢复；本项不再含优先级调整） | fix/refactor（确认后） | `embedded-llm-guardrails` |

---

## 6. 证据限制

- 未深入阅读的候选命中不得报告为 `confirmed_issue`。
- **未深入阅读的扫描命中**：`CRCmodbus.cpp`、`bitmap.cpp`、`CANRULELN/*`、`NET/tcp.cpp`、`UsbUpgrade.cpp`、`SnmpTask.cpp`（SNMP 未出现高风险命中）。
- **缺少运行时证据**：`isSendComplete()` 实际卡住概率、互斥锁持有时长、USART 中断是否真丢。
- **缺少硬件验证**：未做 4G 断线/串口异常注入、未做压力/时序测试。
- **缺少 static-analysis/tool 证据**：尚未运行 cppcheck / clang-tidy / MISRA。
- **GBK 扫描盲区（已实际造成误报）**：源文件为 GBK，含中文注释的行可能被 UTF-8 扫描器跳过。**本报告已有 2 处因此误判并撤回**：Finding 3（`USE_RTOS` 实为已定义=1，位于含中文注释的 `GeneralData.h:5`）、Finding 9（实走 `pvPortMalloc`）。→ 含中文注释的关键行必须以 `findstr` 复核。
