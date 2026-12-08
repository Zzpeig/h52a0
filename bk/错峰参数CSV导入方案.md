# 错峰参数 CSV/Excel 导入方案（U 盘 → Flash）

> 目标：用 CSV/Excel 文件快速生成错峰参数，并通过 USB（U 盘）写入错峰参数存放的 Flash 位置。
> 状态：PC 侧模板与转换脚本（`peak.xlsx` / `peak.csv` / `gen_peak_xlsx.ps1` / `xlsx_to_csv.ps1`）已就绪；设备固件解析器 `PeakCsvImport.cpp` 待实现。

## 一、现状关键事实（调研结论）

- **错峰参数落点**：独立 `ParaFat` 实例 `parafatPeak`，基址 `0x08081000`（MCU 内部 Flash Sector 8 第二页，与主参数 `0x08080000` 不同页），写接口 `parafatPeak.setPara(id, val, 0, 4)`，append-only 日志式存储。
- **时间表参数**：标量 ID 1~8；时间表用 `PEAK_SCHED_SLOT(s,h)`（100~224）与 `PEAK_SCHED_DATE(s)`。
- **设备已具备 USB Host MSC + FatFS 能力**：插入 U 盘后自动挂载 `0:/`，现有"U盘导出选择"菜单可把告警/日志写成 `0:/alarm.txt`。读文件用 `f_open(path, FA_READ)` + `f_gets` 即可。
- **Flash 物理布局**：目标页 `0x08081000` 已在 `SCT/app.sct` 标注"预留给错峰独立参数，勿放代码"，`parafatPeak` 已在此页工作。

## 二、整体架构

分两侧：

- **PC 侧（已就绪）**：`peak.xlsx` 供人工在 Excel 中编辑（SLOT 子状态/动作带下拉）；`xlsx_to_csv.ps1` 将其转换为设备用 `peak.csv`（UTF-8 BOM）。也可直接手工编辑 `peak.csv`。
- **设备固件侧（待实现）**：读 U 盘 `peak.csv` → 调用已有 `gPeakShaving` 的 Set 接口 → Set 接口内部已调用 `parafatPeak.setPara` 落盘到 `0x08081000`。

> 设备侧**不直接操作 Flash**，复用现有 Set 接口落盘，避免破坏 ParaFat 抽象与 append-only 语义。

## 三、文件格式与 PC 侧工具

最终交付两类文件（均在工作目录）：

- **`peak.xlsx`**：人工编辑用，**SLOT 子状态/动作列带 Excel 下拉**（子状态：低谷/平段/高峰/尖峰；动作：不充不放/充电/放电）。单 Sheet「参数」，含 GLOBAL / DATE / BLOCK / SLOT 四个区。由 `gen_peak_xlsx.ps1` 生成（纯 PowerShell + .NET 构造 OOXML，**无需 Python/Excel**）。
- **`peak.csv`**：设备导入用，**UTF-8 BOM** 纯文本，由 `xlsx_to_csv.ps1` 从 `peak.xlsx` 转换得到；也可直接手工编辑。

### 3.1 四段格式（GLOBAL / DATE / BLOCK / SLOT）

- **`GLOBAL`**：`GLOBAL,name,value`（enable / safe_soc / safe_volt / price_peak / price_high / price_flat / price_valley / active_sched）。
- **`DATE`**：`DATE,s,startMMDD,endMMDD`，`startMMDD/endMMDD` 为 **4 位 MMDD**（如 `0101`）；设备解析器按 MM/DD 拆分后打包为 `(月<<8)|日`。5 张表各一行。
- **`BLOCK`**（保留，整段批量预填）：`BLOCK,s,startH,endH,substate,action` —— 对 `s` 号表、小时 `startH..endH`（含）的**每一刻 4 个 15 分钟段**统一应用。
- **`SLOT`**（逐时精细覆盖，24 行网格）：`SLOT,s,h, q0sub,q0act, q1sub,q1act, q2sub,q2act, q3sub,q3act`。
  - **可选 + 默认值**：某段 `子状态` 单元格为空 → 默认 **低谷(0)**；`动作` 单元格为空 → 默认 **充电(1)**。
  - **整行全空 → 不写该行**，继承 `BLOCK`（转换器 `xlsx_to_csv.ps1` 自动跳过全空 SLOT 行）。
  - 子状态关键字：`低谷 / 平段 / 高峰 / 尖峰`；动作关键字：`不充不放 / 充电 / 放电`。

枚举/单位：`substate` 0=低谷/1=平段/2=高峰/3=尖峰；`action` 0=不充不放/1=充电/2=放电。`safe_soc`(%)、`safe_volt`(0.01V)、`price_*`(分/kWh)、`startH/endH`(0~23)、`h`(0~23)、`q`(0~3)。

### 3.2 示例（peak.csv 节选）

```csv
GLOBAL,enable,1
GLOBAL,safe_soc,50
GLOBAL,safe_volt,4600
GLOBAL,price_peak,120
GLOBAL,price_high,90
GLOBAL,price_flat,60
GLOBAL,price_valley,30
GLOBAL,active_sched,0

DATE,0,0101,1231

BLOCK,0,0,5,0,1
BLOCK,0,6,18,1,0
BLOCK,0,19,20,2,2
BLOCK,0,21,23,1,0
BLOCK,1,0,23,0,0
BLOCK,2,0,23,0,0
BLOCK,3,0,23,0,0
BLOCK,4,0,23,0,0

SLOT,0,0,低谷,充电,低谷,充电,平段,不充不放,平段,不充不放
```

