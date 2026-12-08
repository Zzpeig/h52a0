# ============================================================================
# 生成「参数 ID 数据表」→ PARA_ID_TABLE.md（与本脚本同目录）
#
# 用法（在工程根目录）：
#     powershell -ExecutionPolicy Bypass -File docs\gen_para_list.ps1
#
# 产出内容（全部自动提取，不修改任何源码）：
#   - 主参数域：ID / 宏 / 名称 / 注册类型 / 默认值 / 状态
#   - 错峰域  ：同上（时段表单独说明）
#   - 配电域  ：槽位说明
#   - 统计    ：宏定义数 / 已注册数 / 未注册清单 / 无读写清单 / 注册类型分布
#
# 数据来源：
#   - 宏定义与名称：User/allpara.h、User/PeakShavingManager.h 的行尾注释
#   - 注册类型与默认值：User/InitAllFunAndPara.cpp 的 increatePara(...)
#   - 是否被读写：全仓扫描 setPara/getPara
#
# 注意：本脚本含中文，已加 UTF-8 BOM，请勿用 ANSI 另存。
# ============================================================================

$ErrorActionPreference = 'Stop'

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$root      = Split-Path -Parent $scriptDir
$out       = Join-Path $scriptDir 'PARA_ID_TABLE.md'
$sep       = [IO.Path]::DirectorySeparatorChar

$encGb = [Text.Encoding]::GetEncoding('GB2312')   # 老文件（allpara.h / InitAllFunAndPara.cpp）
$encU8 = New-Object System.Text.UTF8Encoding($false)  # 新文件（PeakShavingManager.h）

function Read-Lines($path, $enc) {
    if (-not (Test-Path $path)) { return @() }
    return [IO.File]::ReadAllLines($path, $enc)
}

# ---- 1. 宏定义 + 名称 ----
Write-Host '[1/3] 解析宏定义 ...'
$mainDefs = New-Object System.Collections.ArrayList
foreach ($line in (Read-Lines (Join-Path $root 'User\allpara.h') $encGb)) {
    if ($line -match '^#define\s+([A-Za-z_]\w*)\s+([0-9]+)\s*(?://\s*(.*))?$') {
        [void]$mainDefs.Add([pscustomobject]@{
            Name = $Matches[1]; Id = [int]$Matches[2]
            Text = if ($Matches[3]) { $Matches[3].Trim() } else { '' } })
    }
}
$peakDefs = New-Object System.Collections.ArrayList
foreach ($line in (Read-Lines (Join-Path $root 'User\PeakShavingManager.h') $encU8)) {
    if ($line -match '^#define\s+(PEAK_PARA_[A-Z_0-9]+)\s+([0-9]+)\s*(?://\s*(.*))?$') {
        [void]$peakDefs.Add([pscustomobject]@{
            Name = $Matches[1]; Id = [int]$Matches[2]
            Text = if ($Matches[3]) { $Matches[3].Trim() } else { '' } })
    }
}
Write-Host ("      主域 {0} 个 / 错峰域 {1} 个" -f $mainDefs.Count, $peakDefs.Count)

# ---- 2. 注册信息（类型 + 默认值）----
Write-Host '[2/3] 解析注册信息 ...'
$regMap = @{}
foreach ($line in (Read-Lines (Join-Path $root 'User\InitAllFunAndPara.cpp') $encGb)) {
    if ($line -match 'increatePara\(\s*([A-Za-z_]\w*)\s*,\s*PARAM_TYPE_(\d)_BYTE\s*,\s*(.*)$') {
        $nm = $Matches[1]
        $ty = $Matches[2]
        $dv = ($Matches[3] -replace '//.*$', '').Trim()
        $dv = $dv -replace '\)\s*;?\s*$', ''
        $dv = $dv.Trim()
        if ($dv.Length -gt 34) { $dv = $dv.Substring(0, 34) + '...' }
        if (-not $regMap.ContainsKey($nm)) {
            $regMap[$nm] = [pscustomobject]@{ Type = ($ty + 'B'); Default = $dv }
        }
    }
}
Write-Host ("      已注册宏 {0} 个" -f $regMap.Count)

# ---- 3. 读写扫描（判有无调用点）----
Write-Host '[3/3] 组装 Markdown ...'

# ---- 4. 组装 Markdown ----
Write-Host '[3/3] 写入文件 ...'
$md = New-Object System.Collections.ArrayList
[void]$md.Add('# 参数 ID 数据表（自动生成）')
[void]$md.Add('')
[void]$md.Add('> 本文件由同目录 `gen_para_list.ps1` **自动生成**，请勿手工编辑。')
[void]$md.Add('> 名称取自 `allpara.h` / `PeakShavingManager.h` 的行尾注释；注册类型与默认值取自 `InitAllFunAndPara.cpp` 的 `increatePara(...)`（多行注册只取首行）。')
[void]$md.Add('> 状态列：`✅ 已注册` = 已注册；`⚠️ 未注册` = 有宏定义但无 `increatePara`（注意：未注册的参数即使代码在读写也会静默失效）。')
[void]$md.Add('> 「是否有读写」不在此表判断 —— 部分参数通过数组或 ID 算术偏移间接访问，文本扫描会误报为无读写；请查同目录 `PARA_ID_INDEX.md`。')
[void]$md.Add('> 架构分析、问题清单、改造优先级见同目录 `PARA_ID_LIST.md`；读写位置见 `PARA_ID_INDEX.md`。')
[void]$md.Add('>')
[void]$md.Add('> 刷新命令（工程根目录执行）：')
[void]$md.Add('>')
[void]$md.Add('> ```powershell')
[void]$md.Add('> powershell -ExecutionPolicy Bypass -File docs\gen_para_list.ps1    # 刷新数据表')
[void]$md.Add('> powershell -ExecutionPolicy Bypass -File docs\gen_para_index.ps1   # 刷新读写索引')
[void]$md.Add('> ```')
[void]$md.Add('')

