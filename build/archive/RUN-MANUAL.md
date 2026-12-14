# Ручной холодный прогон M3b

Запускайте PowerShell **от администратора** из каталога `WCN7850`. Перед шагом 1 полностью снимите питание с ПК и карты, затем включите ПК. Выполняйте только один холодный запуск; после него DMA и маркер сохраняются до следующего полного обесточивания. Сохраните весь вывод команд.

```powershell
$Version = '0.7.0.25' # Меняйте для следующего пакета
$Id = 'PCI\VEN_17CB&DEV_1107&SUBSYS_E0F7105B&REV_01\6&3468df22&0&00280011'
$Provider = '{4ABDEF0D-976F-4D38-B94E-2107E79413AC}'
$Inf = (Resolve-Path "build\diagnostic-package-$Version\wcn7850.inf").Path
$Marker = 'HKLM:\SYSTEM\CurrentControlSet\Services\wcn7850\State\MhiColdTransferM2'
$Base = (Join-Path (Get-Location) "build\wdi-$Version-m3b-manual")
if (!(Test-Path $Marker)) { throw 'Маркер отсутствует: остановитесь.' }
if ((Get-Item $Marker).SubKeyCount -or (Get-Item $Marker).ValueCount) { throw 'Неожиданное содержимое маркера.' }
pnputil /enum-devices /instanceid $Id /drivers
logman start WcnM3bGate -p $Provider 0xFFFFFFFFFFFFFFFF 0xFF -o "$Base-gate.etl" -ets
pnputil /add-driver $Inf /install
if ($LASTEXITCODE) { throw 'Установка INF не удалась; остановите ETW.' }
Start-Sleep -Seconds 3
pnputil /enum-devices /instanceid $Id /drivers
logman stop WcnM3bGate -ets
tracerpt "$Base-gate.etl" -o "$Base-gate.xml" -of XML -y
```

Проверьте, что привязана именно заданная версия (запишите опубликованное имя `oemNN.inf`) и маркер на месте. Проверка блокировки PBL:

```powershell
[xml]$Gate = Get-Content "$Base-gate.xml" -Raw
$Gate.Events.Event | Where-Object { $_.RenderingInfo.Task -eq 'M2OpenResult' } | ForEach-Object {
    $Fields = @{}; $_.EventData.Data | ForEach-Object { $Fields[$_.Name] = ([string]$_.'#text').Trim() }
    [pscustomobject]$Fields
} | Format-List
```

Требуется `Status=0xC0000021`, `InitialEe=0`, `BhiTransfer=2`, `DmaRetained=0`. Если записи нет или любое значение отличается, **не снимайте маркер и не запускайте устройство**. При совпадении:

```powershell
if (!(Test-Path $Marker)) { throw 'Маркер исчез до холодного старта.' }
logman start WcnM3bCold -p $Provider 0xFFFFFFFFFFFFFFFF 0xFF -o "$Base.etl" -ets
.\clear-m2-marker.ps1 -ColdPowerRemoved
pnputil /restart-device $Id
Start-Sleep -Seconds 25
pnputil /enum-devices /instanceid $Id /drivers
if (!(Test-Path $Marker)) { throw 'Маркер не восстановлен; остановитесь.' }
logman stop WcnM3bCold -ets
tracerpt "$Base.etl" -o "$Base.xml" -of XML -summary "$Base-summary.txt" -lr -y
```

Сводка этапов и ошибок (скрипта сводки нет):

```powershell
[xml]$Trace = Get-Content "$Base.xml" -Raw
$Trace.Events.Event | Where-Object { $_.RenderingInfo.Task -match '^(Htc|Wmi|Dp|M3b|Htt|CeBadCompletion|CeMmioLost|M2OpenResult|M2DmaRetained)' } | ForEach-Object {
    $Fields = @{}; $_.EventData.Data | ForEach-Object { $Fields[$_.Name] = ([string]$_.'#text').Trim() }
    [pscustomobject]@{ Time = $_.System.TimeCreated.SystemTime; Stage = $_.RenderingInfo.Task; Fields = ($Fields | ConvertTo-Json -Compress) }
} | Format-Table -Wrap
Get-Content "$Base-summary.txt"
```

Ожидаемый путь: HTC READY → HTT/WMI connect → setup complete → SERVICE_READY/EXT[/EXT2] → DP → WMI INIT → WMI READY/MAC → HTT version. При `M3bMemoryRequestsStop` дальнейшие этапы намеренно запрещены; сохраните `WmiMemoryRequestRaw` и первые `HtcWmiFrame`. Код 10 у диагностического минипорта ожидаем. Не повторяйте restart в том же цикле питания.

## Откат

Сначала полностью обесточьте ПК и карту. Затем в PowerShell администратора удалите **только** опубликованный INF испытанной версии, записанный при установке; не удаляйте `oem47.inf` (принятая 0.7.0.23) и не снимайте маркер.

```powershell
$NewInf = 'oemNN.inf' # Подставьте имя испытанного пакета из вывода pnputil
if ($NewInf -eq 'oem47.inf' -or $NewInf -notmatch '^oem\d+\.inf$') { throw 'Неверное имя INF.' }
pnputil /delete-driver $NewInf /uninstall
pnputil /scan-devices
pnputil /enum-devices /instanceid $Id /drivers
```