### 3.3 编码

- `peak.csv` 必须保存为**带 BOM 的 UTF-8**（否则 Excel 打开中文会乱码；设备解析器跳过 BOM 再按行解析）。
- `peak.xlsx` 用 Excel 编辑即可，下拉避免手误填值。

## 四、设备固件改动（待实现）

新增 `User/PeakCsvImport.cpp/.h`：

- `int ImportPeakParamsFromUsbCsv(const char *path = "0:/peak.csv")`
  - `f_open(path, FA_READ)` → 跳过开头 BOM(EF BB BF) → 循环 `f_gets(line, ...)` 逐行解析；
  - 按 `GLOBAL/DATE/BLOCK/SLOT` 段标识分发；`SLOT` 逐段解析，空子状态补 `低谷(0)`、空动作补 `充电(1)`，全空行忽略（继承 BLOCK）；
  - 中文关键字按 **UTF-8 字节序列**比对（不依赖 GBK 字面量）；
  - 解析失败行计数，成功/失败行数经串口打印（`[PeakCSV] import ok=N fail=M`）；
  - **所有缓冲（line[256]、FIL、FATFS）用 `static`**，照搬现有导出经验避免 USB_Task 栈溢出（历史 HardFault 教训）。
- 导入后：内存缓存已由 Set 接口更新；写一条 `paraOpLog` 操作日志；可选——导入前对 `parafatPeak` 调一次 reformat 压实（避免每次全量追加、约 3~4 次导入触发整页擦除）。

触发方式（待定，建议都做）：

- **菜单触发（主）**：在 `U盘导出选择` 子菜单（`pUsbExportMenu`）下加项"U盘导入错峰参数"，选中且 U 盘已挂载时调用导入；
- **插入自动（辅，可选）**：在 USB 状态机 `WRITEFILE` 之后检测 `0:/peak.csv` 存在则自动导入。

## 五、PC 侧工具（已就绪）

环境无 Python，改用系统自带 **PowerShell + .NET**（无需安装）实现：

- **`gen_peak_xlsx.ps1`**：生成 `peak.xlsx` 模板（SLOT 子状态/动作列带数据校验下拉）。脚本含中文，需以 **UTF-8 BOM** 保存（已处理过）。
- **`xlsx_to_csv.ps1`**：读取 `peak.xlsx` → 输出设备用 `peak.csv`（UTF-8 BOM）。规则：GLOBAL/DATE/BLOCK 原样透传；SLOT 仅输出非全空的行，空单元格留给设备解析器填默认（低谷/充电）。

> 工作流：Excel 编辑 `peak.xlsx`（下拉选值）→ 运行 `xlsx_to_csv.ps1` → 把 `peak.csv` 拷到 U 盘根目录 → 设备插入 U 盘导入。
> 也可跳过 xlsx，直接手工编辑 `peak.csv`（保持 UTF-8 BOM）。

## 六、Flash 落点确认（无需改布局）

- 目标页 `0x08081000` 已在 `SCT/app.sct` 标注"预留给错峰独立参数，勿放代码"，`parafatPeak` 已在此页工作；
- 与现有导出共用 U 盘 FatFS 挂载，不新增 USB 驱动，**不改动 Flash 物理布局**。

## 七、注意事项（历史坑）

- `f_open` 直接用 USB 状态机已挂载的全局 `fatfs`，**不要再 `f_mount`**（否则 Export FAILED code=-1，旧坑）；
- `peak.csv` 数据行含中文关键字（低谷/平段…），文件为 **UTF-8 BOM**；设备解析器按 **UTF-8 字节** 比对关键字（在 `PeakCsvImport.cpp` 中用 UTF-8 字节序列，不依赖 GBK 字面量），避免 GBK 源文件中文串与文件 UTF-8 字节不匹配；
- 修改源文件遵守 GBK 编辑规范（先 `iconv` 转 UTF-8 再转回），不破坏中文注释；
- 多次全量导入会追加记录、磨损 Flash，建议加"导入前 reformat"开关。

## 八、状态与待办

已确认 / 完成：

- CSV 风格：命名列友好格式 + `BLOCK` 批量 + `SLOT` 逐时网格（子状态默认低谷、动作默认充电）。✅
- `BLOCK` 保留。✅
- PC 侧 `peak.xlsx`（带下拉）/ `peak.csv` / 两个 PowerShell 脚本已生成。✅

待实现（需确认后再写固件代码）：

1. **设备解析器** `User/PeakCsvImport.cpp/.h`：读 U 盘 `peak.csv` → 调 `gPeakShaving` Set 接口落盘（含 UTF-8 中文关键字比对、BOM 跳过、SLOT 默认值填充、全空行继承 BLOCK）。
2. **触发器**：仅菜单手动触发，还是插入 U 盘时自动检测 `peak.csv` 导入？
3. （可选）导入前对 `parafatPeak` 调 reformat 压实，减少 Flash 磨损。
