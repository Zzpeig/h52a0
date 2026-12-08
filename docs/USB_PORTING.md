# H52A0 FreeRTOS 工程 — USB U盘功能移植记录

**日期**：2026-06-12 ~ 2026-06-13
**MCU**：GD32F470ZIT6 (Cortex-M4F, 240MHz)
**来源工程**：`D:\desktop\U盘1\H52A0_FreeRtos`

---

## 一、USB Host MSC 移植

### 1.1 新增目录/文件

| 目录/文件 | 说明 |
|-----------|------|
| `Drivers/GD32F4xx_usb_library/` | GD32F4xx USB 标准库（driver/host/device/ustd），约 60 个文件 |
| `Drivers/fat_fs/` | FatFS R0.13c 文件系统（GigaDevice 定制版），含 `ffunicode.c` |
| `User/usbh_usr.c` | USB Host 用户回调 + MSC 应用状态机 |
| `User/usbh_usr.h` | 状态机宏、函数声明、LED/KEY 类型定义 |
| `User/gd32f4xx_usb_hw.c` | USB 硬件 BSP（PA11/PA12 DM/DP, PD2 VBUS, TIMER2 延迟） |
| `User/usb_conf.h` | USB 核心配置（FS 模式, Host 模式, FIFO 大小） |
| `User/usbh_conf.h` | USB Host 参数（最大端点 2, 接口 2, 缓冲 512） |
| `User/gd32f470v_start.h` | 备用（LED/KEY 类型定义已提取到 `usbh_usr.h`） |

### 1.2 修改的现有文件

| 文件 | 改动 |
|------|------|
| [main.cpp](User/main.cpp) | 添加 USB 头文件、全局变量 `usb_host_msc`/`usbh_core`，在 `InitALLPara()` 之后 `freertos_demo()` 之前插入 USB 硬件初始化 |
| [freertos_demo.cpp](User/freertos_demo.cpp) | 添加 `USB_Task`（紧凑循环 `while(1){usbh_core_task();}`，优先级 1，栈 512 words） |
| [AlarmConfig.cpp](User/AlarmConfig.cpp) | 添加 `#include "ff.h"`, `#include "InitAllFunAndPara.h"`, `ExportWriteText()`, `ExportAlarmLogsToUsbTxt()` |
| [gd32f4xx_it.cpp](User/gd32f4xx_it.cpp) | 添加 `TIMER2_IRQHandler` + `USBFS_IRQHandler` |
| [GD32F470.uvprojx](Projects/MDK-ARM/GD32F470.uvprojx) | 添加 `USE_USB_FS` 宏、6 个包含路径、3 个源文件组（driver/host/fat_fs）、2 个用户文件。编译后自动调用 JLink 下载 |
| [ff.h](Drivers/fat_fs/inc/ff.h) | C99 路径和非 C99 路径各添加 `#ifdef WORD` / `#undef WORD` 保护，解决与 `sha256.h` 的类型冲突 |
| [ffconf.h](Drivers/fat_fs/inc/ffconf.h) | 代码页 932（Shift-JIS），LFN=1（启用长文件名） |
| [fattime.c](Drivers/fat_fs/src/fattime.c) | `get_fattime()` 接入 GD32 RTC，文件时间不再显示 1980 年 |

---

## 二、编译错误修复记录

| 错误 | 根因 | 修复 |
|------|------|------|
| `WORD` 类型重复定义 | `ff.h` typedef uint16_t WORD 与 `sha256.h` typedef unsigned int WORD 冲突 | `ff.h` 添加 `#undef WORD` |
| `usbh_host` / `usbh_core_task` 未定义 | `freertos_demo.cpp` 缺少 USB 头文件 | 添加 `extern "C" { #include "usbh_core.h" }` |
| `acAlarmList`, `ChangeAlarmNumText` 等 10 个符号未定义 | `ExportAlarmLogsToUsbTxt` 缺少依赖头文件 | 添加 `#include "InitAllFunAndPara.h"`, `"MenuActive.h"`, `"MenuItem/MenuItem_m.h"` |
| `ccsbcs.c` Tbl 未定义 + `ff_wtoupper` 签名不兼容 | SBCS 代码页转换表不支持 DBCS 932 | Keil 项目 `ccsbcs.c` → `ffunicode.c`（全代码页支持） |
| GBK 中文注释被破坏 | `perl -i`/`sed -i` 按 UTF-8 解释 GBK 字节 | 全部文件从 git 恢复 → `iconv` GBK→UTF-8 编辑 → 转回 GBK |
| `uart0Sendbuff` / `datalen` GBK 字符串编译错误 | GBK 编码在 `sed` 之前已被破坏 | 注释掉无用变量 |

---

## 三、运行时调试修复

