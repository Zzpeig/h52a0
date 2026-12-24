# =============================================================================
#  SnmpPoll.ps1 - SNMP data polling tool for H52A0 monitor (GD32F470 + W5500)
#                 shell around the C# core SnmpCore.cs (compiled by Add-Type)
#
#  OID layout (verified on hardware):
#    scalar : 1.3.6.1.4.1.61739.<branch>.1.1.<leaf>            (11 sub-ids)
#    table  : 1.3.6.1.4.1.61739.<branch>.1.1.<col>.<row>       (12 sub-ids)
#    branch : 1=Ident 2=System 3=Battery 4=Input 5=Temp 8=Rectifier 9=PV 10=Alarm
#    read community "public" (GET).
#
#  Modes:
#    (default)          non-stop soft polling: one compact status line per round
#    -Once              one detailed poll
#    -Burst N           diagnostic: N back-to-back vs N sequential, then exit
#    -V3                poll over SNMPv3 instead of v1/v2c (REQUIRED for the
#                       H52A0 / GD32F470 firmware).  The crypto core is lifted
#                       out of SnmpV3Probe.ps1 and compiled ONCE, in-process;
#                       every point then prints live progress.  A full 66-point
#                       round takes ~10-20 s (the old "one child process per
#                       point" way recompiled C# each time: 1.18 s/pt = ~80 s
#                       of a frozen-looking window).
#  Examples:
#    powershell -ExecutionPolicy Bypass -File SnmpPoll.ps1
#    powershell -ExecutionPolicy Bypass -File SnmpPoll.ps1 -Branches 2,4,5 -IntervalSec 0
#    powershell -ExecutionPolicy Bypass -File SnmpPoll.ps1 -IntervalSec 1 -TableEvery 5 -Csv snmp_log.csv
#    powershell -ExecutionPolicy Bypass -File SnmpPoll.ps1 -V3 -Once -Branches 1,2
#
#  NOTE: this file is saved as UTF-8 *with BOM*, so PowerShell 5.1 reads the
#        Chinese notices below correctly (a BOM-less .ps1 is read as ANSI).
#        Requires SnmpCore.cs in the same folder (compiled at run time).
#
#  !! IMPORTANT -- the H52A0 / GD32F470 firmware serves SNMPv3 ONLY !!
#     v1/v2c requests are silently DROPPED (no reply at all) -- see
#     SNMP修改总结.md item 2.  So on that device:
#         with -V3    : WORKS (in-process engine from SnmpV3Probe.ps1) <-- use this
#         without -V3 : EVERY point reads "NO-REPLY" (the device is fine!)
#     Other v3 helpers: tools\SnmpWdgHealthPoll.ps1 (watchdog health poll),
#                       tools\SnmpV3Probe.ps1       (single-OID GET)
# =============================================================================
param(
    [string]$Device   = '192.168.12.112',
    [int]   $Port     = 161,
    [string]$Community= 'public',
    [int]   $Version  = 1,          # 1 = SNMPv2c, 0 = SNMPv1
    [switch]$Once,                  # single round only
    [switch]$Continuous,            # accepted for compatibility (it is the default)
    [int]   $IntervalSec = 1,       # gap between rounds
    [int]   $Rounds   = 0,          # 0 = endless
    [int]   $Rows     = 2,          # table rows to poll (1..16)
    [switch]$AllRows,
    [int]   $TimeoutMs = 250,       # per-item reply timeout (device LAN tick is 5ms now; per-item latency ~8-15ms)
    [int]   $Retries   = 1,         # extra attempts for items that did not reply
    [int]   $TableEvery= 1,         # poll table branches (8/9/10) only every Nth round
    [int]   $Burst    = 0,          # diagnostic: N back-to-back requests then N replies, then exit
    [string]$Branches = 'all',      # 'all' or e.g. '2,4,10'
    [switch]$Full,                  # Continuous mode: print detailed block each round
    [switch]$Quiet,                 # print nothing (only CSV)
    [string]$Csv      = '',
    # ---- SNMPv3 mode ---------------------------------------------------------
    # 本设备（H52A0 / GD32F470）只服务 v3 ⇒ 用 -V3 经 SnmpV3Probe.ps1 逐点读。
    # 该模式【不加载、不使用 SnmpCore.cs】，v1/v2c 老路径完全不受影响。
    [switch]$V3,
    [string]$V3User    = 'admin',
    [string]$V3AuthPwd = '123456abcdef',
    [string]$V3PrivPwd = '123456abcdef',
    [int]   $V3TimeoutMs = 4000     # 只有"收不到回复"时才等这么久；正常一个点约 50~200 ms
)
$ErrorActionPreference = 'Continue'
if ($AllRows) { $Rows = 16 }

