<#
  Ключ тестовой сети WPA2-PSK для драйвера WCN7850 (M6, план build\archive\m6-plan.md, раздел 2).

  Владелец, в своём окне PowerShell, один раз после смены пароля точки:
    powershell -ExecutionPolicy Bypass -File .\wpa-key.ps1 -Set

  Пароль не показывается и не сохраняется. Сохраняется PMK (32 байта, PBKDF2-SHA1) под DPAPI владельца:
    %USERPROFILE%\.wcn7850\pmk.dpapi
  Сам ключ не печатается ни в одном режиме.

  Остальное вызывает run-m3b.ps1 -Wpa:
    -Check           ключ есть и расшифровывается
    -Give            положить PMK в временный раздел HKLM\...\Services\wcn7850\WpaKey (только в памяти;
                     доступ SYSTEM и администраторы); драйвер читает его и сразу удаляет
    -Drop            удалить этот раздел, если он остался
    -Find файлы      искать PMK в файлах: «нет» (код 0) или «ЕСТЬ» (код 3)
    -Delete          удалить сохранённый PMK (владелец, когда тесты закончены)
    -SelfTest        проверка самого скрипта на выдуманном ключе, настоящий не трогает
#>
[CmdletBinding(DefaultParameterSetName = 'Help')]
param(
    [Parameter(ParameterSetName = 'Set', Mandatory)][switch]$Set,
    [Parameter(ParameterSetName = 'Check', Mandatory)][switch]$Check,
    [Parameter(ParameterSetName = 'Give', Mandatory)][switch]$Give,
    [Parameter(ParameterSetName = 'Drop', Mandatory)][switch]$Drop,
    [Parameter(ParameterSetName = 'Find', Mandatory)][switch]$Find,
    [Parameter(ParameterSetName = 'Find', Mandatory, ValueFromRemainingArguments)][string[]]$Files,
    [Parameter(ParameterSetName = 'Delete', Mandatory)][switch]$Delete,
    [Parameter(ParameterSetName = 'SelfTest', Mandatory)][switch]$SelfTest,
    [Parameter(ParameterSetName = 'Set')][string]$Ssid = 'Xiaomi_11'
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Security
$Store   = Join-Path $env:USERPROFILE '.wcn7850\pmk.dpapi'
$Entropy = [Text.Encoding]::ASCII.GetBytes('wcn7850-m6-pmk')
$Service = 'SYSTEM\CurrentControlSet\Services\wcn7850'
$Latin1  = [Text.Encoding]::GetEncoding(28591)

function Clear-Bytes([byte[]]$Bytes) { if ($Bytes) { [Array]::Clear($Bytes, 0, $Bytes.Length) } }

# SecureString -> байты ASCII; строки с паролем в управляемой памяти не создаём.
function Get-Passphrase([Security.SecureString]$Secure) {
    $bytes = New-Object byte[] $Secure.Length
    $p = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($Secure)
    try {
        for ($i = 0; $i -lt $bytes.Length; ++$i) {
            $c = [Runtime.InteropServices.Marshal]::ReadInt16($p, 2 * $i)
            if ($c -lt 32 -or $c -gt 126) { Clear-Bytes $bytes; throw 'В пароле допустимы только латиница, цифры и знаки ASCII.' }
            $bytes[$i] = [byte]$c
        }
    } finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($p) }
    return , $bytes
}

function New-Pmk([byte[]]$Pass, [string]$Name) {
    $salt = [Text.Encoding]::UTF8.GetBytes($Name)
    if ($salt.Length -lt 8 -or $salt.Length -gt 32) { throw 'Имя сети должно занимать от 8 до 32 байт.' }   # 8: ограничение .NET
    $kdf = New-Object Security.Cryptography.Rfc2898DeriveBytes($Pass, $salt, 4096)   # HMAC-SHA1
    try { return , $kdf.GetBytes(32) } finally { $kdf.Dispose() }
}

function Save-Pmk([byte[]]$Pmk, [string]$Path) {
    $blob = [Security.Cryptography.ProtectedData]::Protect($Pmk, $Entropy, 'CurrentUser')
    New-Item -ItemType Directory -Force (Split-Path $Path) | Out-Null
    [IO.File]::WriteAllBytes($Path, $blob)
}

function Read-Pmk([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) { throw 'Ключ не сохранён. Владелец: wpa-key.ps1 -Set.' }
    $pmk = [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($Path), $Entropy, 'CurrentUser')
    if ($pmk.Length -ne 32) { Clear-Bytes $pmk; throw 'Сохранённый ключ неверной длины.' }
    return , $pmk
}

