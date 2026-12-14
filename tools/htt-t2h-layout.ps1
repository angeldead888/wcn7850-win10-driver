<#
  Раскладка кадра HTT T2H по эталонам: слова LE, тип по HTT_T2H_MSG_TYPE и все символы
  qwz/ath12k, которые описывают поля этого типа (по имени из enum htt_t2h_msg_type).
    powershell -ExecutionPolicy Bypass -File tools\htt-t2h-layout.ps1 -Hex 0x3000000011000B0245034705CD03030600000000 -Out build\t2h-0x30.md
#>
param([Parameter(Mandatory)][string]$Hex, [string]$Out)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$h = $Hex -replace '^0x', ''
$b = for ($i = 0; $i -lt $h.Length; $i += 2) { [Convert]::ToByte($h.Substring($i, 2), 16) }
$words = for ($i = 0; $i + 3 -lt $b.Count; $i += 4) { [BitConverter]::ToUInt32([byte[]]$b[$i..($i + 3)], 0) }
$type = $words[0] -band 0xFF
$refs = [ordered]@{ qwz = @('build\m2-reference\qwzreg.h', 'build\m2-reference\qwz.c')
                    ath12k = @(Get-ChildItem build\ath12k-reference\*.h, build\ath12k-reference\*.c -EA SilentlyContinue | % FullName) }
$rows = New-Object Collections.Generic.List[string]
$rows.Add("# HTT T2H 0x$('{0:X2}' -f $type): раскладка по эталонам (tools/htt-t2h-layout.ps1)")
$rows.Add('')
$rows.Add("Кадр $($b.Count) байт, слова little-endian:")
$rows.Add('')
$rows.Add('| Слово | Смещение | Значение |')
$rows.Add('|---|---|---|')
for ($i = 0; $i -lt $words.Count; $i++) { $rows.Add("| $i | $($i * 4) | 0x$('{0:X8}' -f $words[$i]) |") }
$rows.Add('')
foreach ($side in $refs.Keys) {
    $text = ($refs[$side] | % { Get-Content $_ -Raw }) -join "`n"
    $m = [regex]::Match($text, "(?m)^\s*(HTT_T2H_MSG_TYPE_\w+)\s*=\s*0x0*$('{0:x}' -f $type)\s*,")
    if (-not $m.Success) { $rows.Add("**${side}:** тип 0x$('{0:X2}' -f $type) в enum htt_t2h_msg_type отсутствует; обработчик уходит в default."); $rows.Add(''); continue }
    $name = $m.Groups[1].Value
    $stem = $name -replace '^HTT_T2H_MSG_TYPE_', '' -replace '_IND$', ''
    $uses = [regex]::Matches($text, "(?m)^.*\b$name\b.*$") | % { $_.Value.Trim() }
    $fields = [regex]::Matches($text, "(?m)^\s*#define\s+(HTT_T2H_\w*$stem\w*)\s+([^\n]+)$") | % { "``$($_.Groups[1].Value)`` = ``$($_.Groups[2].Value.Trim())``" }
    $structs = [regex]::Matches($text, "(?m)^struct\s+(\w*$($stem.ToLower())\w*)\s*\{") | % { "``struct $($_.Groups[1].Value)``" }
    $rows.Add("**${side}:** ``$name``. Упоминания: " + (($uses | % { "``$_``" }) -join '; ') + '.')
    $rows.Add('')
    $rows.Add("Поля (#define с «$stem»): " + $(if ($fields) { $fields -join ', ' } else { 'нет' }) + '. Структуры: ' + $(if ($structs) { $structs -join ', ' } else { 'нет' }) + '.')
    $rows.Add('')
}
$rows.Add('Вне слова 0 эталоны полей не задают: значения слов 1–4 не интерпретируются.')
$text = ($rows -join "`n") + "`n"
if ($Out) { [IO.File]::WriteAllText((Join-Path (Get-Location) $Out), $text, (New-Object Text.UTF8Encoding $false)); "written $Out" } else { $text }
