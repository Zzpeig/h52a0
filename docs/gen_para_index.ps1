# ============================================================================
# 生成「参数 ID 读写代码位置索引」→ PARA_ID_INDEX.md（与本脚本同目录）
#
# 用法（在工程根目录）：
#     powershell -ExecutionPolicy Bypass -File docs\gen_para_index.ps1
#
# 说明：
#   - 纯离线扫描，不修改任何源码，仅重写同目录的 PARA_ID_INDEX.md
#   - 排除未参与编译的 *_m.* 备份文件，以及 docs 目录自身
#   - 主域/错峰域按宏名精确匹配统计；配电域为 PduParaId() 运行时计算，单独说明
#   - 注意：本脚本含中文，已在写入时加 UTF-8 BOM，请勿用 ANSI 另存
# ============================================================================

$ErrorActionPreference = 'Stop'

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$root      = Split-Path -Parent $scriptDir
$out       = Join-Path $scriptDir 'PARA_ID_INDEX.md'
$sep       = [IO.Path]::DirectorySeparatorChar

Write-Host "[1/4] 扫描源码调用点 ..."
$src = Get-ChildItem $root -Recurse -Include *.c,*.cpp,*.h |
       Where-Object { $_.Name -notlike '*_m.*' -and
                      $_.FullName -notlike "*${sep}docs${sep}*" }

$calls = New-Object System.Collections.ArrayList
foreach ($f in $src) {
    $n = 0
    foreach ($l in [IO.File]::ReadAllLines($f.FullName)) {
        $n++
        if ($l -match 'setPara\(|getPara\(|paraOpLog_Write\(') {
            [void]$calls.Add([pscustomobject]@{ F = $f.Name; N = $n; L = $l })
        }
    }
}
Write-Host ("      扫到 {0} 个调用点（{1} 个文件）" -f $calls.Count, $src.Count)

Write-Host "[2/4] 解析参数宏定义 ..."
$main = Select-String -Path (Join-Path $root 'User\allpara.h') `
                      -Pattern '^#define\s+([A-Za-z_]\w*)\s+([0-9]+)' |
        ForEach-Object { [pscustomobject]@{ Name = $_.Matches[0].Groups[1].Value
                                            Id   = [int]$_.Matches[0].Groups[2].Value } }
$peak = Select-String -Path (Join-Path $root 'User\PeakShavingManager.h') `
                      -Pattern '^#define\s+(PEAK_PARA_[A-Z_0-9]+)\s+([0-9]+)' |
        ForEach-Object { [pscustomobject]@{ Name = $_.Matches[0].Groups[1].Value
                                            Id   = [int]$_.Matches[0].Groups[2].Value } }
Write-Host ("      主域 {0} 个 / 错峰域 {1} 个" -f $main.Count, $peak.Count)

function Get-HitText($hits) {
    if ($hits.Count -eq 0)  { return '-' }
    if ($hits.Count -le 4)  { return ($hits -join ', ') }
    return (($hits[0..3] -join ', ') + ' ...(+' + ($hits.Count - 4) + ')')
}

function Get-CallHits($name, $kind) {
    $pat = $kind + '\(\s*' + $name + '\s*[,)]'
    return @($calls | Where-Object { $_.L -match $pat } | ForEach-Object { $_.F + ':' + $_.N })
}

Write-Host "[3/4] 生成 Markdown ..."
$md = New-Object System.Collections.ArrayList

[void]$md.Add('# 参数 ID 读写代码位置索引')
[void]$md.Add('')
[void]$md.Add('> 本文件由同目录 `gen_para_index.ps1` **自动生成**，请勿手工编辑。')
[void]$md.Add('> 生成方式：全仓扫描 `setPara` / `getPara` / `paraOpLog_Write` 调用点（已排除未编译的 `*_m.*` 备份文件）；每项最多列 4 处，超出以 `...(+N)` 省略。')
[void]$md.Add('> 行号为生成时刻快照，源码改动后请重新运行脚本刷新。')
[void]$md.Add('> 配套文档：`PARA_ID_LIST.md`（参数 ID 清单，同目录）')
[void]$md.Add('>')
[void]$md.Add('> 刷新命令（工程根目录执行）：')
[void]$md.Add('>')
[void]$md.Add('> ```powershell')
[void]$md.Add('> powershell -ExecutionPolicy Bypass -File docs\gen_para_list.ps1    # 刷新数据表')
[void]$md.Add('> powershell -ExecutionPolicy Bypass -File docs\gen_para_index.ps1   # 刷新读写索引')
[void]$md.Add('> ```')
[void]$md.Add('')

