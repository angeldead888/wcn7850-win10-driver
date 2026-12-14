<#
  Протокольные константы WCN7850 из эталонов, без ручного подсчёта enum.

  Генерация src\wmi_tags.h и таблицы WMI (qwz -- источник, ath12k -- сверка):
    powershell -ExecutionPolicy Bypass -File tools\wcn-constants.ps1 -Version 0.7.0.26
  Результат:
    src\wmi_tags.h                         -- значения, строки qwzreg.h; править только этим скриптом
    build\wmi-constants-<Version>.md       -- таблица "константа = значение = строка qwzreg.h"
    build\constants-audit-<Version>.md     -- аудит прочих констант (HTC, HTT, QMI/WLFW, QRTR, CE)
  Расхождение qwz и ath12k по WMI -- ошибка, файлы не пишутся.
#>
param(
    [Parameter(Mandatory)][string]$Version,
    [string]$Qwz    = 'build\m2-reference\qwzreg.h',
    [string]$QwzPci = 'build\m2-reference\qwz-if_qwz_pci.c',   # M7-7: MHI registers (MHI_CTRL, MHI_STATUS, MHI_STATE_*)
    [string]$Ath12k = 'build\ath12k-reference\wmi.h'
)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)

# ---------------- Вычисление выражений C (целые, без побочных эффектов) ----------------
function Expand-Macros([string]$e) {
    $e = [regex]::Replace($e, '\((?:const\s+)?(?:int|unsigned(?:\s+int)?|uint(?:8|16|32|64)_t|u(?:8|16|32|64)|long)\)', '')
    for ($i = 0; $i -lt 8; ++$i) {
        $before = $e
        $e = [regex]::Replace($e, '\bSVC\(\s*([^,()]+)\s*,\s*([^()]+?)\s*\)', '((($1) << 8) | ($2))')
        $e = [regex]::Replace($e, '\b(?:WMI_TLV_CMD|WMI_EVT_GRP_START_ID)\(\s*([^()]+?)\s*\)', '((($1) << 12) | 1)')
        $e = [regex]::Replace($e, '\bBIT\(\s*([^()]+?)\s*\)', '(1 << ($1))')
        $e = [regex]::Replace($e, '\bGENMASK\(\s*([^,()]+?)\s*,\s*([^()]+?)\s*\)', '((((1 << (($1) - ($2) + 1)) - 1) << ($2)))')
        if ($e -eq $before) { break }
    }
    return $e
}

function Get-Tokens([string]$e) {
    $out = New-Object System.Collections.Generic.List[string]
    foreach ($m in [regex]::Matches($e, '0[xX][0-9A-Fa-f]+[uUlL]*|\d+[uUlL]*|[A-Za-z_]\w*|<<|>>|[-+*/|&()~]|\S')) { $out.Add($m.Value) }
    return ,$out
}

function Invoke-CExpr([string]$expr, [scriptblock]$resolve) {
    $script:tok = Get-Tokens (Expand-Macros $expr); $script:pos = 0
    $v = Read-Or $resolve
    if ($script:pos -ne $script:tok.Count) { throw "лишние токены в '$expr'" }
    return $v
}
function Peek { if ($script:pos -lt $script:tok.Count) { $script:tok[$script:pos] } else { '' } }
function Take { $t = Peek; $script:pos++; return $t }
function Read-Or($r)    { $v = Read-And $r;   while ((Peek) -eq '|')  { [void](Take); $v = $v -bor (Read-And $r) };   $v }
function Read-And($r)   { $v = Read-Shift $r; while ((Peek) -eq '&')  { [void](Take); $v = $v -band (Read-Shift $r) }; $v }
function Read-Shift($r) { $v = Read-Add $r
    while ((Peek) -in '<<','>>') { $op = Take; $n = [int](Read-Add $r); $v = if ($op -eq '<<') { $v -shl $n } else { $v -shr $n } }; $v }
function Read-Add($r)   { $v = Read-Mul $r
    while ((Peek) -in '+','-') { $op = Take; $w = Read-Mul $r; $v = if ($op -eq '+') { $v + $w } else { $v - $w } }; $v }
function Read-Mul($r)   { $v = Read-Unary $r
    while ((Peek) -in '*','/') { $op = Take; $w = Read-Unary $r; $v = if ($op -eq '*') { $v * $w } else { [math]::Floor($v / $w) } }; [int64]$v }
