# Windows PowerShell, offline only. Node simulates both ping.exe and the binary SSH streams.
param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\tools\m7-load.ps1"
$startLocal = (Get-Command Start-LoadProcess).ScriptBlock
$node = (Get-Command node.exe).Source
$nic = [pscustomobject]@{Name='Ethernet 4'; ifIndex=42; PnPDeviceID='mock'; Status='Up'}
$address = '192.0.2.1'
$script:pathIndex = 42
$script:bad = $false
$script:refused = $false
$script:replies = 298
$script:calls = @()
function Get-NetAdapter { $nic }
function Find-NetRoute {
    param($RemoteIPAddress)
    if ($RemoteIPAddress -ne '192.0.2.74') { throw 'Wrong target' }
    [pscustomobject]@{IPAddress=$address; InterfaceIndex=42}
    [pscustomobject]@{DestinationPrefix='192.0.2.0/24'; InterfaceIndex=$script:pathIndex; InterfaceAlias='Ethernet 4'}
}
function Start-LoadProcess($File, $Arguments) {
    if ($File -like '*ssh.exe') {
        if ($Arguments -notmatch 'BatchMode=yes' -or $Arguments -notmatch 'StrictHostKeyChecking=yes' -or
            $Arguments -notmatch '-b 10\.131\.38\.1 ubuntu@10\.131\.38\.74 python3 ') { throw 'Unsafe SSH arguments' }
        $program = [Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($Arguments.Split(' ')[-1]))
        if ($program -notmatch "path = '/tmp/wcn-load.bin'" -or $program -notmatch "'x\+b'" -or
            $program -notmatch 'os.unlink\(path\)' -or $program -notmatch "down = '(up|down)'") { throw 'Remote program' }
        $mode = $Matches[1]
        $script:calls += $mode
        if ($script:refused) { $mode = 'refused' }
        if ($script:bad) { $mode = 'bad' }
    } elseif ($File -like '*ping.exe') {
        if ($Arguments -notmatch '^-4 -S 10\.131\.38\.1 -n 300 (-f -l 1472|-l 32) 10\.131\.38\.74$') { throw 'Ping arguments' }
        $script:calls += $Matches[1]
        $mode = "ping $script:replies"
    } else { throw 'Unexpected executable' }
    & $startLocal $node ('"{0}\m7-load-peer.js" {1}' -f $PSScriptRoot,$mode)
}
$log = Join-Path $Work 'load-mock.log'
$until = (Get-Date).AddMinutes(3)
Invoke-M711Load $nic $address $until $log
if (($calls -join ',') -ne '-l 32,-f -l 1472,down,up,-l 32,down,up') { throw 'Phase sequence' }
$script:calls = @()
foreach ($phase in 1,2,4) {
    $rows = @(Select-String -LiteralPath $log -Pattern "^\d\d:\d\d:\d\d\.\d{3} phase=$phase time=\d+ms TTL=" | Select-Object -Last 298)
    if ($rows.Count -ne 298 -or $rows[0].Line -notmatch 'time=110ms') { throw 'Missing stamped peak' }
    $gap = ([timespan]::Parse($rows[-1].Line.Substring(0,12)) - [timespan]::Parse($rows[0].Line.Substring(0,12))).TotalMilliseconds
    if ($gap -lt 0) { $gap += 86400000 }
    if ($gap -lt 80) { throw 'Timestamps assigned at end of phase' }
}
$script:pathIndex = 7
try { Invoke-M711Load $nic $address $until $log; throw 'Wrong route allowed' }
catch { if ($_.Exception.Message -ne 'Wi-Fi route/source mismatch' -or $calls.Count) { throw } }
$script:pathIndex = 42
$script:bad = $true
try { Invoke-M711Load $nic $address $until $log; throw 'Hash error ignored' }
catch {
    if ($_.Exception.Message -notlike '*SHA-256 mismatch' -or ($calls -join ',') -ne '-l 32,-f -l 1472,down') { throw }
}
$script:replies = 297
$ctx = @{Address=$address; Index=42; Device='mock'; Target='192.0.2.74'; Log=$log; Until=$until; PingFailed=$false; NextCheck=(Get-Date)}
Invoke-LoadPhase $ctx 2
if (!$ctx.PingFailed) { throw '1 percent loss accepted' }
$script:bad = $false
$script:refused = $true
$script:calls = @()
try { Invoke-M711Load $nic $address $until $log; throw 'Connection refusal ignored' }
catch {
    if ($_.Exception.Message -notlike '*SSH connection refused*' -or ($calls -join ',') -ne '-l 32,-f -l 1472,down') { throw }
}
$script:calls = @()
try { Invoke-LoadPhase $ctx 4; throw 'Connection refusal ignored in phase 4' }
catch {
    if ($_.Exception.Message -notlike '*SSH connection refused*' -or ($calls -join ',') -ne '-l 32,down') { throw }
}
try { Invoke-LoadTransfer $ctx 3 up; throw 'Connection refusal ignored on upload' }
catch { if ($_.Exception.Message -notlike '*SSH connection refused*') { throw } }
if (Get-EventSubscriber | Where-Object SourceIdentifier -like 'M711Ping-*') { throw 'Stale ping event subscription' }
'M7-11 offline load PASS'
