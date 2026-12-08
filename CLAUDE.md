# CLAUDE.md

## 文件编码规则

- 本项目源文件使用 **GBK** 编码，中文注释在 GBK 下显示正常
- **禁止**使用 Write / Edit 工具直接修改源文件（这些工具按 UTF-8 处理，会破坏 GBK 编码的中文）
- 所有文件修改必须通过 **Bash + 命令行工具**（如 sed、awk、python 脚本等）进行，确保编码不被破坏
- 修改后确认中文注释没有乱码再提交

## 编码安全操作示例

```bash
# 使用 python 以 GBK 编码读写文件，安全修改内容
python -c "
with open('file.c', 'r', encoding='gbk') as f:
    content = f.read()
content = content.replace('old', 'new')
with open('file.c', 'w', encoding='gbk') as f:
    f.write(content)
"
```

## Git 提交前编码检查

本工程配置了 `.git/hooks/pre-commit`，提交前自动检查暂存区文件是否含有 U+FFFD（`ef bf bd`）字节，防止 GBK 编码被破坏后进入版本库。

全局 GBK 完整性检查：`bash check_gbk.sh`

## 工程概况

- **MCU**: GD32F470ZIT6 (Cortex-M4F, 240MHz)
- **RTOS**: FreeRTOS
- **编译器**: Keil MDK-ARM (ARMCC V5)
- **工程文件**: `Projects/MDK-ARM/GD32F470.uvprojx`
- **编译下载**: `build_keil.bat` 或直接执行 UV4.exe，编译后自动调用 JLink 下载

## 编码安全编辑规范

**三步法**：GBK → UTF-8 → 编辑 → GBK

```bash
iconv -f gbk -t utf-8 file > file.utf8    # GBK → UTF-8
# 编辑 file.utf8（任意工具）
iconv -f utf-8 -t gbk file.utf8 > file    # UTF-8 → GBK
rm file.utf8
```

## 串口调试

- 串口: COM15 @ 9600bps
- 监听: `perl serial_monitor.pl`（端口/波特率在 `serial_cfg.txt` 中配置）
- 读取日志: `tail -f serial_log.txt`
- 停止监听: `touch serial_monitor.stop`

## 相关文档

- USB 移植记录: `USB_PORTING.md`
- 参数管理 Bug 分析: 见会话中 `Cparafat检.txt` 及修复记录
- SPI Flash 空间布局: `SPI_Flash_Layout.md`
- 运行记录/监控事件方案: `runtime-monitor-plan.md`

## Display 框架参数修改规范 — 三条硬规则

### 规则 1：Enter 键确认写入

`MODIFI_PARA` 只负责上下键修改 RAM 值（每按一次触发一次 active 函数），**真正的业务写入必须在 Enter 键确认后才执行**，避免每次按键都触发 Flash 写或网络发送。

#### 标准模式

```cpp
uint8_t XxxActive(Display *_display)
{
    // 1. 范围约束（可选）
    if (xxx < MIN) xxx = MIN;
    if (xxx > MAX) xxx = MAX;

    // 2. Enter 确认后才执行业务
    if (DISPLAY_ENTER_FLAG == 1) {
        // 业务逻辑（写入 Flash、发送 CAN 命令等）
        DISPLAY_ENTER_FLAG = 0;
    }
    return 0;
}
```

#### DISPLAY_ENTER_FLAG 说明

- 全局标志，display 框架自动管理
- 用户按 Enter 键 → 框架置 1
- active 函数检测到后执行业务并**必须清零**
- `MODIFI_PARA` 不加此保护，则每次上下键都触发写入

#### 适用场景

- 参数设置值写入 Flash（`parafat.setPara`）
- 监控使能/禁用切换
- 采样间隔修改
- CAN 命令下发

---

### 规则 2：非编辑状态下刷新显示缓存

所有设置参数页面，**仅在非编辑状态时从变量加载数据到显示缓存**，编辑状态下不覆盖，保留用户正在修改的值。

#### 标准模式

```cpp
// 非编辑状态时从变量刷新显示缓存
if (!isEditStatus(_display)) {
    DISPLAY_BUFF(xx) = 实际变量值;
}
```

`isEditStatus` 已定义于 [MenuActive.cpp:216](User/MenuActive.cpp#L216)：

```cpp
static inline bool isEditStatus(Display *_display) {
    return (_display->m_EnterStatus == 3);
}
```

#### 时序

```
非编辑态 → 翻到新变量 → isEditStatus=0 → 加载真实值到显示缓存
编辑态   → 上下键修改 → isEditStatus=1 → 不覆盖，保留编辑值
Enter    → DISPLAY_ENTER_FLAG=1 → 写 Flash → 退出编辑态
         → isEditStatus=0 → 重新加载确认后的值
```

---

### 规则 3：记录查询界面数量封顶

所有基于 LogRecord 的记录查询界面，**总数显示使用 `GetValidCount()` 而非 `GetLogNum()`**，确保环形覆盖后总数封顶不再变化。

#### 实现方式

底层 LogRecord 类已有 `valid_count` 字段，该字段在写入达到 `logValidMax` 后自动封顶，不受 `write_idx` 绕回影响。

1. LogRecord 层暴露 getter（[LogRecord.h](Drivers/BSP/LogRecord/LogRecord.h) 中 `GetLogNum()` 之后）：

```cpp
inline uint32_t GetValidCount(void) {
    return logCtrl.valid_count;
}
```

2. 各日志模块封装（ParaLog / RunMon）：

```cpp
uint32_t xxx_GetValidCount(void) {
    return xxx.GetValidCount();
}
```

3. 所有 `ShowXxxLog` 函数中调用：

```cpp
uint32_t rawCount = xxx_GetValidCount();  // 而非 xxx_GetCount()
```