function Read-Unary($r) {
    switch (Peek) { '-' { [void](Take); return -(Read-Unary $r) } '~' { [void](Take); return -bnot (Read-Unary $r) } '+' { [void](Take); return (Read-Unary $r) } }
    return Read-Primary $r
}
function Read-Primary($r) {
    $t = Take
    if ($t -eq '(') { $v = Read-Or $r; if ((Take) -ne ')') { throw 'нет )' }; return $v }
    if ($t -match '^0[xX]([0-9A-Fa-f]+)') { return [int64]::Parse($Matches[1], 'HexNumber') }
    if ($t -match '^(\d+)') { return [int64]$Matches[1] }
    if ($t -match '^[A-Za-z_]\w*$') { return [int64](& $r $t) }
    throw "неизвестный токен '$t'"
}

# ---------------- Таблица символов файла: #define и enum, со строками ----------------
function Read-Symbols([string]$Path) {
    $raw = Get-Content $Path -Raw
    $text = [regex]::Replace($raw, '/\*.*?\*/', { param($m) ($m.Value -replace '[^\n]', '') }, 'Singleline')
    $text = [regex]::Replace($text, '//[^\n]*', '')
    $sym = @{ File = (Split-Path $Path -Leaf); Raw = @{}; Line = @{}; Value = @{} }
    $lines = $text -split "`n"
    for ($i = 0; $i -lt $lines.Count; ++$i) {
        if ($lines[$i] -match '^\s*#\s*define\s+([A-Za-z_]\w*)\s+([^\\\r]+?)\s*$' -and -not $sym.Raw.ContainsKey($Matches[1])) {
            $sym.Raw[$Matches[1]] = $Matches[2]; $sym.Line[$Matches[1]] = $i + 1
        }
    }
    $resolve = {
        param($n)
        if ($sym.Value.ContainsKey($n)) { return $sym.Value[$n] }
        if ($sym.Raw.ContainsKey($n)) { $v = Invoke-CExpr $sym.Raw[$n] $resolve; $sym.Value[$n] = $v; return $v }
        throw "символ $n не определён в $($sym.File)"
    }.GetNewClosure()
    $sym.Resolve = $resolve
    foreach ($m in [regex]::Matches($text, 'enum\s*\w*\s*\{([^{}]*)\}')) {
        $body = $m.Groups[1]; $next = [int64]0
        $offset = $body.Index; $baseLine = ($text.Substring(0, $offset) -split "`n").Count
        $parts = @(); $depth = 0; $cur = New-Object System.Text.StringBuilder
        foreach ($ch in $body.Value.ToCharArray()) {
            if ($ch -eq '(') { ++$depth } elseif ($ch -eq ')') { --$depth }
            if ($ch -eq ',' -and $depth -eq 0) { $parts += $cur.ToString(); [void]$cur.Clear() } else { [void]$cur.Append($ch) }
        }
        $parts += $cur.ToString()
        foreach ($part in $parts) {
            $lead = ($part.Length - $part.TrimStart().Length)
            $lineNo = $baseLine + (($body.Value.Substring(0, $offset - $body.Index + $lead) -split "`n").Count - 1)
            $offset += $part.Length + 1
            $e = $part.Trim(); if (!$e) { continue }
            if ($e -notmatch '^([A-Za-z_]\w*)\s*(?:=\s*(.+))?$') { $next = $null; continue }
            $name = $Matches[1]; $x = $Matches[2]
            try { $v = if ($x) { Invoke-CExpr $x $resolve } elseif ($null -ne $next) { $next } else { throw 'нет базы' } }
            catch { $next = $null; continue }
            if (-not $sym.Value.ContainsKey($name)) { $sym.Value[$name] = $v; $sym.Line[$name] = $lineNo }
            $next = $v + 1
        }
    }
    return $sym
}

function Get-Ref($sym, [string]$name) {
    try { return [pscustomobject]@{ Value = (& $sym.Resolve $name); Line = $sym.Line[$name] } }
    catch { return $null }
}

$q = Read-Symbols $Qwz
$a = Read-Symbols $Ath12k
$p = Read-Symbols $QwzPci   # M7-7: symbols missing in qwzreg.h are looked up here (the Line column names the file)

