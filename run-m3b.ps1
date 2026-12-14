<#
  Холодный прогон диагностического драйвера WCN7850 / NCM865 (M3b и далее).
  Основано на build\RUN-MANUAL.md с правками: каталог скрипта, обход политики,
  проверка пакета и тестового режима, ожидание 60 с, автоматическая проверка gate,
  гарантированная остановка ETW, сводка этапов в файл.

  Положите файл в папку WCN7850 (рядом с build\ и clear-m2-marker.ps1).

  Прогон (после полного обесточивания ПК, в консоли администратора):
    powershell -ExecutionPolicy Bypass -File .\run-m3b.ps1 -Version 0.7.0.25

  Уже установленный пакет (проверка привязки, gate через restart-device):
    powershell -ExecutionPolicy Bypass -File .\run-m3b.ps1 -Version 0.7.0.25 -SkipInstall -PublishedInf oem48.inf

  Самопроверка вердикта gate по готовой XML (без устройства):
    powershell -ExecutionPolicy Bypass -File .\run-m3b.ps1 -GateSelfTest build\archive\wdi-0.7.0.25-m3b-manual-gate.xml

  Откат (после полного обесточивания):
    powershell -ExecutionPolicy Bypass -File .\run-m3b.ps1 -Rollback -PublishedInf oemNN.inf
#>
param(
    [string]$Version = '0.7.0.25',
    [string]$Stage = 'm3b',
    [int]$WaitSeconds = 60,
    [switch]$Rollback,
    [string]$PublishedInf = '',
    [string]$GateSelfTest = '',
    [switch]$SkipInstall,
    [switch]$Wpa,                 # M6 шаг 2 и далее: PMK из wpa-key.ps1, после прогона поиск PMK в трассе
    [ValidateRange(60,2400)][int]$LinkWindowSec,
    [ValidateSet('m7-11')][string]$Load,
    [string]$PingTarget = '',     # M5c3 шаг 3: один ping -n $PingCount с адреса адаптера; gateway = шлюз из DHCP
    [ValidateRange(1, 300)][int]$PingCount = 20   # 0.7.0.50: до 300; число запросов ping (успех считается от него)
)

$ErrorActionPreference = 'Stop'
$Id       = 'PCI\VEN_17CB&DEV_1107&SUBSYS_E0F7105B&REV_01\6&3468df22&0&00280011'
$Provider = '{4ABDEF0D-976F-4D38-B94E-2107E79413AC}'
$Marker   = 'HKLM:\SYSTEM\CurrentControlSet\Services\wcn7850\State\MhiColdTransferM2'
$Protected = @('oem47.inf', 'oem49.inf', 'oem50.inf', 'oem53.inf', 'oem58.inf', 'oem59.inf', 'oem60.inf', 'oem61.inf', 'oem62.inf', 'oem63.inf', 'oem65.inf', 'oem66.inf', 'oem67.inf', 'oem68.inf', 'oem69.inf', 'oem70.inf', 'oem71.inf', 'oem72.inf', 'oem73.inf', 'oem74.inf', 'oem75.inf', 'oem76.inf', 'oem77.inf', 'oem78.inf', 'oem79.inf', 'oem80.inf', 'oem81.inf', 'oem82.inf', 'oem83.inf', 'oem84.inf', 'oem85.inf', 'oem86.inf', 'oem87.inf', 'oem88.inf', 'oem89.inf', 'oem90.inf', 'oem91.inf')   # принятые 0.7.0.23, 0.7.0.26 (M3b), 0.7.0.27 (M4a), 0.7.0.30 (M4b), 0.7.0.31 (M4c), 0.7.0.32 (M4d1), 0.7.0.33 (M4d2), 0.7.0.34 (M5a1), 0.7.0.35 (M5a2), 0.7.0.37 (M5b), 0.7.0.39 (M5c1), 0.7.0.40 (M5c2), 0.7.0.41–0.7.0.43 (M5c3 шаги 1–3), 0.7.0.44–0.7.0.50 (M6 шаги 1–5b), 0.7.0.51–0.7.0.56, 0.7.0.58–0.7.0.63 (M7-1…M7-10, WARM-4), не удалять

function Say($Text, $Color = 'Gray') { Write-Host $Text -ForegroundColor $Color }
function Fail($Text) { Say "СТОП: $Text" 'Red'; throw $Text }

