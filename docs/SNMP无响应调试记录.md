# SNMP 无响应 / 4G 忙等饿死 / 一次卡死事故 —— 调试记录

> 记录时间：2026-09-16
> 目标板：GD32F470ZIT6 @240MHz，FreeRTOS（tick 1000Hz），W5500（SPI2，30MHz），SNMP 跑在最低优先级 `LAN_Task`（prio 1）
> 相关产物：`D:\H52A0_KeilOutPut\OutPut\GD32F470.{axf,hex,bin}`，符号表 `sym.txt`，脚本在 `tools\`

---

## 一、结论速览

| 问题 | 根因 | 处理 |
|---|---|---|
| SNMP 全量轮询一轮要 2.5s | LAN 任务轮询周期 20ms，每轮只处理 1 帧 | `LAN_TICK_MS` 20 → **5**，一轮降到 **1.19~1.26s** |
| **SNMP 偶尔数秒完全无响应** | `4gNetWork.cpp` 的 `AT_Deal()` 里两处 **`delay_ms(2000)` 是纯忙等**，独占 CPU 2 秒把空闲/LAN 任务饿死 | 改为**带严格守卫的阻塞延时**（见第五、六节） |
| **整机冻结、黑屏**（一次事故） | `netport.cpp` 的 `net_reset()` 里用 `xTaskGetSchedulerState()` 判断能否阻塞 ✗ —— 该函数在**启动早期**（tick 仍为 0、`pxCurrentTCB` 仍为 NULL）也可能返回 RUNNING ⇒ 过早调用 `vTaskDelay` 破坏任务链表 | 该处**已完全回退**并永久不再改（静态分析证明其运行期无调用者） |

---

## 二、现象与时间线

1. `LAN_TICK_MS` 由 20 改为 5，编译烧录后 SNMP 一轮由 **2500ms → 1115ms**（`bad=0`），收益确认。
2. 空闲率 30 窗口序列里发现 **2 个窗口空闲率 = 0**（CPU 被 100% 占用），另有 1 个窗口仅 355k/s。
3. 排查中把 4G 两处 `delay_ms(2000)` 与 netport 一处 `delay_ms(160)` 改成 `vTaskDelay`（其中 netport 用 `xTaskGetSchedulerState()` 做守卫）。
4. 烧录后设备**约 73 秒后整机冻结**：黑屏、SNMP 66/66 全 NO-REPLY。
5. 现场读取：`gCpuIdleCnt`/`xTickCount`/`pxCurrentTCB` **4 秒零变化**，`CFSR/HFSR = 0`（无 Fault），`xSchedulerRunning = 1`。
6. 回退两处改动后重新烧录，设备恢复（`bad=0`、空闲率正常）。
7. 用硬件断点 + 内存快照定位真实上下文，**推翻"4G 改动导致冻结"的判断**，锁定 netport 那处，并按新证据重做修复。
8. 最终验收：SNMP 长测 **67 轮零异常**；120 窗口空闲序列**最低 3.25M/s、零个饿死窗口**；期间 4G 重启路径**命中 11 次而 SNMP 全程正常**。

---

## 三、可复用的排查手段（本次都用上了）

| 手段 | 做法 | 用途 |
|---|---|---|
| **镜像一致性校验** | `verifybin <bin> 0x08004000` | 证明"设备上跑的到底是不是我编的那版"（本次返回 `Verify successful` ⇒ 责任判定才有意义） |
| **PC 采样定位热点** | `h`（打印 PC）→ `mem32 三个变量` → `g` → `Sleep 200`，循环数百次；再用符号表反查 | 找出"谁在占 CPU"（本次直接命中 `delay_us` / `spi_i2s_flag_get` / `reinit_spi`） |
| **符号反查** | `fromelf --text -s -o sym.txt xx.axf`，取"地址 ≤ PC 的最大 Code 符号" | PC → 函数名 |
| **当前任务识别** | 读 `pxCurrentTCB`，任务名在 **TCB + 52**（16 字节） | 把热点绑定到具体任务（本次 = `4G_Task`） |
| **空闲率序列** | 每 1 秒读 `gCpuIdleCnt` + `xTickCount`，算 counts/s | 量化"是否被饿死"（0 = 完全饿死），比 CPU% 更抗噪 |
| **DWT 周期数** | 同窗口读 `DWT_CYCCNT(0xE0001004)` | 得 CPU 主频（实测 240MHz）、推算每空闲迭代 ≈ **64 cycles** |
| **硬件断点抓上下文** | `SetBP <BL delay_ms 地址>` → `g` → `Sleep` → `h` | 从寄存器 dump 直接读 **IPSR / PRIMASK / BASEPRI**（本次证明"是否在中断/临界区"） |
| **内存快照（推荐）** | 在被怀疑处写一个 `volatile uint32_t g_snap[8]`（IPSR/PRIMASK/BASEPRI/调度器状态/TCB/tick/次数） | **不打断运行、不冻结设备**、事件必然被抓到；断点法在命中后会把设备冻到最后一条命令为止 |
| **A/B 对照** | 改前/改后跑同一脚本 | 空闲序列 120 窗口：改前最低 0/s，改后最低 3.25M/s |

> ⚠️ 空闲率**单窗口不可比**：背景任务负载波动可达 36%。要么看**多窗口最低/中位**，要么用"每空闲迭代周期数"做基准。

---

## 四、关键证据

### 4.1 忙等现场（PC 采样 300 次）
- 299 个区间中 **27 个区间空闲率 ≈ 0**，分两段突发（0–15s、约 130–155s）
- 这些区间的 PC **全部**落在：`delay_us` / `spi_i2s_flag_get` / `SPI::reinit_spi`
- 当时 `pxCurrentTCB` → 任务名：**`4G_Task`**、`ScreenTask`
- 顺藤摸瓜：`4gNetWork.cpp:702` 与 `:893`（均在 `NetCo::AT_Deal()` 内）= **`delay_ms(2000)`**

### 4.2 `delay_ms` 为什么这么贵
```c
/* delay.c */
void delay_us(uint32_t nus) { ...轮询 SysTick->VAL... }   /* 纯忙等，从不 yield */
void delay_ms(uint16_t nms) { for (...) delay_us(1000); } /* 忙等 n 毫秒 */
```
⇒ 一个 2 秒的忙等 = **2 秒内任何低优先级任务都拿不到 CPU**（空闲任务、LAN/SNMP 全部停摆）。
`delay_init(240)` 与 tick 1000Hz 均正确（实测 tick=1000Hz），**不是校准问题**，是"忙等不让出"。

### 4.3 冻结现场（事故）
```
gCpuIdleCnt / xTickCount / pxCurrentTCB  4 秒零变化      → 内核停止调度
CFSR = 0, HFSR = 0                                      → 不是 HardFault
xSchedulerRunning = 1, uxSchedulerSuspended = 0          → 标志仍"在跑"
PC = 20000000, SP = 20001000, LR = 20000001              → 核处于异常/被 halt 状态
verifybin → Verify successful                            → 跑的就是那一版固件
```
⇒ 结合"运行 73 秒后冻结、tick 停止"⇒ **典型的任务链表被破坏后卡在临界区**（`BASEPRI` 被占住 ⇒ SysTick 被屏蔽 ⇒ tick 停、无 Fault）。

### 4.4 上下文快照（决定性，推翻了原判断）
| 位置 | 次数 | IPSR | PRIMASK | BASEPRI | 调度器 | TCB | tick |
|---|---|---|---|---|---|---|---|
| `AT_Deal()` 两处 2 秒等待 | **3** | 0 | 0 | **0** | RUNNING | `4G_Task` | 136775 |
| `net_reset()` | **1** | 0 | 0 | **0x50** | 1 | **NULL** | **0** |

⇒ 4G 两处是**干净任务上下文**（阻塞合法 ✓）；`net_reset()` 只在**启动早期**被调用（无当前任务、tick=0、且已在临界区）⇒ 我原来那个"只查调度器状态"的守卫会**误判**。

---

## 五、最终修复

### 5.1 LAN 轮询周期（`User/freertos_demo.cpp`）
```c
#define LAN_TICK_MS  5      /* 原 20：SNMP 每轮最多处理 1 帧，20ms=>50帧/秒，一轮 2.5s */
```
- 现瓶颈已转移到"每帧处理 ~3~8ms + 一个 tick 的等待"，**再往 5ms 以下收益很小**（实测每项 8~13.6ms）

### 5.2 空闲探针（长期保留）
- `User/FreeRTOSConfig.h`：`configUSE_IDLE_HOOK 1`
- `User/freertos_demo.cpp`：`volatile uint32_t gCpuIdleCnt;` + `vApplicationIdleHook(){ gCpuIdleCnt++; }`
- 用法：J-Link 间隔 1 秒读两次，增量越大越空闲（纯空闲约 3.3~3.7M/s）

### 5.3 4G 两处 2 秒忙等 → 条件阻塞（`Drivers/BSP/4G/4gNetWork.cpp`）
```c
/* 只有"确定能安全阻塞"才用 vTaskDelay；任一条件不满足就退回原忙等（行为与改前一致） */
static int AtDealCanBlock(void)
{
    return (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        && (pxCurrentTCB != NULL)      /* ★ 上次就漏了这条 */
        && (__get_IPSR() == 0)         /* 不在中断里 */
        && (__get_PRIMASK() == 0)      /* 中断未全局屏蔽 */
        && (__get_BASEPRI() == 0);     /* 不处于临界区 */
}
...
AtDealSnap(); if (AtDealCanBlock()) vTaskDelay(pdMS_TO_TICKS(2000)); else delay_ms(2000);
```
> 全部 11 次实测命中都满足条件 ⇒ 走阻塞分支 ⇒ **不再饿死任何人**。

### 5.4 `netport.cpp`
- **保持原样 `delay_ms(160)`**，不再改动。
- 依据：`net_reset()` 只被 `w5500_reset()` 调用，而 `w5500_reset()` 只在启动期 `network::Init()` 里调用；`network::OsReset()` **全工程无调用者**；也没有任何 W5500 中断/EXTI 代码 ⇒ 运行期根本不执行。

### 5.5 诊断残留（**已决定保留**，见下）

> **决定（2026-09-16）**：**保留**两个诊断快照，作为长期轻量探针。
> 理由：只往 RAM 写数、零行为影响；一旦再现"SNMP 无响应"，读 `g_atDealSnap[0]`
> 即可 1 秒内判断是否由 4G 重启路径引起。
> 若将来要清理：按本节末尾的删除方法操作即可。
| 符号 | 地址（本次构建） | 含义 |
|---|---|---|
| `g_atDealSnap[8]` | `0x20012454` | [0]4G重启次数 [1]IPSR [2]PRIMASK [3]BASEPRI [4]调度器状态 [5]TCB [6]tick |
| `g_netResetSnap[8]` | `0x2003D134` | 同上，`net_reset()` 调用上下文 |
> 只往 RAM 写数、无行为影响；删除方法：删掉 `4gNetWork.cpp` 的 `AtDealSnap()` 定义与两处调用、`netport.cpp` 的 `NetResetSnap()` 定义与调用，重新编译即可。

---

## 六、验收结果（前后对照）

| 指标 | 修复前 | 修复后 |
|---|---|---|
| 全量 66 项一轮 | **2500ms** → 1115ms（仅提速后） | **1193~1259ms**（稳定） |
| 单帧背靠背间隔 | 23.4ms | 平均 13.6ms / 最小 8ms |
| 空闲序列 120 窗口最低值 | **0 /s**（2 个窗口完全饿死） | **3,246,879 /s** |
| 高负载(CPU 满)窗口数 | 3 | **0** |
| SNMP 长测（70 轮 / 1s 间隔） | 出现 **66/66 NO-REPLY 卡死** | **67 轮全部 bad=0**，avg 1238ms |
| 4G 重启触发次数（测试期） | — | **11 次，零次造成无响应** |

---

## 七、教训与注意事项

1. **改忙等前必须验证上下文**：先确认 `IPSR / PRIMASK / BASEPRI / pxCurrentTCB / 调度器状态`，不要只靠静态分析；也不要只查 `xTaskGetSchedulerState()`（启动早期会误判）。
2. **禁止用"行为等价"来论证风险**：`delay_ms(2000)` → `vTaskDelay(2000)` 语义上确实是"等 2 秒"，但**能不能阻塞**完全是另一件事。
3. **改完必须长测**：SNMP 长测（1s 间隔、几十轮）+ 空闲序列（≥100 窗口）能在 1 分钟内暴露卡死与饿死。
4. **排查时不要同时开 Keil 调试会话**：它 halt 核之后的现场（整机不动、SNMP 全无响应）与死机几乎无法区分。用 J-Link 时设备上不应有别的调试器占用探针。
5. **判定责任先验镜像**：`verifybin` 返回成功，才说明设备跑的确实是当前构建。
6. **J-Link 命令行工具**：必须用 Keil 自带 `E:\Keil_v5\ARM\Segger\JLink.exe`（DLL V7.92a）；`C:\Program Files (x86)\SEGGER\JLink_V632f\JLink.exe` 会报"需要管理员"，其 GDB Server 会卡在探针连接。
7. **烧录基准地址 `0x08004000`**（bootloader 在其下），产物在 `D:\H52A0_KeilOutPut\OutPut\`。
8. 长采集脚本用 `Start-Process` 后台跑；**带 `Sleep` 的脚本若含断点，命中后设备会被冻到最后一条命令**，优先用内存快照法。
9. 空闲率**单窗口不可比**（背景负载波动可达 36%），要看多窗口最低/中位。

---

## 八、遗留观察

- 旧版本 PC 采样里出现过一段约 **7 秒的 `ScreenTask` 高占用**（PC 在 `spi_i2s_flag_get` / `reinit_spi`，屏幕侧 SPI 超时/重初始化路径）。修复后 **119 个窗口未复现**，暂列"待观察"。
- 若再现，直接用现成手段定位：`g_atDealSnap` 看 4G 路径 → `tools\_pc_prof.jlink` + `tools\_prof_report.ps1` 抓热点 → `SetBP` 抓上下文。

---

## 九、附：本次新增脚本（`tools\`）

| 脚本 | 用途 |
|---|---|
| `SnmpPoll.ps1` + `SnmpCore.cs` | SNMP 轮询工具（`-Once` / `-Rounds N` / `-Burst N` / 按分支过滤） |
| `_idle_probe.jlink` | 10 秒双点采样 `gCpuIdleCnt` + `xTickCount` |
| `_idle_series.jlink` / `_idle_series120.jlink` | 30 / 120 窗口空闲率序列 |
| `_sched_sample.jlink` | 采 `gCpuIdleCnt` + `pxCurrentTCB`（判断调度是否正常） |
| `_snap_quick.jlink` / `_snap_read.jlink` | 读诊断快照（`_snap_quick` 为快速版，无长 Sleep） |
| `_pc_prof.jlink` + `_prof_report.ps1` | PC 采样 + 反查热点函数/任务（自动标出"忙等区间"） |
| `_bp_probe.jlink` | 在 `BL delay_ms` 处设硬件断点抓上下文 |
| `_state_now.jlink` | 冻结现场诊断（PC/异常寄存器/调度器状态/故障寄存器） |
| `_verify_image.jlink` | `verifybin` 校验设备镜像与当前构建是否一致 |
| `_recover_flash.jlink` | 用当前构建的 hex 烧录并复位运行 |
| `_tcb_names.jlink` / `_tcb_name2.jlink` | 读指定 TCB 的任务名（TCB+52） |