# Самопроверка подсчёта: явный якорь 0x301 и элемент перед ним.
if ((Get-Ref $q 'WMI_TAG_PDEV_PEER_PKTLOG_FILTER_CMD').Value -ne 0x301 -or (Get-Ref $q 'WMI_TAG_NDP_EVENT').Value -ne 0x300) {
    throw 'самопроверка enum wmi_tlv_tag не прошла'
}

# ---------------- WMI: генерируемые константы ----------------
$wmi = @(
    @('WcnWmiTagArrayU32',          'WMI_TAG_ARRAY_UINT32'),
    @('WcnWmiTagArrayStruct',       'WMI_TAG_ARRAY_STRUCT'),
    @('WcnWmiTagServiceReady',      'WMI_TAG_SERVICE_READY_EVENT'),
    @('WcnWmiTagHostMemReq',        'WMI_TAG_WLAN_HOST_MEM_REQ'),
    @('WcnWmiTagReady',             'WMI_TAG_READY_EVENT'),
    @('WcnWmiTagInit',              'WMI_TAG_INIT_CMD'),
    @('WcnWmiTagResource',          'WMI_TAG_RESOURCE_CONFIG'),
    @('WcnWmiTagHostMemChunk',      'WMI_TAG_WLAN_HOST_MEMORY_CHUNK'),
    @('WcnWmiTagServiceExt',        'WMI_TAG_SERVICE_READY_EXT_EVENT'),
    @('WcnWmiTagHwModeCommand',     'WMI_TAG_PDEV_SET_HW_MODE_CMD'),
    @('WcnWmiTagHwModeResponse',    'WMI_TAG_PDEV_SET_HW_MODE_RESPONSE_EVENT'),
    @('WcnWmiTagHwMode',            'WMI_TAG_HW_MODE_CAPABILITIES'),
    @('WcnWmiTagSocHwMode',         'WMI_TAG_SOC_MAC_PHY_HW_MODE_CAPS'),
    @('WcnWmiTagServiceAvailable',  'WMI_TAG_SERVICE_AVAILABLE_EVENT'),
    @('WcnWmiTagServiceExt2',       'WMI_TAG_SERVICE_READY_EXT2_EVENT'),
    @('WcnWmiServiceReady',         'WMI_SERVICE_READY_EVENTID'),
    @('WcnWmiReady',                'WMI_READY_EVENTID'),
    @('WcnWmiAvailable',            'WMI_SERVICE_AVAILABLE_EVENTID'),
    @('WcnWmiServiceExt',           'WMI_SERVICE_READY_EXT_EVENTID'),
    @('WcnWmiServiceExt2',          'WMI_SERVICE_READY_EXT2_EVENTID'),
    @('WcnWmiHwModeResponse',       'WMI_PDEV_SET_HW_MODE_RESP_EVENTID'),
    @('WcnWmiCmdInit',              'WMI_INIT_CMDID'),
    @('WcnWmiCmdSetHwMode',         'WMI_PDEV_SET_HW_MODE_CMDID'),
    @('WcnWmiTagPdevSetParam',      'WMI_TAG_PDEV_SET_PARAM_CMD'),
    @('WcnWmiTagDfsPhyerrOffload',  'WMI_TAG_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMD'),
    @('WcnWmiTagScanChanList',      'WMI_TAG_SCAN_CHAN_LIST_CMD'),
    @('WcnWmiTagChannel',           'WMI_TAG_CHANNEL'),
    @('WcnWmiTagLroInfo',           'WMI_TAG_LRO_INFO_CMD'),
    @('WcnWmiCmdPdevSetParam',      'WMI_PDEV_SET_PARAM_CMDID'),
    @('WcnWmiCmdDfsPhyerrOffload',  'WMI_PDEV_DFS_PHYERR_OFFLOAD_ENABLE_CMDID'),
    @('WcnWmiCmdScanChanList',      'WMI_SCAN_CHAN_LIST_CMDID'),
    @('WcnWmiCmdLroConfig',         'WMI_LRO_CONFIG_CMDID'),
    @('WcnWmiPdevParamPmfQos',      'WMI_PDEV_PARAM_PMF_QOS'),
    @('WcnWmiPdevParamDynamicBw',   'WMI_PDEV_PARAM_DYNAMIC_BW'),
    @('WcnWmiPdevParamArpAcOverride', 'WMI_PDEV_PARAM_ARP_AC_OVERRIDE'),
    @('WcnWmiPdevParamMeshMcast',   'WMI_PDEV_PARAM_MESH_MCAST_ENABLE'),
    @('WcnWmiServiceExt2Bit',       'WMI_TLV_SERVICE_EXT2_MSG'),
    @('WcnWmiServiceRegCcExt',      'WMI_TLV_SERVICE_REG_CC_EXT_EVENT_SUPPORT'),
    @('WcnWmiServicePeerMetadataV1', 'WMI_TLV_SERVICE_PEER_METADATA_V1A_V1B_SUPPORT'),
    @('WcnWmiMemMax',               'WMI_MAX_MEM_REQS'),
    @('WcnWmiServiceSegmentWords',  'WMI_SERVICE_SEGMENT_BM_SIZE32'),
    # M4c (0.7.0.31): SERVICE_READY_EXT capabilities, set_antenna, add_interface.
    @('WcnWmiTagMacPhyCaps',        'WMI_TAG_MAC_PHY_CAPABILITIES'),
    @('WcnWmiTagSocHalRegCaps',     'WMI_TAG_SOC_HAL_REG_CAPABILITIES'),
    @('WcnWmiHwModeSingle',         'WMI_HOST_HW_MODE_SINGLE'),
    @('WcnWmiHwModeMax',            'WMI_HOST_HW_MODE_MAX'),
    @('WcnWmiHwModeDbsSbsPri',      'WMI_HOST_HW_MODE_DBS_SBS_PRI'),
    @('WcnWmiHwModeDbsPri',         'WMI_HOST_HW_MODE_DBS_PRI'),
    @('WcnWmiHwModeDbsOrSbsPri',    'WMI_HOST_HW_MODE_DBS_OR_SBS_PRI'),
    @('WcnWmiHwModeSbsPri',         'WMI_HOST_HW_MODE_SBS_PRI'),
    @('WcnWmiHwModeSbsPassivePri',  'WMI_HOST_HW_MODE_SBS_PASSIVE_PRI'),
    @('WcnWmiHwModeSinglePri',      'WMI_HOST_HW_MODE_SINGLE_PRI'),
    @('WcnWmiHwModeMaxPri',         'WMI_HOST_HW_MODE_MAX_PRI'),
    @('WcnWmiHwModeDbs',            'WMI_HOST_HW_MODE_DBS'),
    @('WcnWmiHwModeSbsPassive',     'WMI_HOST_HW_MODE_SBS_PASSIVE'),
    @('WcnWmiHwModeSbs',            'WMI_HOST_HW_MODE_SBS'),
    @('WcnWmiHwModeDbsSbs',         'WMI_HOST_HW_MODE_DBS_SBS'),
    @('WcnWmiHwModeDbsOrSbs',       'WMI_HOST_HW_MODE_DBS_OR_SBS'),
    @('WcnWmiMaxRadios',            'MAX_RADIOS', 'qwz'),
    @('WcnWmiWlan2gCap',            'WMI_HOST_WLAN_2G_CAP', 'qwz'),
    @('WcnWmiWlan5gCap',            'WMI_HOST_WLAN_5G_CAP', 'qwz'),
    @('WcnWmiServiceMbssInVdevStart', 'WMI_TLV_SERVICE_MBSS_PARAM_IN_VDEV_START_SUPPORT'),
    @('WcnWmiPdevParamTxChainMask', 'WMI_PDEV_PARAM_TX_CHAIN_MASK'),
    @('WcnWmiPdevParamRxChainMask', 'WMI_PDEV_PARAM_RX_CHAIN_MASK'),
    @('WcnWmiPdevParamTxPower2g',   'WMI_PDEV_PARAM_TXPOWER_LIMIT2G'),
    @('WcnWmiPdevParamTxPower5g',   'WMI_PDEV_PARAM_TXPOWER_LIMIT5G'),
    @('WcnWmiTagVdevCreate',        'WMI_TAG_VDEV_CREATE_CMD'),
    @('WcnWmiTagVdevTxrxStreams',   'WMI_TAG_VDEV_TXRX_STREAMS'),
    @('WcnWmiTagVdevSetParam',      'WMI_TAG_VDEV_SET_PARAM_CMD'),
    @('WcnWmiTagStaPsParam',        'WMI_TAG_STA_POWERSAVE_PARAM_CMD'),
    @('WcnWmiTagStaPsMode',         'WMI_TAG_STA_POWERSAVE_MODE_CMD'),
    @('WcnWmiCmdVdevCreate',        'WMI_VDEV_CREATE_CMDID'),
    @('WcnWmiCmdVdevSetParam',      'WMI_VDEV_SET_PARAM_CMDID'),
    @('WcnWmiCmdStaPsParam',        'WMI_STA_POWERSAVE_PARAM_CMDID'),
    @('WcnWmiCmdStaPsMode',         'WMI_STA_POWERSAVE_MODE_CMDID'),
    @('WcnWmiVdevTypeSta',          'WMI_VDEV_TYPE_STA'),
    @('WcnWmiVdevSubtypeNone',      'WMI_VDEV_SUBTYPE_NONE'),
    @('WcnWmiVdevFlagsNonMbssidAp', 'WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP', 'qwz'),
    @('WcnWmiBandMax',              'WMI_NUM_SUPPORTED_BAND_MAX'),
    @('WcnWmiBand2g',               'WMI_TPC_CHAINMASK_CONFIG_BAND_2G'),
    @('WcnWmiBand5g',               'WMI_TPC_CHAINMASK_CONFIG_BAND_5G'),
    @('WcnWmiVdevParamTxEncap',     'WMI_VDEV_PARAM_TX_ENCAP_TYPE'),
    @('WcnWmiVdevParamRxDecap',     'WMI_VDEV_PARAM_RX_DECAP_TYPE'),
    @('WcnWmiVdevParamNss',         'WMI_VDEV_PARAM_NSS'),
    @('WcnWmiVdevParamRts',         'WMI_VDEV_PARAM_RTS_THRESHOLD'),
    @('WcnWmiTxrxNativeWifi',       'ATH12K_HW_TXRX_NATIVE_WIFI'),
    @('WcnWmiStaPsRxWakePolicy',    'WMI_STA_PS_PARAM_RX_WAKE_POLICY'),
    @('WcnWmiStaPsRxWake',          'WMI_STA_PS_RX_WAKE_POLICY_WAKE'),
    @('WcnWmiStaPsTxWakeThreshold', 'WMI_STA_PS_PARAM_TX_WAKE_THRESHOLD'),
    @('WcnWmiStaPsTxWakeAlways',    'WMI_STA_PS_TX_WAKE_THRESHOLD_ALWAYS'),
    @('WcnWmiStaPsPspollCount',     'WMI_STA_PS_PARAM_PSPOLL_COUNT'),
    @('WcnWmiStaPsPspollNoMax',     'WMI_STA_PS_PSPOLL_COUNT_NO_MAX'),
    @('WcnWmiStaPsModeDisabled',    'WMI_STA_PS_MODE_DISABLED')
)
$rows = foreach ($w in $wmi) {
    $rq = Get-Ref $q $w[1]; $ra = Get-Ref $a $w[1]
    if (!$rq) { throw "$($w[1]) не найден в qwz" }
    # Third element 'qwz': the symbol exists only in qwzreg.h (ath12k uses another name or a literal).
    if (!$ra -and $w.Count -lt 3) { throw "$($w[1]) не найден в ath12k" }
    if ($ra -and $w.Count -ge 3) { throw "$($w[1]) помечен 'только qwz', но есть в ath12k" }
    if ($ra -and $rq.Value -ne $ra.Value) { throw "$($w[1]): qwz=$($rq.Value) ath12k=$($ra.Value)" }
    [pscustomobject]@{ Name = $w[0]; Ref = $w[1]; Value = $rq.Value; QLine = $rq.Line; ALine = $(if ($ra) { $ra.Line } else { 'только qwz' }) }
}

