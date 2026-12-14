<#
  Константы цепочки M4 (скан): для каждой функции qwz.c собирает использованные
  WMI_TAG_*, *_CMDID, *_EVENTID, HTT_*_MSG_TYPE_*, WMI_*PARAM_* и считает их значения
  по qwzreg.h (вычислитель из tools/wcn-constants.ps1), сверяя с ath12k wmi.h.
    powershell -ExecutionPolicy Bypass -File tools\m4-symbols.ps1 -Out build\m4-symbols.md
#>
param([string]$Out = 'build\m4-symbols.md',
      [string[]]$EventIds = @('0x3001', '0x4002', '0x4010', '0x4011', '0x5001', '0x601A', '0x7001', '0x1D00A', '0x1D011'))
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$gen = Get-Content tools\wcn-constants.ps1 -Raw -Encoding UTF8
$lib = $gen.Substring(0, $gen.IndexOf('$q = Read-Symbols'))
$lib = $lib -replace '(?s)^.*?\$ErrorActionPreference = ''Stop''', ''
$lib = $lib -replace 'Set-Location \(Split-Path \$PSScriptRoot -Parent\)', ''
. ([scriptblock]::Create($lib))

$q = Read-Symbols build\m2-reference\qwzreg.h
$a = Read-Symbols build\ath12k-reference\wmi.h
$c = Get-Content build\m2-reference\qwz.c
$funcs = 'qwz_wmi_pdev_set_param', 'qwz_wmi_send_dfs_phyerr_offload_enable_cmd',
    'qwz_dp_tx_htt_h2t_ppdu_stats_req', 'qwz_wmi_send_scan_chan_list_cmd', 'qwz_wmi_pdev_lro_cfg',
    'qwz_wmi_vdev_create', 'qwz_wmi_vdev_set_param_cmd', 'qwz_wmi_set_sta_ps_param',
    'qwz_wmi_pdev_set_ps_mode', 'qwz_mac_op_start', 'qwz_mac_op_add_interface', 'qwz_mac_txpower_recalc',
    'qwz_mac_op_update_vif_offload', 'qwz_wmi_send_scan_start_cmd', 'qwz_wmi_send_scan_stop_cmd',
    'qwz_scan_event', 'qwz_mgmt_rx_event', 'qwz_reg_chan_list_event',
    'qwz_pull_reg_chan_list_ext_update_ev', 'qwz_wmi_tlv_op_rx', 'qwz_dp_tx_htt_srng_setup',
    'qwz_dp_tx_htt_rx_filter_setup', 'qwz_dp_rx_htt_setup', 'qwz_dp_htt_htc_t2h_msg_handler',
    'qwz_pull_scan_ev', 'qwz_wmi_tlv_mgmt_rx_parse', 'qwz_pull_mgmt_rx_params_tlv', 'qwz_wmi_start_scan_init',
    'qwz_set_antenna', 'qwz_pull_mac_phy_cap_svc_ready_ext', 'qwz_wmi_tlv_hw_mode_caps'