function Open-Root([string]$Hive) {
    return [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]$Hive, [Microsoft.Win32.RegistryView]::Registry64)
}

function Remove-Key([string]$Hive, [string]$Parent) {
    $root = Open-Root $Hive
    try { $root.DeleteSubKey("$Parent\WpaKey", $false) } finally { $root.Dispose() }
}

# Права задаются при создании раздела: у родителя чтение разрешено всем пользователям.
function Write-Key([string]$Hive, [string]$Parent, [byte[]]$Pmk) {
    Remove-Key $Hive $Parent
    $acl = New-Object Security.AccessControl.RegistrySecurity
    $acl.SetAccessRuleProtection($true, $false)
    foreach ($sid in 'S-1-5-18', 'S-1-5-32-544') {
        $acl.AddAccessRule((New-Object Security.AccessControl.RegistryAccessRule(
            (New-Object Security.Principal.SecurityIdentifier($sid)), 'FullControl', 'Allow')))
    }
    $root = Open-Root $Hive
    try {
        $p = $root.OpenSubKey($Parent, $true)
        if (-not $p) { throw "Нет раздела $Parent." }
        try {
            $k = $p.CreateSubKey('WpaKey', [Microsoft.Win32.RegistryKeyPermissionCheck]::ReadWriteSubTree,
                                 [Microsoft.Win32.RegistryOptions]::Volatile, $acl)
            try { $k.SetValue('Pmk', $Pmk, [Microsoft.Win32.RegistryValueKind]::Binary) } finally { $k.Dispose() }
        } finally { $p.Dispose() }
    } finally { $root.Dispose() }
}

# Ищет ключ целиком и каждую половину: байтами, и шестнадцатерично (ASCII и UTF-16).
function Find-Pmk([byte[]]$Pmk, [string[]]$Paths) {
    $raw = @(); $hex = @()
    foreach ($part in @(0, 15), @(16, 31)) {
        $slice = [byte[]]$Pmk[$part[0]..$part[1]]
        $h = [BitConverter]::ToString($slice) -replace '-', ''
        $raw += $Latin1.GetString($slice)
        $hex += $h
        $hex += (($h.ToCharArray() | ForEach-Object { "$_" }) -join "`0")
    }
    foreach ($path in $Paths) {
        if (-not (Test-Path -LiteralPath $path)) { throw "Нет файла $path." }
        $text = $Latin1.GetString([IO.File]::ReadAllBytes($path))
        foreach ($x in $raw) { if ($text.IndexOf($x, [StringComparison]::Ordinal) -ge 0) { return $true } }
        foreach ($x in $hex) { if ($text.IndexOf($x, [StringComparison]::OrdinalIgnoreCase) -ge 0) { return $true } }
    }
    return $false
}

function Assert-That($Ok, [string]$What) { if (-not $Ok) { throw "SelfTest: $What" } }