| 现象 | 根因 | 修复 |
|------|------|------|
| `hwp_delay()` 卡死在 `while(delay_time!=0)` | TIMER2 优先级 8（NVIC 0x80）被 FreeRTOS basepri=0x50 屏蔽，中断永不触发 | `gd32f4xx_usb_hw.c`：`nvic_irq_enable(TIMER2_IRQn, 8U, 0U)` → `4U`（0x40 < 0x50） |
| `[USB] UserInput=1` 后无响应 | `usbh_user_userinput()` 返回 `USR_IN_RESP_OK` 正常，但 MSC 状态机需要紧密轮询 | 确认流程正确，添加 MSC/BBB 调试打印定位 |
| `[USB] Exporting...` 后进 HardFault | `ExportAlarmLogsToUsbTxt` 中 `FATFS fs`（560B）、`FIL file`（560B）、`char line[256]` 全在栈上，USB_Task 栈仅 2048B → 溢栈 | 3 个大变量改为 `static`，移到 `.bss` 段 |
| 串口 `[USB] Done.` 第二次插入不打印 | `done_printed` 是 `static` 局部变量，没有在拔出/断连时重置 | 提升为文件级变量 `s_done_printed`，在 `deinit`/`connected`/`disconnected` 中归零 |
| 首次插入 `Export FAILED, code=-1` | `ExportAlarmLogsToUsbTxt` 内部用另一个 `FATFS` 对象重复 `f_mount("0:/")`，FatFS 拒绝 | 去掉函数内的 `f_mount`/`f_mount(NULL)`，直接使用 USB 状态机已挂载的全局 `fatfs` |
| 文件时间显示 2019 年（出厂 RTC 默认值） | `fattime.c` 的 `get_fattime()` 返回 0 | 接入 GD32 RTC 读取年/月/日/时/分/秒 |

---

## 四、USB_Task 优先级对 SNMP 的影响

### 4.1 SNMP 通信中断

| 现象 | 根因 |
|------|------|
| USB 移植后 SNMP 不通 | USB_Task 最初设优先级 2，`while(1)` 紧凑循环永远不阻塞。优先级 1 的 LAN_Task（SNMP/TCP）永远得不到 CPU |

修复：USB_Task 优先级降为 **1**，添加 `vTaskDelay(2)` 让出 CPU。

### 4.2 SNMP GetBulk 无响应

| 现象 | 根因 |
|------|------|
| Get/GetNext/Set 正常，GetBulk 无响应 | `SNMP_MAX_LEN = 256`，GetBulk 批量返回 OID 响应溢出 `snmp_varbindings[256]`，覆盖相邻全局变量（`in_data`/`out_data`/`vb_data`），SNMP 协议栈状态永久损坏 |

**修复**：
- `SNMP_MAX_LEN` 256→**768**（`snmp.h`）
- `process_varbindings()` 添加溢出截断（`snmp_decode.c`）：varbindings 累计到 `SNMP_VARBIND_MAX`（640 字节）自动停止，无论 Browser 设多大 `max_repetitions`

---

## 五、工具 & 脚本

### 5.1 串口监听（[serial_monitor.pl](serial_monitor.pl)）
- COM15 @ 9600bps，日志写入 `serial_log.txt`
- 每行带时间戳
- 端口/波特率由 `serial_cfg.txt` 配置

**指令表**：

| 指令 | 效果 |
|------|------|
| `rd` | 弹窗实时监听（PowerShell 窗口） |
| `st` | 停止监听（perl 退出，窗口等待回车关闭） |
| `ck` | 读取 `serial_log.txt` 最新内容 |
| `sp <N>` | 切端口（如 `sp 14`） |
| `br <N>` | 切波特率（如 `br 115200`） |

### 5.2 GBK 编码保护

| 文件 | 用途 |
|------|------|
| [`.git/hooks/pre-commit`](.git/hooks/pre-commit) | 提交前自动扫描暂存区源文件，检测到 U+FFFD（`ef bf bd`）拒绝提交 |
| [`check_gbk.sh`](check_gbk.sh) | 全量扫描工程中所有 GBK 源文件编码完整性 |
| `~/.git-template/` | 全局 Git 模板，新建工程自动获得 `pre-commit` hook |

### 5.3 编码安全编辑规范

**禁止**对 GBK 文件直接使用 `sed -i` / `perl -i -pe`：

```bash
# 正确做法：三步骤
iconv -f gbk -t utf-8 文件 > 文件.utf8    # GBK → UTF-8
# ... 编辑文件.utf8 ...
iconv -f utf-8 -t gbk 文件.utf8 > 文件    # UTF-8 → GBK
rm 文件.utf8
```

---

## 六、U盘工作流程（串口输出示例）

```
[USB] Host Init OK
[USB] Device Connected
[USB] Speed Detected: Full Speed(12M)
[USB] Device Descriptor OK
[USB] Address Assigned
[USB] Config Descriptor OK
[USB] Manufacturer:  USB
[USB] Product:  SanDisk 3.2Gen1
[USB] Serial: 0101d49259fb...
[USB] Enumeration Finished
[USB] UserInput=1 (0:NoResp 1:OK)
[USB] Mounting FAT FS...
[USB] Mount OK
[USB] Reading root dir...
[USB] Dir scan done
[USB] Exporting alarm logs to 0:/alarm.txt...
[USB] Export OK, 822 records written
[USB] Done. U-disk ready.
```

**状态机**：
```
INIT → f_mount("0:/") → READLIST → explore_disk("0:/",1)
→ WRITEFILE → ExportAlarmLogsToUsbTxt("0:/alarm.txt")
→ DEMOEND → 只打印一次 Done，永久停留
```

**拔出再插入** → `connected()`/`disconnected()` 重置标志 → 重新导出。

---

## 七、当前工程状态

| 指标 | 值 |
|------|-----|
| 编译 | 0 Error, 233 Warning |
| Flash | Code=200392, RO-data=81860, RW-data=6496, ZI-data=210552 |
| USB 功能 | SanDisk 3.2Gen1 插入→挂载→导出 822+ 条告警记录 → 完成 |
| SNMP | 所有指令正常（含 GetBulk） |
| 串口 | COM15 @ 9600，`rd`/`st` 一键控制 |
| 下载 | 编译后自动 JLink 下载到 0x08004000 |