# M6: ключ и его поиск - в отдельном процессе, на экран только итог
function Invoke-WpaKey {
    $out = powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'wpa-key.ps1') @args
    $script:WpaCode = $LASTEXITCODE
    $out | ForEach-Object { Say "  $_" }
}

# Ни один файл трассы не остаётся, если в нём есть PMK. $true = чисто.
function Test-TraceSecret($Base) {
    $files = @("$Base-gate.etl", "$Base-gate.xml", "$Base.etl", "$Base.xml", "$Base-stages.txt", "$Base-summary.txt" | Where-Object { Test-Path -LiteralPath $_ })
    if (-not $files.Count) { return $true }
    Invoke-WpaKey -Find @files
    if ($WpaCode -eq 0) { return $true }
    if ($WpaCode -eq 3) {
        $files | ForEach-Object { Remove-Item -LiteralPath $_ -Force }
        Say '  Трасса удалена.' 'Red'
    } else { Say '  Поиск PMK не выполнен: трассу не читать и не передавать.' 'Red' }
    return $false
}

function Get-Fields($Event) {
    $f = @{}
    foreach ($d in @($Event.EventData.Data)) { if ($d) { $f[$d.Name] = ([string]$d.'#text').Trim() } }
    return $f
}

function To-Number([string]$s) {
    if ([string]::IsNullOrWhiteSpace($s)) { return $null }
    $s = $s.Trim()
    try {
        if ($s -match '^0[xX]([0-9A-Fa-f]+)$') { return [Convert]::ToUInt64($Matches[1], 16) }
        if ($s -match '^-?\d+$') { return [UInt64]([Int64]$s -band 0xFFFFFFFFL) }
    } catch { }
    return $null
}

# Вердикт gate по XML-трассе: только разбор M2OpenResult, без побочных действий.
function Test-GateXml([string]$Path) {
    [xml]$Gate = Get-Content $Path -Raw
    if ($LinkWindowSec) {
        $params = @($Gate.Events.Event | Where-Object { $_.RenderingInfo.Task -eq 'M7Param' })
        if (!$params.Count) { Say 'Gate M7Param missing' 'Red'; return $false }
        $window = Get-Fields $params[-1]
        if ((To-Number $window['LinkWindowSec']) -ne $LinkWindowSec -or
            (To-Number $window['Raw']) -ne $LinkWindowSec -or (To-Number $window['Type']) -ne 4) {
            Say 'Gate LinkWindowSec mismatch' 'Red'; return $false
        }
        Say "Gate M7Param LinkWindowSec=$LinkWindowSec" 'Green'
    }
    $res = @($Gate.Events.Event | Where-Object { $_.RenderingInfo.Task -eq 'M2OpenResult' })
    if ($res.Count -eq 0) { Say '  В трассе gate нет события M2OpenResult.' 'Red'; return $false }
    $g = Get-Fields $res[-1]
    Say ("  Gate: " + (($g.GetEnumerator() | Sort-Object Name | ForEach-Object { "$($_.Name)=$($_.Value)" }) -join ', '))
    return (((To-Number $g['Status']) -eq 0xC0000021L) -and
            ((To-Number $g['InitialEe']) -eq 0) -and
            ((To-Number $g['BhiTransfer']) -eq 2) -and
            ((To-Number $g['DmaRetained']) -eq 0))
}

# --- Самопроверка gate (без pnputil/logman/маркера, права администратора не нужны) ---
if ($GateSelfTest) {
    if (-not (Test-Path -LiteralPath $GateSelfTest)) { Say "Нет файла $GateSelfTest" 'Red'; exit 2 }
    if (Test-GateXml $GateSelfTest) { Say 'GateSelfTest: PASS' 'Green'; exit 0 }
    Say 'GateSelfTest: FAIL' 'Red'; exit 1
}

if ($Load) {
    if (!$Wpa -or $PingTarget -or $PSBoundParameters.ContainsKey('PingCount') -or $Rollback -or
        $LinkWindowSec -ne 2100 -or $WaitSeconds -lt 2200) {
        throw 'm7-11 requires -Wpa -LinkWindowSec 2100 -WaitSeconds 2200 and no standalone ping'
    }
    . (Join-Path $PSScriptRoot 'tools\m7-load.ps1')
}

# --- Общие проверки ---------------------------------------------------------
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Say 'Запустите консоль от имени администратора.' 'Red'; exit 1
}
Set-Location $PSScriptRoot