# --------------------------------------------------- v3 mode: locate the probe
$v3Probe = Join-Path $PSScriptRoot 'SnmpV3Probe.ps1'
if ($V3) {
    if (-not (Test-Path $v3Probe)) {
        Write-Output ("[ERROR] -V3 needs SnmpV3Probe.ps1 in the same folder : " + $v3Probe)
        exit 2
    }
    $core = $null                       # v3 模式完全不碰 SnmpCore.cs
} else {
    # ---------------------------------------------------------- load C# core
    $corePath = Join-Path $PSScriptRoot 'SnmpCore.cs'
    if (-not (Test-Path $corePath)) {
        Write-Output ("[ERROR] SnmpCore.cs not found next to SnmpPoll.ps1 : " + $corePath)
        Write-Output "        (for SNMPv3 devices add -V3 : uses SnmpV3Probe.ps1 instead)"
        exit 1
    }
    Add-Type -Path $corePath

    $core = New-Object SnmpCore
    if (-not $core.Open($Device, $Port, $TimeoutMs, $Retries, $Version, $Community)) {
        Write-Output ("[ERROR] cannot open UDP link to {0}:{1}" -f $Device, $Port)
        exit 1
    }
}

# ------------------------------- v3-only device notice -----------------------
# H52A0 / GD32F470 固件【只服务 SNMPv3】：v1/v2c 请求会被静默丢弃（不回包）。
# 若用本脚本（v1/v2c）去读它，所有点都会是 NO-REPLY —— 那不是掉线、不是掉电。
if ($V3 -and -not $Quiet) {
    Write-Output ''
    Write-Output '=== SNMPv3 mode (-V3) - in-process engine (core lifted from SnmpV3Probe.ps1) ==='
    Write-Output ('    device={0}   user={1}   timeout={2}ms/point' -f $Device, $V3User, $V3TimeoutMs)
    Write-Output '    NOTE: engine discovery runs ONCE, then one compact exchange per point.'
    Write-Output '          Live progress is printed below => the window must NOT look frozen.'
    Write-Output '          Ctrl+C stops it.  Narrow the scope with -Branches if you like,'
    Write-Output '          e.g.   -V3 -Once -Branches 1,2'
    Write-Output ''
}

if (-not $V3 -and -not $Quiet) {
    Write-Output ''
    Write-Output '==============================================================='
    Write-Output '  [!] 本设备只支持 SNMPv3 / This device serves SNMPv3 ONLY'
    Write-Output '      v1/v2c 请求会被【静默丢弃、不回包】'
    Write-Output '      => 下面所有点都会显示 NO-REPLY（设备其实是正常的！）'
    Write-Output '      (v1/v2c requests are silently dropped => all points NO-REPLY)'
    Write-Output '      => 请加 -V3 重跑 / add -V3, or use:'
    Write-Output '           tools\SnmpWdgHealthPoll.ps1   看门狗巡检 / watchdog poll'
    Write-Output '           tools\SnmpV3Probe.ps1         单点读取 / single OID GET'
    Write-Output '==============================================================='
    Write-Output ''
}

# ------------------------------------------------------------------ OID map
$P = '1.3.6.1.4.1.61739'
function Scalar-Oid([int]$b, [int]$leaf)       { return "$P.$b.1.1.$leaf" }
function Table-Oid ([int]$b, [int]$c, [int]$r) { return "$P.$b.1.1.$c.$r" }