$h = New-Object System.Text.StringBuilder
[void]$h.AppendLine('/* Generated by tools/wcn-constants.ps1 from build/m2-reference/qwzreg.h,')
[void]$h.AppendLine('   checked against build/ath12k-reference/wmi.h. Do not edit by hand. */')
[void]$h.AppendLine('#ifndef WCN_WMI_TAGS_H')
[void]$h.AppendLine('#define WCN_WMI_TAGS_H')
[void]$h.AppendLine('enum {')
for ($i = 0; $i -lt $rows.Count; ++$i) {
    $r = $rows[$i]; $sep = if ($i -lt $rows.Count - 1) { ',' } else { '' }
    [void]$h.AppendLine(('    {0} = 0x{1:X}{2} /* {3}, qwzreg.h:{4} */' -f $r.Name, $r.Value, $sep, $r.Ref, $r.QLine))
}
[void]$h.AppendLine('};')
[void]$h.AppendLine('#endif')
[IO.File]::WriteAllText((Join-Path (Get-Location) 'src\wmi_tags.h'), $h.ToString().Replace("`r`n", "`n"), (New-Object Text.UTF8Encoding $false))

$t = @("# Константы WMI $Version", '',
       "Сгенерировано ``tools/wcn-constants.ps1`` из ``$Qwz``, сверено с ``$Ath12k`` (все значения совпали). Самопроверка enum: ``WMI_TAG_NDP_EVENT`` = 0x300 перед явным 0x301.", '',
       '| Константа | Значение | Символ | qwzreg.h | ath12k wmi.h |', '|---|---|---|---|---|')