$pat = '\b(WMI_TAG_\w+|WMI_\w+_CMDID|WMI_\w+_EVENTID|HTT_\w*MSG_TYPE_\w+|WMI_PDEV_PARAM_\w+|WMI_VDEV_PARAM_\w+|WMI_STA_PS_\w+|WMI_VDEV_TYPE_\w+|WMI_SCAN_\w+|WMI_HOST_SCAN_\w+|WMI_TLV_SERVICE_\w+|WMI_REG_\w+|ATH12K_SCAN_ID)\b'
$rows = New-Object Collections.Generic.List[string]
$rows.Add('# Константы M4 из qwz (скрипт tools/m4-symbols.ps1)')
$rows.Add('')
$rows.Add('Значение посчитано по `qwzreg.h`, сверено с ath12k `wmi.h`. «—» — символа в ath12k нет или он не числовой. Строки qwz.c — место использования.')
$rows.Add('')
$bad = 0
foreach ($f in $funcs) {
    $start = -1
    for ($i = 0; $i -lt $c.Count; $i++) { if ($c[$i] -match "^$f\(") { $start = $i; break } }
    if ($start -lt 0) { $rows.Add("## $f — не найдена"); $rows.Add(''); continue }
    $end = $start; while ($end -lt $c.Count -and $c[$end] -ne '}') { $end++ }
    $seen = [ordered]@{}
    for ($i = $start; $i -le $end; $i++) {
        foreach ($m in [regex]::Matches($c[$i], $pat)) { if (-not $seen.Contains($m.Value)) { $seen[$m.Value] = $i + 1 } }
    }
    $rows.Add("## $f (qwz.c:$($start + 1)-$($end + 1))")
    $rows.Add('')
    if (-not $seen.Count) { $rows.Add('Констант по шаблону нет.'); $rows.Add(''); continue }
    $rows.Add('| Символ | qwz | qwzreg.h | ath12k | qwz.c |')
    $rows.Add('|---|---|---|---|---|')
    foreach ($s in $seen.Keys) {
        $qr = Get-Ref $q $s; $ar = Get-Ref $a $s
        $qv = if ($null -ne $qr -and $null -ne $qr.Value) { '0x{0:X}' -f [int64]$qr.Value } else { '—' }
        $av = if ($null -ne $ar -and $null -ne $ar.Value) { '0x{0:X}' -f [int64]$ar.Value } else { '—' }
        $ql = if ($null -ne $qr -and $qr.Line) { $qr.Line } else { '—' }
        if ($qv -ne '—' -and $av -ne '—' -and $qv -ne $av) { $av += ' **≠**'; $bad++ }
        $rows.Add("| ``$s`` | $qv | $ql | $av | $($seen[$s]) |")
    }
    $rows.Add('')
}
# Reverse lookup: names of WMI event ids seen in the runs, computed only from the enums.
$rows.Add('## WMI события по id (обратный поиск)')
$rows.Add('')
$rows.Add('Имя найдено перебором всех `*_EVENTID` с вычисленным значением; ручной подсчёт по enum не используется.')
$rows.Add('')
$rows.Add('| Id | qwz | qwzreg.h | ath12k | wmi.h |')
$rows.Add('|---|---|---|---|---|')
foreach ($id in $EventIds) {
    $want = [Convert]::ToInt64(($id -replace '^0[xX]', ''), 16)
    $found = @{}
    foreach ($side in @(@{ N = 'q'; S = $q }, @{ N = 'a'; S = $a })) {
        $names = @($side.S.Value.Keys) + @($side.S.Raw.Keys) | Where-Object { $_ -match '_EVENTID$' } | Sort-Object -Unique
        $hit = foreach ($n in $names) { $r = Get-Ref $side.S $n; if ($null -ne $r -and $r.Value -eq $want) { $n } }
        $found[$side.N] = @($hit)
    }
    $qn = if ($found.q.Count) { ($found.q | ForEach-Object { "``$_``" }) -join ', ' } else { '—' }
    $an = if ($found.a.Count) { ($found.a | ForEach-Object { "``$_``" }) -join ', ' } else { '—' }
    $ql = if ($found.q.Count) { ($found.q | ForEach-Object { $q.Line[$_] }) -join ', ' } else { '—' }
    $al = if ($found.a.Count) { ($found.a | ForEach-Object { $a.Line[$_] }) -join ', ' } else { '—' }
    if ($found.q.Count -ne 1 -or ($found.a.Count -and ($found.a -join ',') -ne ($found.q -join ','))) { $bad++ }
    $rows.Add(('| 0x{0:X} | {1} | {2} | {3} | {4} |' -f $want, $qn, $ql, $an, $al))
}
$rows.Add('')
$rows.Add("Расхождений qwz/ath12k: $bad.")
[IO.File]::WriteAllText((Join-Path (Get-Location) $Out), ($rows -join "`n") + "`n", (New-Object Text.UTF8Encoding $false))
"$Out written, mismatches=$bad"
