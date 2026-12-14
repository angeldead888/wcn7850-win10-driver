# Проверка тестовой точки на ноутбуке (Ubuntu live). Check и Tail только читают; Restart меняет точку (см. ap-restart.sh).
# Check и Tail — SSH по ключу, без запроса пароля. Restart — пароль вводит владелец.
#   .\tools\ap-check.ps1                      -> build\ap-check.txt (hostapd, конфиг, iw, start-ap.sh, ap.log)
#   .\tools\ap-check.ps1 -Mode Tail -Label "перед gate"  -> дописывает хвост ap.log в build\ap-0.7.0.50-2.log
#   .\tools\ap-check.ps1 -Mode Restart     -> ~/start-ap.sh (вывод hostapd только в файл), перезапуск точки, Check и хвост;
#                                              копия скрипта в build\ap\start-ap.sh, ход перезапуска в build\ap-restart.txt
param(
    [ValidateSet('Check', 'Tail', 'Restart')][string]$Mode = 'Check',
    [string]$ApHost = '192.168.137.2',
    [string]$Label = '',
    [string]$Out = ''
)
$root = Split-Path $PSScriptRoot -Parent
if ($Mode -eq 'Restart') {
    # One ssh session: ap-restart.sh (copy + one-line change of start-ap.sh, AP restart), then Check, then Tail.
    $enc = { param($f) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes([IO.File]::ReadAllText((Join-Path $PSScriptRoot $f)).Replace("`r", ''))) }
    $r = & $enc 'ap-restart.sh'; $c = & $enc 'ap-check.sh'
    $cmd = "echo $r | base64 -d > /tmp/apr.sh; echo $c | base64 -d > /tmp/apc.sh; bash /tmp/apr.sh && { echo @@CHECK@@; bash /tmp/apc.sh Check; echo @@TAIL@@; bash /tmp/apc.sh Tail; }; rm -f /tmp/apr.sh /tmp/apc.sh"
    $lines = @(& ssh -o StrictHostKeyChecking=accept-new -o PubkeyAuthentication=no "ubuntu@$ApHost" $cmd)
    $rc = $LASTEXITCODE
    $stamp = Get-Date -Format 'yyyy-MM-dd HH:mm:ss'
    $part = 'restart'; $restart = @(); $check = @(); $tail = @(); $copy = ''
    foreach ($l in $lines) {
        if ($l -eq '@@COPY@@') { $part = 'copy'; continue }
        if ($l -eq '@@END@@') { $part = 'restart'; continue }
        if ($l -eq '@@CHECK@@') { $part = 'check'; continue }
        if ($l -eq '@@TAIL@@') { $part = 'tail'; continue }
        switch ($part) { 'restart' { $restart += $l } 'copy' { $copy += $l } 'check' { $check += $l } 'tail' { $tail += $l } }
    }
    @("=== Restart, ПК: $stamp, ssh rc=$rc") + $restart | Out-File (Join-Path $root 'build\ap-restart.txt') -Encoding UTF8
    if ($copy) {
        $bytes = [Convert]::FromBase64String($copy.Trim())
        if ([Text.Encoding]::UTF8.GetString($bytes) -match '(?i)wpa_passphrase|wpa_psk') { Write-Host 'Копия содержит строку пароля: не сохранена.' -ForegroundColor Red }
        else { New-Item -ItemType Directory -Force (Join-Path $root 'build\ap') | Out-Null; [IO.File]::WriteAllBytes((Join-Path $root 'build\ap\start-ap.sh'), $bytes) }
    }
    if ($check) { @("=== Check (после перезапуска), ПК: $stamp, ssh rc=$rc") + $check | Out-File (Join-Path $root 'build\ap-check.txt') -Encoding UTF8 }
    if ($tail) { @("=== Tail перед gate (после перезапуска из ~/start-ap.sh), ПК: $stamp, ssh rc=$rc") + $tail | Out-File (Join-Path $root 'build\ap-0.7.0.50-2.log') -Append -Encoding UTF8 }
    Write-Host "Записано: build\ap-restart.txt ($($restart.Count)), ap-check.txt ($($check.Count)), хвост ($($tail.Count)), копия: $([bool]$copy); ssh rc=$rc" -ForegroundColor $(if ($rc -eq 0 -and $check) { 'Green' } else { 'Yellow' })
    return
}
if (-not $Out) { $Out = if ($Mode -eq 'Check') { Join-Path $root 'build\ap-check.txt' } else { Join-Path $root 'build\ap-0.7.0.50-2.log' } }
$script = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'ap-check.sh')).Replace("`r", '')
$b64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($script))
# Check и Tail — только по ключу. Restart обработан выше.
$auth = @('-o', 'BatchMode=yes', '-o', 'ConnectTimeout=10')
$lines = @(& ssh -o StrictHostKeyChecking=accept-new @auth "ubuntu@$ApHost" "echo $b64 | base64 -d | bash -s $Mode")
$rc = $LASTEXITCODE
if ($rc -eq 255) { Write-Host 'Вход по ключу не прошёл (ключа нет после перезагрузки ноутбука?) — сообщить владельцу, паролем не входить.' -ForegroundColor Red }
$text = @("=== $Mode $Label, ПК: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), ssh rc=$rc") + $lines
if ($Mode -eq 'Check') { $text | Out-File $Out -Encoding UTF8 } else { $text | Out-File $Out -Append -Encoding UTF8 }
Write-Host "Записано: $Out ($($lines.Count) строк, ssh rc=$rc)" -ForegroundColor $(if ($rc -eq 0) { 'Green' } else { 'Yellow' })
if ($rc -ne 0) { exit $rc }
