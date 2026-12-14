$ErrorActionPreference = 'Stop'
$os = Get-CimInstance Win32_OperatingSystem
$cards = @(Get-CimInstance Win32_PnPEntity | Where-Object {
    $_.Present -and $_.PNPDeviceID -like 'PCI\VEN_17CB&DEV_1107*'
} | ForEach-Object {
    [pscustomobject]@{ HardwareIDs = $_.HardwareID; DeviceStatus = $_.ConfigManagerErrorCode }
})
[pscustomobject]@{ Windows = $os.Caption; Build = $os.BuildNumber; Architecture = $os.OSArchitecture; Adapters = $cards } | ConvertTo-Json -Depth 4