$t += $rows | ForEach-Object { '| {0} | {1} (0x{1:X}) | {2} | {3} | {4} |' -f $_.Name, $_.Value, $_.Ref, $_.QLine, $_.ALine }
$t | Set-Content "build\wmi-constants-$Version.md" -Encoding UTF8

# ---------------- Аудит прочих констант (только список, без правок) ----------------
$srcSym = @{ Value = @{}; Line = @{}; File = @{} }
foreach ($f in Get-ChildItem src -Filter *.h) { }
$srcFiles = Get-ChildItem src -Include *.c, *.h -Recurse | Where-Object Name -ne 'wmi_tags.h'
$ourRaw = @{}
foreach ($f in $srcFiles) {
    $n = 0
    foreach ($line in Get-Content $f.FullName) {
        ++$n
        foreach ($m in [regex]::Matches($line, '\b((?:Wcn|Wlfw)\w+)\s*=\s*([^,};]+)')) {
            if (-not $ourRaw.ContainsKey($m.Groups[1].Value)) { $ourRaw[$m.Groups[1].Value] = @($m.Groups[2].Value.Trim(), "$($f.Name):$n") }
        }
    }
}
$ourResolve = { param($n) if ($ourRaw.ContainsKey($n)) { return Invoke-CExpr $ourRaw[$n][0] $ourResolve }; throw "нет $n" }
function Get-Our([string]$n) { if (!$ourRaw.ContainsKey($n)) { return $null }
    [pscustomobject]@{ Value = (Invoke-CExpr $ourRaw[$n][0] $ourResolve); Where = $ourRaw[$n][1] } }