$BR = @{ 1='Ident'; 2='System'; 3='Battery'; 4='Input'; 5='Temp'; 6='SnmpDiag'; 8='Rectifier'; 9='PV'; 10='Alarm' }
$LEAF = @{
    1  = @('model','version','site','proto','flag')
    2  = @('reserved','battVolt','loadCurr','battCurrTotal','battStatus','soc')
    3  = @('iTotal','i1','i2','cap1','cap2','floatVolt','equalVolt','autoEqualEn',
           'enterEqCurThd','exitEqCurThd','exitEqDelay','maxEqTime','floatLockTime','testVolt','testPeriod')
    4  = @('Vac1','Vac2','Vac3')
    5  = @('t1','t2','t3','t4','t5')
    6  = @('vbLenMismatch')
}
$COL = @{
    8  = @('addr','Va','Vo','Io','Pin','Temp','onoff')
    9  = @('addr','Va','Vo','Io','Pin','Temp','onoff')
    10 = @('idx','text')
}
$want = if ($Branches -eq 'all') { @(1,2,3,4,5,8,9,10) } else { $Branches.Split(',') | ForEach-Object { [int]$_.Trim() } }
$items = @()
foreach ($b in $want) {
    if (-not $BR.ContainsKey($b)) { continue }
    if ($LEAF.ContainsKey($b)) {
        $names = $LEAF[$b]
        for ($i = 1; $i -le $names.Count; $i++) {
            $items += @{ key = "$($BR[$b]).$($names[$i-1])"; oid = (Scalar-Oid $b $i) }
        }
    }
    if ($COL.ContainsKey($b)) {
        $names = $COL[$b]
        for ($r = 1; $r -le $Rows; $r++) {
            for ($c = 1; $c -le $names.Count; $c++) {
                $items += @{ key = "$($BR[$b]).r$r.$($names[$c-1])"; oid = (Table-Oid $b $c $r) }
            }
        }
    }
}
# say the work volume up front -- v3 is point-by-point, so a big scope is slow
if ($V3 -and -not $Quiet) {
    Write-Output ('    scope: {0} points   (live progress below; Ctrl+C to stop)' -f $items.Count)
    Write-Output ''
}

$SHOW = @('System.battVolt','System.loadCurr','System.soc','Input.Vac1','Temp.t1',
          'Rectifier.r1.Vo','Rectifier.r1.Io','PV.r1.Vo','PV.r1.Io','Alarm.r1.text')

# ------------------------------------------------------------- burst mode
if ($Burst -gt 0) {
    if ($V3) {
        Write-Output '[-Burst] is a v1/v2c timing test (SnmpCore based) - not available with -V3.'
        return
    }
    $dev = 0.0; $tool = 0.0
    $txt = $core.Burst($Burst, (Scalar-Oid 5 1), [ref]$dev, [ref]$tool)
    Write-Output $txt.TrimEnd()
    $core.Close()
    return
}

# ------------------------------------------------- v3 engine (in-process, once)
# WHY: the old code spawned a NEW powershell.exe for EVERY point, and each child
#      had to re-compile the C# crypto core (Add-Type) and redo engine discovery
#      -- measured 1.18 s/point, so a 66-point round sat silent for ~80 s and
#      looked exactly like a hang.
# HERE: the C# source is NOT duplicated -- it is lifted out of SnmpV3Probe.ps1 at
#       run time (the crypto stays single-sourced there), compiled ONCE, the
#       engine is discovered ONCE, and each point is one plain exchange.
#       engineTime is re-based on our own clock, otherwise a long round would
#       drift out of the firmware's time window; a REPORT re-discovers once.
$script:V3Ok    = $false
$script:V3Eid   = $null
$script:V3Boots = 0
$script:V3Time0 = 0
$script:V3Time  = 0
$script:V3T0    = $null
$script:V3MsgId = 0

function Send-V3Raw([byte[]]$msg) {
    $udp = New-Object System.Net.Sockets.UdpClient
    $udp.Client.ReceiveTimeout = $V3TimeoutMs
    $udp.Connect($Device, $Port)
    [void]$udp.Send($msg, $msg.Length)
    try {
        $ep = New-Object System.Net.IPEndPoint([System.Net.IPAddress]::Any, 0)
        return $udp.Receive([ref]$ep)
    } catch { return $null } finally { $udp.Close() }
}