try {
    switch ($PSCmdlet.ParameterSetName) {
        'Set' {
            $pass = $again = $pmk = $null
            try {
                $one = Read-Host -AsSecureString "Пароль сети $Ssid (8-63 знака, на экран не выводится)"
                if ($one.Length -lt 8 -or $one.Length -gt 63) { throw 'Длина пароля WPA2 - от 8 до 63 знаков.' }
                $two = Read-Host -AsSecureString 'Ещё раз'
                $pass = Get-Passphrase $one
                $again = Get-Passphrase $two
                if (-not [Linq.Enumerable]::SequenceEqual([byte[]]$pass, [byte[]]$again)) { throw 'Пароли не совпали, ничего не сохранено.' }
                $pmk = New-Pmk $pass $Ssid
                Save-Pmk $pmk $Store
                Write-Host "Ключ сети $Ssid сохранён (DPAPI). Пароль не сохранён." -ForegroundColor Green
            } finally { Clear-Bytes $pass; Clear-Bytes $again; Clear-Bytes $pmk }
        }
        'Check' {
            $pmk = Read-Pmk $Store
            Clear-Bytes $pmk
            Write-Host "Ключ есть, сохранён $((Get-Item -LiteralPath $Store).LastWriteTime.ToString('dd.MM.yyyy HH:mm'))."
        }
        'Give' {
            $pmk = Read-Pmk $Store
            try { Write-Key 'LocalMachine' $Service $pmk } finally { Clear-Bytes $pmk }
            Write-Host 'PMK передан драйверу (временный раздел).'
        }
        'Drop' { Remove-Key 'LocalMachine' $Service }
        'Find' {
            $pmk = Read-Pmk $Store
            try { $found = Find-Pmk $pmk $Files } finally { Clear-Bytes $pmk }
            if ($found) { Write-Host 'PMK в трассе: ЕСТЬ' -ForegroundColor Red; exit 3 }
            Write-Host 'PMK в трассе: нет' -ForegroundColor Green
        }
        'Delete' {
            if (Test-Path -LiteralPath $Store) { Remove-Item -LiteralPath $Store }
            Write-Host 'Сохранённый ключ удалён.'
        }
        'SelfTest' {
            $dir = Join-Path $env:TEMP ('wpa-key-' + [Guid]::NewGuid().ToString('N'))
            New-Item -ItemType Directory $dir | Out-Null
            $test = 'Software\wcn7850-selftest'
            try {
                # вектор PBKDF2 из IEEE 802.11 Annex J.4
                $s = New-Object Security.SecureString
                'ThisIsAPassword'.ToCharArray() | ForEach-Object { $s.AppendChar($_) }
                $pmk = New-Pmk (Get-Passphrase $s) 'ThisIsASSID'
                $want = '0DC0D6EB90555ED6419756B9A15EC3E3209B63DF707DD508D14581F8982721AF'
                Assert-That (([BitConverter]::ToString($pmk) -replace '-', '') -eq $want) 'PBKDF2'
                $f = Join-Path $dir 'sub\k.dpapi'
                Save-Pmk $pmk $f
                Assert-That (([BitConverter]::ToString((Read-Pmk $f)) -replace '-', '') -eq $want) 'DPAPI'
                Assert-That (-not (Find-Pmk $pmk @($f))) 'файл DPAPI содержит ключ'
                Assert-That ([Linq.Enumerable]::SequenceEqual([byte[]]$pmk, [byte[]](Read-Pmk $f))) 'сравнение'
                # поиск: каждая форма находится, чужое - нет
                $pad = $Latin1.GetBytes('x' * 1001)
                $cases = @(, $pmk) + @(, [byte[]]$pmk[16..31]) + @(, $Latin1.GetBytes('0x' + $want)) +
                         @(, $Latin1.GetBytes($want.ToLower())) + @(, [Text.Encoding]::Unicode.GetBytes($want.Substring(0, 32)))
                $n = 0
                foreach ($c in $cases) {
                    $f = Join-Path $dir "c$(++$n)"
                    [IO.File]::WriteAllBytes($f, [byte[]]($pad + $c + $pad))
                    Assert-That (Find-Pmk $pmk @($f)) "поиск, форма $n"
                }
                $f = Join-Path $dir 'none'
                [IO.File]::WriteAllBytes($f, [byte[]]($pad + [byte[]]$pmk[0..14] + $pad))
                Assert-That (-not (Find-Pmk $pmk @($f))) 'ложная находка'
                # временный раздел, в HKCU
                [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($test).Dispose()
                Write-Key 'CurrentUser' $test $pmk
                $k = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey("$test\WpaKey")
                Assert-That ($k -and (([BitConverter]::ToString($k.GetValue('Pmk')) -replace '-', '') -eq $want) -and
                             $k.GetValueKind('Pmk') -eq 'Binary') 'раздел не записан'
                $rules = @($k.GetAccessControl().GetAccessRules($true, $true, [Security.Principal.SecurityIdentifier]) | ForEach-Object { $_.IdentityReference.Value } | Sort-Object)
                Assert-That (($rules -join ',') -eq 'S-1-5-18,S-1-5-32-544') "права раздела: $($rules -join ',')"
                $k.Dispose()
                Write-Key 'CurrentUser' $test $pmk      # повторно поверх старого
                Remove-Key 'CurrentUser' $test
                Remove-Key 'CurrentUser' $test          # уже нет - не ошибка
                Assert-That (-not [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey("$test\WpaKey")) 'раздел не удалён'
                Write-Host 'SelfTest: PASS' -ForegroundColor Green
            } finally {
                [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($test, $false)
                Remove-Item -Recurse -Force $dir
            }
        }
        default { Get-Help $PSCommandPath; Write-Host 'Владелец: wpa-key.ps1 -Set' }
    }
} catch {
    Write-Host "Ошибка: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
exit 0