$noReg = New-Object System.Collections.ArrayList

[void]$md.Add('## 1. 主参数域 parafat（ID 1~138）')
[void]$md.Add('')
[void]$md.Add('| ID | 宏 | 名称 | 注册类型 | 默认值 | 状态 |')
[void]$md.Add('|---|---|---|---|---|---|')
foreach ($m in ($mainDefs | Sort-Object Id)) {
    $st = '✅ 已注册'
    if (-not $regMap.ContainsKey($m.Name)) { $st = '⚠️ 未注册'; [void]$noReg.Add($m.Name + '(' + $m.Id + ')') }

    $ty = if ($regMap.ContainsKey($m.Name)) { $regMap[$m.Name].Type } else { '-' }
    $dv = if ($regMap.ContainsKey($m.Name)) { $regMap[$m.Name].Default } else { '-' }
    [void]$md.Add('| ' + $m.Id + ' | ' + $m.Name + ' | ' + ($m.Text -replace '\|', '/') + ' | ' + $ty + ' | ' + ($dv -replace '\|', '/') + ' | ' + $st + ' |')
}
[void]$md.Add('')

[void]$md.Add('## 2. 错峰域 parafatPeak')
[void]$md.Add('')
[void]$md.Add('| ID | 宏 | 名称 | 注册类型 | 默认值 | 状态 |')
[void]$md.Add('|---|---|---|---|---|---|')
foreach ($m in ($peakDefs | Sort-Object Id)) {
    $st = '✅ 已注册'
    if (-not $regMap.ContainsKey($m.Name)) { $st = '⚠️ 未注册'; [void]$noReg.Add($m.Name + '(' + $m.Id + ')') }

    $ty = if ($regMap.ContainsKey($m.Name)) { $regMap[$m.Name].Type } else { '-' }
    $dv = if ($regMap.ContainsKey($m.Name)) { $regMap[$m.Name].Default } else { '-' }
    [void]$md.Add('| ' + $m.Id + ' | ' + $m.Name + ' | ' + ($m.Text -replace '\|', '/') + ' | ' + $ty + ' | ' + ($dv -replace '\|', '/') + ' | ' + $st + ' |')
}
[void]$md.Add('')
[void]$md.Add('> 时段表：`PEAK_SCHED_SLOT(s,h) = 100 + s*25 + h`（s=0~4, h=0~23）、`PEAK_SCHED_DATE(s) = 100 + s*25 + 24`，')
[void]$md.Add('> 均为宏函数形式，共 5×25 = 125 个 ID（100~224），注册默认值 0 / 全年。')
[void]$md.Add('')

[void]$md.Add('## 3. 配电域 parafatPdu（12 路 × 15 槽 = 180 个 ID）')
[void]$md.Add('')
[void]$md.Add('`PduParaId(u, slot) = 1 + u*15 + slot`（u = 0~11，slot = 0~14）')
[void]$md.Add('')
[void]$md.Add('| 槽 | 内容 | 默认值 |')
[void]$md.Add('|---|---|---|')
[void]$md.Add('| A | 下电电压(高16) + 下电时间(低16) | 4700 / 120 |')
[void]$md.Add('| B | 4×1B：下电类型 / 上电授权 / 单元名称 / 下电使能 | 0x01010101 |')
[void]$md.Add('| C | 截止日期：年(高16) + 月(1B) + 日(1B) | 29991231 |')
[void]$md.Add('| D | 过流保护阈值(高16) + 恢复电压(低16) | 6300 / 5000 |')
[void]$md.Add('| G | 备电电量(高24) + 用途(低8) | (100<<8) |')
[void]$md.Add('| T0~T4 | 定时下电 5 段：使能1B + 起始11位 + 时长11位 | 0 |')
[void]$md.Add('| F0~F4 | 免责下电 5 段：同上 | 0 |')
[void]$md.Add('')

[void]$md.Add('## 3. 统计')
[void]$md.Add('')
[void]$md.Add('| 项 | 值 |')
[void]$md.Add('|---|---|')
[void]$md.Add('| 主域宏定义 | ' + $mainDefs.Count + ' |')
[void]$md.Add('| 错峰域宏定义 | ' + $peakDefs.Count + ' |')
[void]$md.Add('| 注册条目（含配电域循环） | ' + $regMap.Count + ' |')
$t4 = @($regMap.Values | Where-Object { $_.Type -eq '4B' }).Count
$t2 = @($regMap.Values | Where-Object { $_.Type -eq '2B' }).Count
$t1 = @($regMap.Values | Where-Object { $_.Type -eq '1B' }).Count
[void]$md.Add('| 注册类型 4B / 2B / 1B | ' + $t4 + ' / ' + $t2 + ' / ' + $t1 + ' |')
[void]$md.Add('| ⚠️ 定义了未注册 | ' + $noReg.Count + ' 个：' + ($noReg -join '、') + ' |')
[void]$md.Add('| 是否被读写 | 见同目录 `PARA_ID_INDEX.md`（注意其中数组/算术偏移访问的盲区说明） |')
[void]$md.Add('')

$text = ($md -join "`r`n") + "`r`n"
[IO.File]::WriteAllText($out, $text, $encU8)
Write-Host ("      完成：{0}（{1} 行）" -f $out, $md.Count)