# Наша константа (или литерал с местом) -> символ qwz. $null в символе = эталона локально нет.
$audit = @(
    @('HTC', 'WcnHtcHtt', 'ATH12K_HTC_SVC_ID_HTT_DATA_MSG'),
    @('HTC', 'WcnHtcWmi', 'ATH12K_HTC_SVC_ID_WMI_CONTROL'),
    @('HTC', 'WcnHtcEndpoints', 'ATH12K_HTC_EP_COUNT'),
    @('HTC', 'literal 1 (ce_m3a.c WcnDecodeHtcReady, msg id)', 'ATH12K_HTC_MSG_READY_ID', 1),
    @('HTC', 'literal 2 (wmi_m3b.c WcnHtcConnectBody)', 'ATH12K_HTC_MSG_CONNECT_SERVICE_ID', 2),
    @('HTC', 'literal 3 (wmi_m3b.c WcnHtcConnect)', 'ATH12K_HTC_MSG_CONNECT_SERVICE_RESP_ID', 3),
    @('HTC', 'literal 5 (wdi_miniport.c HtcSetup)', 'ATH12K_HTC_MSG_SETUP_COMPLETE_EX_ID', 5),
    @('HTC', 'literal 2 (wmi_m3b.c HTC trailer flag)', 'ATH12K_HTC_FLAG_TRAILER_PRESENT', 2),
    @('HTC', 'literal 1 (wmi_m3b.c credit report record id)', 'ATH12K_HTC_RECORD_CREDITS', 1),
    @('HTT', 'literal 0 (wmi_m3b.c WcnHttVersion, T2H type)', 'HTT_T2H_MSG_TYPE_VERSION_CONF', 0),
    @('HTT', 'literal 0 (wdi_miniport.c HttSendVersion, H2T type)', 'HTT_H2T_MSG_TYPE_VERSION_REQ', 0),
    @('HTT', 'literal 3 (wmi_m3b.c WcnHttVersion, major)', 'HTT_TARGET_VERSION_MAJOR', 3),
    @('QMI', 'WlfwRegister', 'QMI_WLANFW_IND_REGISTER_REQ_V01'),
    @('QMI', 'WlfwFwReady', 'QMI_WLFW_FW_READY_IND_V01'),
    @('QMI', 'WlfwTargetCap', 'QMI_WLANFW_CAP_REQ_V01'),
    @('QMI', 'WlfwBdf', 'QMI_WLANFW_BDF_DOWNLOAD_REQ_V01'),
    @('QMI', 'WlfwHostCap', 'QMI_WLANFW_HOST_CAP_REQ_V01'),
    @('QMI', 'WlfwRequestMemory', 'QMI_WLANFW_REQUEST_MEM_IND_V01'),
    @('QMI', 'WlfwRespondMemory', 'QMI_WLANFW_RESPOND_MEM_REQ_V01'),
    @('QMI', 'WlfwMemoryReady', 'QMI_WLFW_FW_MEM_READY_IND_V01'),
    @('QMI', 'WlfwFwInitDone', 'QMI_WLFW_FW_INIT_DONE_IND_V01'),
    @('QMI', 'WlfwM3', 'QMI_WLANFW_M3_INFO_REQ_V01'),
    @('QMI', 'WlfwWlanMode', 'QMI_WLANFW_WLAN_MODE_REQ_V01'),
    @('QMI', 'WlfwModeNormal', 'ATH12K_FIRMWARE_MODE_NORMAL'),
    @('QMI', 'WlfwModeOff', 'ATH12K_FIRMWARE_MODE_OFF'),
    @('QMI', 'WlfwWlanCfg', 'QMI_WLANFW_WLAN_CFG_REQ_V01'),
    @('QMI', 'WlfwWlanIni', 'QMI_WLANFW_WLAN_INI_REQ_V01'),
    @('QMI', 'WlfwMaxSegments', 'ATH12K_QMI_WLANFW_MAX_NUM_MEM_SEG_V01'),
    @('QMI', 'WlfwBdfChunk', 'QMI_WLANFW_MAX_DATA_SIZE_V01'),
    @('QMI', 'WlfwRegDb', 'ATH12K_QMI_BDF_TYPE_REGDB'),
    @('QMI', 'WlfwBoardFile', 'ATH12K_QMI_BDF_TYPE_ELF'),
    @('QMI', 'WcnWlfwService', 'ATH12K_QMI_WLFW_SERVICE_ID_V01'),
    @('QMI', 'WcnPhyCapability', 'QMI_WLANFW_PHY_CAP_REQ_V01'),
    @('QRTR', 'WcnQrtrData', 'QRTR_TYPE_DATA'),
    @('QRTR', 'WcnQrtrHello', 'QRTR_TYPE_HELLO'),
    @('QRTR', 'WcnQrtrBye', 'QRTR_TYPE_BYE'),
    @('QRTR', 'WcnQrtrNewServer', 'QRTR_TYPE_NEW_SERVER'),
    @('QRTR', 'WcnQrtrResume', 'QRTR_TYPE_RESUME_TX'),
    @('CE', 'WcnCeShadowBase', 'HAL_SHADOW_BASE_ADDR'),
    @('CE', 'WcnCeWindow', $null),
    @('CE', 'WcnCeWindowSelect', $null),
    @('CE', 'WcnCeWakeThreshold', $null),
    @('CE', 'literal 0x3004 (wdi_miniport.c ForceWake)', $null, 0x3004),
    @('MHI', 'WcnR1MhiCtrl', 'MHI_CTRL'),
    @('MHI', 'WcnR1MhiStatus', 'MHI_STATUS'),
    @('MHI', 'WcnR1MhiSysErr', 'MHI_STATUS_SYSERR_MASK'),
    @('MHI', 'WcnR2StateMask', 'MHI_CTRL_MHISTATE_MASK'),
    @('MHI', 'WcnR2StateShift', 'MHI_CTRL_MHISTATE_SHFT'),
    @('MHI', 'WcnR2StateMask', 'MHI_STATUS_MHISTATE_MASK'),
    @('MHI', 'WcnR2StateShift', 'MHI_STATUS_MHISTATE_SHFT'),
    @('MHI', 'WcnR2StateM0', 'MHI_STATE_M0'),
    @('MHI', 'WcnR2StateM3', 'MHI_STATE_M3'),
    @('MHI', 'WcnR3MhiReset', 'MHI_CTRL_RESET_MASK'),
    @('MHI', 'literal 0x28 (boot_mmio_windows.c WcnBindBootMmio, BHI base)', 'MHI_BHI_OFFSET', 0x28),
    @('MHI', 'WcnBhiIntVec', 'MHI_BHI_INTVEC'),
    @('MHI', 'WcnBhiExecEnv', 'MHI_BHI_EXECENV'),
    @('MHI', 'WcnR4BhieOffset', 'MHI_BHIE_OFFSET'),
    @('MHI', 'WcnR4BhieBase', $null),
    @('MHI', 'literal 0x360 = WcnR4BhieBase(0x324 qwz) + WcnR4TxVecDb', 'PCIE_TXVECDB', (0x324 + 0x3c)),
    @('MHI', 'literal 0x368 = 0x324 + WcnR4TxVecStatus', 'PCIE_TXVECSTATUS', (0x324 + 0x44)),
    @('MHI', 'literal 0x394 = 0x324 + WcnR4RxVecDb', 'PCIE_RXVECDB', (0x324 + 0x70)),
    @('MHI', 'literal 0x39C = 0x324 + WcnR4RxVecStatus', 'PCIE_RXVECSTATUS', (0x324 + 0x78)),
    @('WLAON', 'WcnR4Cookie', 'PCIE_Q6_COOKIE_ADDR'),
    @('WLAON', 'WcnR4WarmSwEntry', 'WLAON_WARM_SW_ENTRY'),
    @('WLAON', 'WcnR4SocReset', 'PCIE_SOC_GLOBAL_RESET'),
    @('WLAON', 'WcnR4SocResetV', 'PCIE_SOC_GLOBAL_RESET_V'),
    @('WLAON', 'literal 0x40000000 (WcnR4WindowSelect enable bit)', 'ATH12K_PCI_WINDOW_ENABLE_BIT', 0x40000000)
)
$out = @("# Аудит протокольных констант $Version", '',
         "Тот же разбор enum/#define, что для WMI, против ``$Qwz``. Код вне WMI не менялся.", '',
         '| Группа | Наша константа | Наше | Символ qwz | qwz | Строка | Итог |', '|---|---|---|---|---|---|---|')