function Initialize-V3 {
    if ($script:V3Ok) { return $true }
    try {
        if (-not ('V3' -as [type])) {
            $src = Get-Content -Raw -LiteralPath $v3Probe
            $m = [regex]::Match($src, "(?s)\`$cs\s*=\s*@'\r?\n(.*?)\r?\n'@")
            if (-not $m.Success) { throw 'cannot lift the C# core out of SnmpV3Probe.ps1' }
            Add-Type -TypeDefinition $m.Groups[1].Value -Language CSharp -ErrorAction Stop
        }
        $script:V3MsgId = Get-Random -Minimum 1000 -Maximum 60000
        $rx = Send-V3Raw ([V3]::BuildDiscovery($script:V3MsgId))
        if (-not $rx) { throw 'no discovery reply (device off / wrong IP / v1-v2c-only device?)' }
        $boots = 0; $time = 0; $eidHex = ''
        $st = [V3]::ParseEngine([V3]::Hex($rx), [ref]$boots, [ref]$time, [ref]$eidHex)
        if ($st -ne 'ok' -or $eidHex -eq '') { throw ('bad discovery reply: ' + $st) }
        $script:V3Eid   = [V3]::Unhex($eidHex)
        $script:V3Boots = $boots
        $script:V3Time0 = $time
        $script:V3Time  = $time
        $script:V3T0    = Get-Date
        $script:V3Ok    = $true
        if (-not $Quiet) { Write-Host ('    engine: engineID={0}  boots={1}  time={2}' -f $eidHex, $boots, $time) }
        return $true
    } catch {
        if (-not $Quiet) {
            Write-Host ('    [warn] in-process v3 engine unavailable: {0}' -f $_.Exception.Message)
            Write-Host '    [warn] falling back to ONE PROCESS PER POINT -- ~1 s/point (slow, but correct)'
        }
        return $false
    }
}

function Get-V3Value([string]$oid) {
    # ---- fallback: the old slow path (one child process per point) ----
    if (-not $script:V3Ok) {
        $o = (& powershell -NoProfile -ExecutionPolicy Bypass -File $v3Probe `
                -Device $Device -User $V3User -AuthPwd $V3AuthPwd -PrivPwd $V3PrivPwd `
                -Oid $oid -TimeoutMs $V3TimeoutMs 2>&1 | Out-String)
        if ($o -match [regex]::Escape($oid) + '\s*=\s*(.+?)\s*(\[dbg|\r|\n|$)') { return $Matches[1].Trim() }
        return 'NO-REPLY'
    }
    # ---- in-process path ----
    for ($try = 1; $try -le 2; $try++) {
        $script:V3Time = $script:V3Time0 + [int]((Get-Date) - $script:V3T0).TotalSeconds
        $script:V3MsgId++
        $dbg = ''
        $req = [V3]::BuildRequest($script:V3MsgId, $script:V3Eid, $script:V3Boots, $script:V3Time,
                                  $V3User, $V3AuthPwd, $V3PrivPwd, $true, $true, $oid, $true, $false,
                                  -1, '', [ref]$dbg)
        $rx = Send-V3Raw $req
        if (-not $rx) { return 'NO-REPLY' }
        $d2 = ''
        $dec = [V3]::DecryptReply([V3]::Hex($rx), $V3PrivPwd, $true, [ref]$d2)
        if ($dec -match 'pdu=REPORT') {
            # stale engineID / notInTimeWindow -> re-discover once, then retry this point
            if ($try -eq 1) {
                $script:V3Ok = $false
                [void](Initialize-V3)
                if ($script:V3Ok) { continue }
            }
            return 'NO-REPLY'
        }
        # anchor on the OID: the decoded body starts with "pdu=GetResponse ...", so a
        # bare '=' pattern would swallow the whole line (leading 'pdu=' wins the match).
        if ($dec -match [regex]::Escape($oid) + '\s*=\s*(.+?)\s*(\[dbg|\r|\n|$)') { return $Matches[1].Trim() }
        return 'NO-REPLY'
    }
    return 'NO-REPLY'
}