# ---- 8.1 主参数域 ----
[void]$md.Add('## 8.1 主参数域 parafat（ID 1~138）')
[void]$md.Add('')
[void]$md.Add('> 特别注意 ID 3/4/7/8/13/14/17/18/19/20 —— 它们**有读写调用（`FunCallBacK.cpp`）但未注册**，')
[void]$md.Add('> 实际 `getPara` 恒失败、`setPara` 永不执行（静默失效），详见 `PARA_ID_LIST.md` 第 5 节问题 #1。')
[void]$md.Add('>')
[void]$md.Add('> ⚠️ **本表只反映「宏名直接出现在调用点」的情形**。以下参数通过**数组或 ID 算术偏移**间接访问，本表会显示为 `-`，不代表无读写：')
[void]$md.Add('> - 下电参数 `DO_DOWN_CH*_PARA1~7`：经 `ChannelParamTable[通道][0~6]` 表 + `DoConfig.cpp` 的 `p[pIdx]` 访问')
[void]$md.Add('> - 干接点规则 `DRY_CONTACT_RULE0~15`：`DRY_CONTACT_RULE0 + rule`（`MenuActive.cpp`）')
[void]$md.Add('> - 干接点电平 `DRY_CONTACT_LVL0~4`：`DRY_CONTACT_LVL0 + ch`（`MenuActive.cpp`）')
[void]$md.Add('> - 厂家名称 `SYS_FACTORY_NAME0~4`：`SYS_FACTORY_NAME0 + g`（`InitAllFunAndPara.cpp`）')
[void]$md.Add('> - 错峰电价 `PEAK_PARA_PRICE_*`：`PEAK_PARA_PRICE_PEAK + i`（`PeakShavingManager.cpp`）')
[void]$md.Add('')
[void]$md.Add('| ID | 宏 | 写入 `setPara` | 读取 `getPara` | 手写日志 `paraOpLog_Write` |')
[void]$md.Add('|---|---|---|---|---|')
foreach ($m in ($main | Sort-Object Id)) {
    $w = Get-CallHits $m.Name 'setPara'
    $r = Get-CallHits $m.Name 'getPara'
    $g = Get-CallHits $m.Name 'paraOpLog_Write'
    [void]$md.Add('| ' + $m.Id + ' | ' + $m.Name + ' | ' + (Get-HitText $w) + ' | ' + (Get-HitText $r) + ' | ' + (Get-HitText $g) + ' |')
}
[void]$md.Add('')

# ---- 8.2 错峰域 ----
[void]$md.Add('## 8.2 错峰域 parafatPeak')
[void]$md.Add('')
[void]$md.Add('> 注：`PEAK_PARA_PRICE_PEAK`~`VALLEY`（ID 4~7）与时段表采用 **ID 算术偏移**访问，本表按宏名精确匹配无法捕获，实际读写见 `User/PeakShavingManager.cpp`：')
[void]$md.Add('> - 读电价：`:23` `uint16_t id = PEAK_PARA_PRICE_PEAK + i;`')
[void]$md.Add('> - 写电价：`:211` `parafatPeak.setPara(PEAK_PARA_PRICE_PEAK + idx, v, 0, 4);`')
[void]$md.Add('> - 时段表：`PEAK_SCHED_SLOT(s,h)` / `PEAK_SCHED_DATE(s)` 亦为宏函数形式（100 + s*25 + …）')
[void]$md.Add('')
[void]$md.Add('| ID | 宏 | 写入 `setPara` | 读取 `getPara` |')
[void]$md.Add('|---|---|---|---|')
foreach ($m in ($peak | Sort-Object Id)) {
    $w = Get-CallHits $m.Name 'setPara'
    $r = Get-CallHits $m.Name 'getPara'
    [void]$md.Add('| ' + $m.Id + ' | ' + $m.Name + ' | ' + (Get-HitText $w) + ' | ' + (Get-HitText $r) + ' |')
}
[void]$md.Add('')

# ---- 8.3 配电域 ----
[void]$md.Add('## 8.3 配电域 parafatPdu（12 路 × 15 槽，ID 由 `PduParaId(u, slot) = 1 + u*15 + slot` 运行时计算）')
[void]$md.Add('')
[void]$md.Add('- `User/PowerDistribution/PowerDistributionUnit.cpp`：字段级读写 flushByte / flushHalf / flushSlotQuiet / pduOpLog')
[void]$md.Add('- `User/PowerDistribution/PduParamDef.h`：15 个槽位与 ID 映射定义')
[void]$md.Add('- `User/InitAllFunAndPara.cpp`：12 路 × 15 槽注册')
[void]$md.Add('')

Write-Host "[4/4] 写入文件 ..."
$text = ($md -join "`r`n") + "`r`n"
[IO.File]::WriteAllText($out, $text, (New-Object System.Text.UTF8Encoding($false)))
Write-Host ("      完成：{0}（{1} 行）" -f $out, $md.Count)