$diff = @()
foreach ($x in $audit) {
    $ours = if ($x.Count -ge 4) { [pscustomobject]@{ Value = [int64]$x[3]; Where = '' } } else { Get-Our $x[1] }
    $ourText = if ($ours) { '{0} (0x{0:X})' -f $ours.Value } else { 'не найдено' }
    if (!$x[2]) { $out += "| $($x[0]) | $($x[1]) | $ourText | — | — | — | эталона нет локально |"; continue }
    $r = Get-Ref $q $x[2]; $at = ''
    if (!$r) { $r = Get-Ref $p $x[2]; if ($r) { $r.Line = "qwz-if_qwz_pci.c:$($r.Line)"; $at = 'pci' } }
    if (!$r) { $out += "| $($x[0]) | $($x[1]) | $ourText | $($x[2]) | не найден | — | проверить вручную |"; $diff += "$($x[1]): символ $($x[2]) не найден"; continue }
    $ok = $ours -and $ours.Value -eq $r.Value
    $res = if ($ok) { 'совпадает' } else { '**расходится**' }
    if (!$ok) { $diff += "$($x[1]) = $ourText, $($x[2]) = $($r.Value) (0x$('{0:X}' -f $r.Value)), $(if ($at) { $r.Line } else { "qwzreg.h:$($r.Line)" })" }
    $out += '| {0} | {1} | {2} | {3} | {4} (0x{4:X}) | {5} | {6} |' -f $x[0], $x[1], $ourText, $x[2], $r.Value, $r.Line, $res
}
$out += ''; $out += '## Расхождения'; $out += ''
$out += if ($diff) { $diff | ForEach-Object { "- $_" } } else { '- нет' }
$out | Set-Content "build\constants-audit-$Version.md" -Encoding UTF8

$rows | Format-Table Name, Value, Ref, QLine, ALine -AutoSize | Out-String -Width 200
"Расхождения аудита: $($diff.Count)"
$diff