# --- Режим отката -------------------------------------------------------------
if ($Rollback) {
    if ($PublishedInf -notmatch '^oem\d+\.inf$') { Say 'Укажите -PublishedInf oemNN.inf (из вывода установки).' 'Red'; exit 1 }
    if ($Protected -contains $PublishedInf.ToLower()) { Say "$PublishedInf защищён, удалять нельзя." 'Red'; exit 1 }
    Say "Удаляю $PublishedInf ..." 'Cyan'
    pnputil /delete-driver $PublishedInf /uninstall
    pnputil /scan-devices
    pnputil /enum-devices /instanceid $Id /drivers
    Say 'Откат выполнен. Маркер не трогал.' 'Green'
    exit 0
}

# --- Прогон -----------------------------------------------------------------
$BuildDir = Join-Path $PSScriptRoot 'build'
$PkgDir   = Join-Path $BuildDir "diagnostic-package-$Version"
$Tag      = if ($SkipInstall) { 'skipinstall' } else { 'manual' }
$Base     = Join-Path $BuildDir "wdi-$Version-$Stage-$Tag"
$GateOn = $false; $ColdOn = $false; $OemName = $null; $KeyGiven = $false; $Searched = $false
$paramKey = 'HKLM:\SYSTEM\CurrentControlSet\Services\wcn7850\Parameters'
$windowWritten = $false
$loadStarted = $false
$loadFailure = $null
$runFailed = $false
foreach ($f in "$Base-gate.etl", "$Base.etl", "$Base-console.log", "$Base-load.txt") {
    if (Test-Path $f) { Say "СТОП: $f уже существует, не перезаписываю." 'Red'; exit 1 }
}