# ------------------------------------------------------------------ rounds
function Invoke-Round([int]$round) {
    $res = [ordered]@{}
    $bad = 0
    $skipTables = ($TableEvery -gt 1) -and (($round % $TableEvery) -ne 0)
    $base = 0x2000 + (($round * 97) % 0x5000)
    $live = @()
    foreach ($it in $items) {
        if ($skipTables -and ($it.key -match '\.r\d+\.')) { continue }
        $live += $it
    }
    $n = $live.Count
    $idx = 0
    foreach ($it in $live) {
        $idx++
        # v3 = one exchange per point => print where we are, or the window looks frozen
        if ($V3 -and -not $Quiet) { Write-Host -NoNewline ('  [{0,3}/{1}] {2,-26} ' -f $idx, $n, $it.key) }
        if ($V3) {
            $psw = [System.Diagnostics.Stopwatch]::StartNew()
            $v = Get-V3Value $it.oid
            $psw.Stop()
        } else {
            $v = $core.Get($it.oid, $base + $idx)
        }
        $res[$it.key] = $v
        if ($v -eq 'NO-REPLY') { $bad++ }
        if ($V3 -and -not $Quiet) { Write-Host ('= {0,-20} ({1,5} ms)' -f $v, $psw.ElapsedMilliseconds) }
    }
    return @{ res = $res; bad = $bad }
}
function Show-Full($res, [datetime]$t) {
    Write-Output ('=== {0} ({1}) ===' -f $t.ToString('HH:mm:ss'), $Device)
    $group = ''
    foreach ($k in $res.Keys) {
        $g = $k.Split('.')[0]
        if ($g -ne $group) { $group = $g; Write-Output ("[{0}]" -f $group) }
        Write-Output ('    {0,-16} = {1}' -f ($k.Split('.',2))[1], $res[$k])
    }
}
function Show-Compact($res, [datetime]$t, [int]$round, [int]$bad, [int]$ms) {
    $parts = @()
    foreach ($k in $SHOW) { if ($res.Contains($k)) { $parts += ('{0}={1}' -f ($k.Split('.',2))[1], $res[$k]) } }
    Write-Output ('{0} #{1,-5} bad={2,-3} t={3,5}ms  {4}' -f $t.ToString('HH:mm:ss'), $round, $bad, $ms, ($parts -join '  '))
}

# ---- v3: bring the in-process engine up ONCE (C# compile + engine discovery) --
if ($V3) { [void](Initialize-V3) }

$round = 0; $csvHdr = $false; $badRun = 0
try {
    while ($true) {
        $round++
        $t = Get-Date
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        $r = Invoke-Round $round
        $roundMs = [int]$sw.ElapsedMilliseconds

        if ($Csv -ne '') {
            if (-not $csvHdr) {
                Set-Content -Path $Csv -Value ('time,' + (($items | ForEach-Object { $_.key }) -join ',')) -Encoding UTF8
                $csvHdr = $true
            }
            $cells = @()
            foreach ($it in $items) {
                $vv = if ($r.res.Contains($it.key)) { $r.res[$it.key] } else { '' }
                $cells += '"' + ($vv -replace '"','""') + '"'
            }
            Add-Content -Path $Csv -Value ($t.ToString('yyyy-MM-dd HH:mm:ss') + ',' + ($cells -join ',')) -Encoding UTF8
        }

        if (-not $Quiet) {
            if ((-not $Once) -and (-not $Full)) { Show-Compact $r.res $t $round $r.bad $roundMs } else { Show-Full $r.res $t }
            if ($Once) { Write-Output ('    -- items={0} no-reply={1}' -f $r.res.Count, $r.bad) }
        }
        if ($r.bad -gt 0) {
            $badRun++
            # 全部点都 NO-REPLY 时，最常见的真因就是"设备只服务 v3"（v1/v2c 被静默丢弃）
            # —— 连 -Once 单轮也会立刻给出这个解释，避免误判成掉线/掉电。
            $allBad = ($r.bad -eq $r.res.Count)
            if (-not $Quiet) {
                if ($allBad -and -not $V3) {
                    Write-Output '!!! 全部点 NO-REPLY / ALL points NO-REPLY !!!'
                    Write-Output '!!! 本设备只支持 SNMPv3：v1/v2c 被静默丢弃 => 不是掉线、不是掉电、不是 IP 错 !!!'
                    Write-Output '    This firmware answers SNMPv3 only. Add -V3 to poll it, or use:'
                    Write-Output '      tools\SnmpWdgHealthPoll.ps1   (SNMPv3, watchdog health poll)'
                    Write-Output '      tools\SnmpV3Probe.ps1         (SNMPv3, single OID GET)'
                } elseif ($allBad -and $V3) {
                    Write-Output '!!! 全部点 NO-REPLY（v3 模式）/ ALL points NO-REPLY in SNMPv3 mode !!!'
                    Write-Output '!!! 查：设备电源 / 网线 / IP / 以及 v3 用户名与密码 !!!'
                    Write-Output '    (v3 mode: check device power / cable / IP / v3 user+passwords)'
                } elseif ($badRun -eq 3) {
                    Write-Output '!!! repeated NO-REPLY: check cable / device power / IP !!!'
                }
            }
        } else { $badRun = 0 }

        if ($Rounds -gt 0 -and $round -ge $Rounds) { break }
        if ($Once) { break }
        if ($IntervalSec -gt 0) { Start-Sleep -Seconds $IntervalSec }
    }
} finally {
    if ($null -ne $core) { $core.Close() }
}