Start-Transcript -Path "$Base-console.log" -Force | Out-Null
try {
    Say "=== Холодный прогон $Version ($Stage) ===" 'Cyan'

    # 1. Предварительные проверки
    $Inf = Join-Path $PkgDir 'wcn7850.inf'
    if (-not (Test-Path $Inf)) { Fail "нет пакета $PkgDir. Сначала соберите $Version." }
    if (-not (Test-Path (Join-Path $PSScriptRoot 'clear-m2-marker.ps1'))) { Fail 'нет clear-m2-marker.ps1 рядом со скриптом.' }
    $bcd = (bcdedit /enum '{current}') -join "`n"
    if ($bcd -notmatch '(?im)^testsigning\s+(Yes|Да)') { Fail 'тестовый режим (testsigning) не включён.' }
    if (-not (Test-Path $Marker)) { Fail 'маркер отсутствует.' }
    $m = Get-Item $Marker
    if ($m.SubKeyCount -or $m.ValueCount) { Fail 'неожиданное содержимое маркера.' }
    # Ревьюер, 11.12.2026: быстрый запуск и гибернация выключены, иначе стоп
    $hiberboot = (Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Power' -ErrorAction SilentlyContinue).HiberbootEnabled
    if ($null -eq $hiberboot -or $hiberboot -ne 0) { Fail "HiberbootEnabled=$hiberboot, нужно 0 (быстрый запуск)." }
    if (@(Get-ChildItem -LiteralPath "$env:SystemDrive\" -Force -Filter hiberfil.sys).Count) { Fail "есть $env:SystemDrive\hiberfil.sys (гибернация)." }
    Say 'Пакет, тестовый режим, маркер на месте; быстрый запуск и гибернация выключены.' 'Green'
    # M7-10: итог WcnStopChip читается после перезагрузки (Services\wcn7850\M7Stop); прежний удаляется до прогона (ревьюер 13.12)
    $StopKey = 'HKLM:\SYSTEM\CurrentControlSet\Services\wcn7850\M7Stop'
    if (Test-Path $StopKey) { Remove-Item $StopKey -Recurse -Force; Say 'Ключ M7Stop прежнего прогона удалён.' } else { Say 'Ключа M7Stop нет.' }
    if ($Wpa) {
        Invoke-WpaKey -Check
        if ($WpaCode) { Fail 'ключ сети не сохранён: владелец запускает wpa-key.ps1 -Set.' }
    }

    Say "`n--- Драйвер до установки ---"
    pnputil /enum-devices /instanceid $Id /drivers

    if ($LinkWindowSec) {
        if (!(Test-Path -LiteralPath $paramKey)) { New-Item -Path $paramKey -ErrorAction Stop | Out-Null }
        if ((Get-Item -LiteralPath $paramKey).GetValueNames() -contains 'LinkWindowSec') {
            Fail 'LinkWindowSec already exists'
        }
        New-ItemProperty -LiteralPath $paramKey -Name LinkWindowSec -Value $LinkWindowSec -PropertyType DWord -ErrorAction Stop | Out-Null
        $windowWritten = $true
    }

    # 2. Gate: установка (или restart уже установленного) с маркером, драйвер должен остановиться в PBL без DMA
    if ($SkipInstall) {
        Say "`n--- Без установки: проверка привязки и gate через restart ---" 'Cyan'
        $inf = (Get-PnpDeviceProperty -InstanceId $Id -KeyName DEVPKEY_Device_DriverInfPath).Data
        $ver = (Get-PnpDeviceProperty -InstanceId $Id -KeyName DEVPKEY_Device_DriverVersion).Data
        Say "  Привязан: $inf, версия $ver"
        if ($ver -ne $Version) { Fail "привязана версия $ver, ожидалась $Version." }
        if ($PublishedInf -and $inf -ne $PublishedInf) { Fail "привязан $inf, ожидался $PublishedInf." }
        if ($Protected -contains "$inf".ToLower()) { Fail "привязан защищённый $inf." }
        $OemName = $inf
        logman start WcnGate -p $Provider 0xFFFFFFFFFFFFFFFF 0xFF -o "$Base-gate.etl" -ets | Out-Null
        $GateOn = $true
        pnputil /restart-device $Id
        if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne 3010) { Fail "pnputil /restart-device (gate) вернул $LASTEXITCODE." }
    } else {
        Say "`n--- Установка и проверка блокировки ---" 'Cyan'
        logman start WcnGate -p $Provider 0xFFFFFFFFFFFFFFFF 0xFF -o "$Base-gate.etl" -ets | Out-Null
        $GateOn = $true
        $addOut = (pnputil /add-driver $Inf /install) 2>&1
        $addCode = $LASTEXITCODE
        $addOut | ForEach-Object { Say "  $_" }
        if ($addCode -ne 0 -and $addCode -ne 3010) { Fail "pnputil /add-driver вернул $addCode." }
        $OemName = ([regex]::Matches(($addOut -join "`n"), 'oem\d+\.inf') | Select-Object -Last 1).Value
    }
    Start-Sleep -Seconds 5
    pnputil /enum-devices /instanceid $Id /drivers
    logman stop WcnGate -ets | Out-Null; $GateOn = $false
    tracerpt "$Base-gate.etl" -o "$Base-gate.xml" -of XML -y | Out-Null

    if (-not (Test-GateXml "$Base-gate.xml")) { Fail 'gate не совпал с ожидаемым (Status=0xC0000021, InitialEe=0, BhiTransfer=2, DmaRetained=0). Маркер НЕ снят.' }
    Say "Блокировка подтверждена. Установлен: $OemName" 'Green'

    # 3. Холодный запуск
    Say "`n--- Холодный запуск (ожидание $WaitSeconds с) ---" 'Cyan'
    if (-not (Test-Path $Marker)) { Fail 'маркер исчез до холодного старта.' }
    logman start WcnCold -p $Provider 0xFFFFFFFFFFFFFFFF 0xFF -o "$Base.etl" -ets | Out-Null
    $ColdOn = $true
    if ($Wpa) {
        $KeyGiven = $true
        Invoke-WpaKey -Give
        if ($WpaCode) { Fail 'PMK не передан. Маркер НЕ снят.' }
    }
    & (Join-Path $PSScriptRoot 'clear-m2-marker.ps1') -ColdPowerRemoved
    pnputil /restart-device $Id
    # M5c3: состояние адаптера каждые 10 с (только чтение)
    $until = (Get-Date).AddSeconds($WaitSeconds)
    $pingDone = -not $PingTarget
    while ((Get-Date) -lt $until) {
        Start-Sleep -Seconds ([Math]::Max(1, [Math]::Min(10, [int]($until - (Get-Date)).TotalSeconds)))
        try {
            $na = Get-NetAdapter -IncludeHidden -ErrorAction SilentlyContinue | Where-Object { $_.PnPDeviceID -eq $Id } | Select-Object -First 1
            if ($na) {
                $st = $na | Get-NetAdapterStatistics -ErrorAction SilentlyContinue
                Say ("  {0:HH:mm:ss} {1} RX: байт {2}, unicast {3}, multicast {4}, broadcast {5}, отброшено {6}, ошибок {7}; TX: отброшено {8}" -f (Get-Date), $na.Status,
                     $st.ReceivedBytes, $st.ReceivedUnicastPackets, $st.ReceivedMulticastPackets, $st.ReceivedBroadcastPackets, $st.ReceivedDiscardedPackets, $st.ReceivedPacketErrors, $st.OutboundDiscardedPackets)
            } else { Say ("  {0:HH:mm:ss} адаптера нет" -f (Get-Date)) 'Yellow' }
        } catch { Say "  Счётчики не получены: $($_.Exception.Message)" 'Yellow' }
        if ($Load -and !$loadStarted -and !$loadFailure -and $na -and $na.Status -eq 'Up') {
            try {
                $ip = Get-NetIPAddress -InterfaceIndex $na.ifIndex -AddressFamily IPv4 -ErrorAction SilentlyContinue |
                    Where-Object { $_.PrefixOrigin -eq 'Dhcp' -and $_.AddressState -eq 'Preferred' } | Select-Object -First 1
                if ($ip) {
                    $loadStarted = $true
                    $deadline = $until.AddSeconds($LinkWindowSec - $WaitSeconds - 5)
                    Invoke-M711Load $na $ip.IPAddress $deadline "$Base-load.txt"
                }
            } catch {
                $loadFailure = $_.Exception.Message
                Say "STOP m7-11: $loadFailure. No retry. Keeping ETW until window end." 'Red'
                Add-Content -LiteralPath "$Base-load.txt" -Value "STOP $loadFailure" -Encoding UTF8
            }
        }
        if (-not $pingDone -and $na -and $na.Status -eq 'Up') {
            try {
                $ip = Get-NetIPAddress -InterfaceIndex $na.ifIndex -AddressFamily IPv4 -ErrorAction SilentlyContinue |
                    Where-Object { $_.PrefixOrigin -eq 'Dhcp' -and $_.AddressState -eq 'Preferred' } | Select-Object -First 1
                $target = $PingTarget
                if ($ip -and $PingTarget -eq 'gateway') {
                    $target = (Get-NetRoute -InterfaceIndex $na.ifIndex -DestinationPrefix '0.0.0.0/0' -ErrorAction SilentlyContinue | Select-Object -First 1).NextHop
                }
                if ($ip -and $target) {
                    $pingDone = $true
                    Say "  DHCP: $($ip.IPAddress)/$($ip.PrefixLength). ping -S $($ip.IPAddress) -n $PingCount $target" 'Cyan'
                    $netOut = "$Base-net.txt"
                    "=== ipconfig /all до ping ===" | Out-File $netOut -Encoding UTF8
                    ipconfig /all | Out-File $netOut -Append -Encoding UTF8
                    "=== route print -4 ===" | Out-File $netOut -Append -Encoding UTF8
                    route print -4 | Out-File $netOut -Append -Encoding UTF8
                    $before = $na | Get-NetAdapterStatistics
                    "=== ping ===" | Out-File $netOut -Append -Encoding UTF8
                    # 0.7.0.52: время каждой строки -- пик ping против RekeyInstalled в ETW
                    $pingText = @(ping -S $ip.IPAddress -n $PingCount $target | ForEach-Object { '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $_ })
                    $pingText | Out-File $netOut -Append -Encoding UTF8
                    $after = $na | Get-NetAdapterStatistics
                    $replies = @($pingText | Where-Object { $_ -match 'TTL=' }).Count
                    Say ("  ping: ответов {0} из {5}; unicast TX +{1}, RX +{2}; TX отброшено +{3}, ошибок +{4}" -f $replies,
                         ($after.SentUnicastPackets - $before.SentUnicastPackets), ($after.ReceivedUnicastPackets - $before.ReceivedUnicastPackets),
                         ($after.OutboundDiscardedPackets - $before.OutboundDiscardedPackets), ($after.OutboundPacketErrors - $before.OutboundPacketErrors), $PingCount) 'Green'
                }
            } catch { Say "  Проверка сети не выполнена: $($_.Exception.Message)" 'Yellow' }
        }
    }
    pnputil /enum-devices /instanceid $Id /drivers
    $markerBack = Test-Path $Marker
    Say "`n--- Адаптер в Windows ---" 'Cyan'
    try {
    Get-PnpDeviceProperty -InstanceId $Id -KeyName DEVPKEY_Device_DriverInfPath, DEVPKEY_Device_DriverVersion, DEVPKEY_Device_ProblemCode |
        ForEach-Object { Say "  $($_.KeyName) $($_.Data)" }
    Get-NetAdapter -IncludeHidden -ErrorAction SilentlyContinue | Where-Object { $_.PnPDeviceID -eq $Id } |
        Format-List Name, InterfaceDescription, Status, MediaConnectionState, MacAddress, LinkSpeed, InterfaceType, NdisPhysicalMedium, NetLuid, ifIndex |
        Out-String | ForEach-Object { Say $_ }
    } catch { Say "  Сведения об адаптере не получены: $($_.Exception.Message)" "Yellow" }
    logman stop WcnCold -ets | Out-Null; $ColdOn = $false
    tracerpt "$Base.etl" -o "$Base.xml" -of XML -summary "$Base-summary.txt" -lr -y | Out-Null
    if ($Wpa) {
        $Searched = $true
        if (-not (Test-TraceSecret $Base)) { Fail 'PMK в трассе или поиск не выполнен.' }
    }
    if (-not $markerBack) { Say 'ВНИМАНИЕ: маркер не восстановлен. Не запускайте устройство повторно.' 'Yellow' }

    # 4. Сводка этапов
    [xml]$Trace = Get-Content "$Base.xml" -Raw
    $rows = $Trace.Events.Event |
        Where-Object { $_.RenderingInfo.Task -match '^(Ndis|Halt|Adapter|Htc|Wmi|Dp|M3b|Htt|Ce|Qmi|Wlfw|M2|M5|M6|M7Param|M7Load|M7SysErr|Mhi)' } |
        ForEach-Object {
            [pscustomobject]@{
                Time   = $_.System.TimeCreated.SystemTime
                Stage  = $_.RenderingInfo.Task
                Fields = ((Get-Fields $_) | ConvertTo-Json -Compress)
            }
        }
    # M7-4: ADDBA/DELBA (BaAction, first M7BaTraceMax) and ping replies > 100 ms side by side in the summary,
    # sorted by local time (the XML stamp is local time; ping lines start with HH:mm:ss.fff)
    $marks = @($Trace.Events.Event | Where-Object { $_.RenderingInfo.Task -eq 'BaAction' } | ForEach-Object {
        $f = Get-Fields $_
        '{0} BaAction {1} {2} Tid {3} AfterUpMs {4}' -f ([string]$_.System.TimeCreated.SystemTime).Substring(11, 12),
            $f['Path'], $f['Kind'], $f['Tid'], $f['AfterUpMs'] })
    # M7-5: our answers (BaSession: Accept / Delba / AddbaRepeat ...) in the same list
    $marks += @($Trace.Events.Event | Where-Object { $_.RenderingInfo.Task -eq 'BaSession' } | ForEach-Object {
        $f = Get-Fields $_
        '{0} BaSession {1} {2} Tid {3} Window {4} Reo {5} Compl {6} Us {7}' -f ([string]$_.System.TimeCreated.SystemTime).Substring(11, 12),
            $f['Kind'], $f['Result'], $f['Tid'], $f['Window'], $f['Reo'], $f['ComplStatus'], $f['Us'] })
    if (Test-Path -LiteralPath "$Base-net.txt") {
        $marks += @(Get-Content "$Base-net.txt" | Where-Object { $_ -match '^\d\d:\d\d:\d\d\.\d{3} .*time=(\d+)ms' -and [int]$Matches[1] -gt 100 } |
            ForEach-Object { $_ -replace '^(\S+) ', '$1 PING>100ms ' })
    }
    $marks = @($marks | Sort-Object)
    @('', '=== M7-4: ADDBA/DELBA and ping > 100 ms ===') + $(if ($marks.Count) { $marks } else { @('none') }) |
        Add-Content "$Base-summary.txt" -Encoding ASCII
    # M7-10: the window ends with M7Disconnect (M7StopSummary) and M7StopArmed / M7Park; R1-R4 run at Shutdown / Halt
    # M7-6: D5b R1 (QMI OFF, STOP 20/21, quiet); M7-7: R2 (M3), channel 21 packets, R1/R2 events, both quiet windows
    # (Ping, AfterM3) - the result events whole, quiet samples only in stages
    $r1 = @($Trace.Events.Event | Where-Object { $_.RenderingInfo.Task -in 'M7R1', 'M7R1Reg', 'M7R1QmiResponse', 'M7R1Event', 'M7R1Ch21', 'M7R2', 'M7R3', 'M7R3Reg', 'M7R4', 'M7R4Reg', 'BootRegisters', 'M7R2Gate', 'M7R1QuietSummary', 'M7StopSummary', 'M7StopArmed', 'M7Park', 'M7StopChip', 'M7StopAsk' } |
        ForEach-Object { '{0} {1} {2}' -f ([string]$_.System.TimeCreated.SystemTime).Substring(11, 12), $_.RenderingInfo.Task,
            ((@($_.EventData.Data) | Where-Object { $_ } | ForEach-Object { "$($_.Name)=$(([string]$_.'#text').Trim())" }) -join ' ') })
    @('', '=== M7-6..M7-10: D5b R1, R2, R3, R4; M7-10 window end and park ===') + $(if ($r1.Count) { $r1 } else { @('none') }) | Add-Content "$Base-summary.txt" -Encoding ASCII
    # M7-9: the PBL reference of the reviewer - MHICTRL / MHISTATUS / EE at Open of the gate load (before the firmware)
    $ref = @()
    if (Test-Path -LiteralPath "$Base-gate.xml") {
        [xml]$GateRef = Get-Content "$Base-gate.xml" -Raw
        $ref = @($GateRef.Events.Event | Where-Object { $_.RenderingInfo.Task -eq 'BootRegisters' } |
            ForEach-Object { 'gate BootRegisters ' + ((@($_.EventData.Data) | Where-Object { $_ } | ForEach-Object { "$($_.Name)=$(([string]$_.'#text').Trim())" }) -join ' ') })
    }
    @('', '=== M7-9: PBL reference (gate) ===') + $(if ($ref.Count) { $ref } else { @('none') }) | Add-Content "$Base-summary.txt" -Encoding ASCII
    $rows | Format-Table -Wrap -AutoSize | Out-String -Width 4096 | Set-Content "$Base-stages.txt" -Encoding UTF8
    if ($LinkWindowSec) {
        $samples = @($rows | Where-Object { $_.Stage -in 'M7Param','M7Load' })
        $samples | Export-Csv -NoTypeInformation -Encoding UTF8 -LiteralPath "$Base-load.csv"
        @('=== M7-11 ===', "M7Param/M7Load rows=$($samples.Count)") +
            @($samples | Select-Object -Last 1 | ForEach-Object { "$($_.Time) $($_.Stage) $($_.Fields)" }) |
            Add-Content -LiteralPath "$Base-summary.txt" -Encoding UTF8
    }
    Get-Content "$Base-summary.txt" | Add-Content "$Base-stages.txt" -Encoding UTF8
    Get-Content "$Base-stages.txt" | Select-Object -Last 20
    if ($loadFailure) { Fail $loadFailure }
    if ($Load -and !$loadStarted) { Fail 'No DHCP/link for m7-11' }
}
catch {
    $runFailed = $true
    Say "Ошибка: $($_.Exception.Message)" 'Red'
}
finally {
    if ($windowWritten) {
        try {
            Remove-ItemProperty -LiteralPath $paramKey -Name LinkWindowSec -ErrorAction Stop
            Say 'LinkWindowSec removed'
        } catch { $runFailed = $true; Say 'STOP: LinkWindowSec cleanup failed' 'Red' }
    }
    if ($GateOn) { logman stop WcnGate -ets 2>&1 | Out-Null }
    if ($ColdOn) { logman stop WcnCold -ets 2>&1 | Out-Null }
    if ($KeyGiven) {
        Invoke-WpaKey -Drop
        if (-not $Searched) { [void](Test-TraceSecret $Base) }   # прогон прервался до поиска
    }
    Stop-Transcript | Out-Null
    Say "`n=== Итог ===" 'Cyan'
    if ($OemName) { Say "Установленный пакет: $OemName (нужен для отката)" 'Green' }
    Say 'Пришлите Claude из папки build:'
    Say "  wdi-$Version-$Stage-$Tag-stages.txt"
    Say "  wdi-$Version-$Stage-$Tag-console.log"
    Say "  wdi-$Version-$Stage-$Tag.xml (если не слишком большой)"
    Say 'Затем полностью выключите и обесточьте ПК.' 'Yellow'
}
if ($runFailed) { exit 1 }
