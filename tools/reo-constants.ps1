<#
  Константы колец REO_CMD / REO_STATUS из qwz (задание после peers-review, п.2: «константы -- только скриптом»).
    powershell -ExecutionPolicy Bypass -File tools\reo-constants.ps1
  Пишет src\reo_regs.h: каждое значение со строкой эталона; размеры и смещения структур считаются по их
  объявлениям в qwzreg.h. Имя не найдено или выражение не разобрано -- ошибка, файл не пишется. Руками не править.
#>
param(
    [string]$Reg = 'build\m2-reference\qwzreg.h',
    [string]$Var = 'build\m2-reference\qwzvar.h',
    [string]$Src = 'build\m2-reference\qwz.c',
    [string]$Net = 'build\m2-reference\net80211-ieee80211.h',   # M7-1: Block Ack action frames
    [string]$AthHal = 'build\ath12k-reference\hal.h',            # M7-4: cross-check of the error ring fields
    [string]$AthDesc = 'build\ath12k-reference\wifi7_hal_desc.h',
    [string]$Out = 'src\reo_regs.h'
)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$files = @{ 'qwzreg.h' = @(Get-Content $Reg); 'qwzvar.h' = @(Get-Content $Var); 'qwz.c' = @(Get-Content $Src)
           'net80211-ieee80211.h' = @(Get-Content $Net)
           'hal.h' = @(Get-Content $AthHal); 'wifi7_hal_desc.h' = @(Get-Content $AthDesc) }

function Get-Value([string]$e) {
    $e = ($e -replace '/\*.*?\*/', '' -replace '//.*$', '').Trim()
    if ($e -match '^GENMASK\(\s*(\d+)\s*,\s*(\d+)\s*\)$') {
        $h = [int]$Matches[1]; $l = [int]$Matches[2]
        return [uint64](([math]::Pow(2, $h - $l + 1) - 1) * [math]::Pow(2, $l))
    }
    if ($e -match '^BIT\(\s*(\d+)\s*\)$') { return [uint64][math]::Pow(2, [int]$Matches[1]) }
    if ($e -match '^\(\s*1\s*<<\s*(\d+)\s*\)$') { return [uint64][math]::Pow(2, [int]$Matches[1]) }
    if ($e -match '^0[xX]([0-9A-Fa-f]+)[uUlL]*$') { return [Convert]::ToUInt64($Matches[1], 16) }
    if ($e -match '^(\d+)[uUlL]*$') { return [uint64]$Matches[1] }
    throw "не разобрано: '$e'"
}

# #define NAME value  или член enum (явное значение или счёт от предыдущего)
function Find-Constant([string]$name, [string[]]$in = @('qwzreg.h', 'qwzvar.h', 'net80211-ieee80211.h')) {
    foreach ($f in $in) {
        $lines = $files[$f]
        for ($i = 0; $i -lt $lines.Count; ++$i) {
            if ($lines[$i] -match "^#define\s+$name\s+(.+)$") { return @{ Value = Get-Value $Matches[1]; Where = "${f}:$($i + 1)" } }
        }
        for ($i = 0; $i -lt $lines.Count; ++$i) {
            if ($lines[$i] -notmatch "^\s*$name\s*(=\s*([^,/]+?))?\s*,?\s*(/\*.*)?$") { continue }
            # к началу enum
            $start = $i; while ($start -gt 0 -and $lines[$start] -notmatch '^\s*enum\b') { --$start }
            $next = [uint64]0
            for ($j = $start + 1; $j -le $i; ++$j) {
                $l = ($lines[$j] -replace '/\*.*?\*/', '').Trim()
                if ($l -match '^([A-Za-z_]\w*)\s*(=\s*([^,]+))?\s*,?$') {
                    $v = if ($Matches[3]) { Get-Value $Matches[3] } else { $next }
                    if ($Matches[1] -eq $name) { return @{ Value = $v; Where = "${f}:$($j + 1)" } }
                    $next = $v + 1
                }
            }
        }
    }
    throw "не найдено: $name"
}

# Размер структуры и смещения её полей (uint8/16/32/64_t, массивы, вложенные struct)
$sizes = @{}
function Get-Struct([string]$name) {
    if ($sizes.ContainsKey($name)) { return $sizes[$name] }
    $lines = $files['qwzreg.h']
    $at = -1
    for ($i = 0; $i -lt $lines.Count; ++$i) { if ($lines[$i] -match "^struct $name \{") { $at = $i; break } }
    if ($at -lt 0) { throw "нет struct $name" }
    $off = 0; $fields = [ordered]@{}
    for ($i = $at + 1; $lines[$i] -notmatch '^\}'; ++$i) {
        $l = ($lines[$i] -replace '/\*.*?\*/', '').Trim()
        if (-not $l) { continue }
        if ($l -match '^(uint(8|16|32|64)_t|struct\s+(\w+))\s+(\w+)(\[(\d*)\])?;$') {
            $one = if ($Matches[2]) { [int]$Matches[2] / 8 } else { (Get-Struct $Matches[3]).Size }
            $n = if ($Matches[5]) { if ($Matches[6]) { [int]$Matches[6] } else { 0 } } else { 1 }
            $fields[$Matches[4]] = $off
            $off += $one * $n
        } else { throw "struct ${name}: не разобрано поле '$l' (qwzreg.h:$($i + 1))" }
    }
    if ($lines[$i] -notmatch '__packed') { throw "struct $name без __packed" }
    $sizes[$name] = @{ Size = $off; Fields = $fields; Where = "qwzreg.h:$($at + 1)" }
    return $sizes[$name]
}

$names = @(
    'HAL_TLV_HDR_TAG', 'HAL_TLV_HDR_LEN', 'HAL_SRNG_TLV_HDR_TAG', 'HAL_SRNG_TLV_HDR_LEN',
    'HAL_REO_GET_QUEUE_STATS', 'HAL_REO_UPDATE_RX_REO_QUEUE',
    'HAL_REO_GET_QUEUE_STATS_STATUS', 'HAL_REO_UPDATE_RX_REO_QUEUE_STATUS',
    # M7-1: the other tags of qwz_dp_process_reo_status (qwz.c:16580), only to name a status that arrives
    'HAL_REO_FLUSH_QUEUE_STATUS', 'HAL_REO_FLUSH_CACHE_STATUS', 'HAL_REO_UNBLOCK_CACHE_STATUS',
    'HAL_REO_FLUSH_TIMEOUT_LIST_STATUS', 'HAL_REO_DESCRIPTOR_THRESHOLD_REACHED_STATUS',
    'HAL_SRNG_RING_ID_REO_CMD', 'HAL_SRNG_RING_ID_REO_STATUS', 'HAL_REO_CMD_HP', 'HAL_REO_STATUS_HP', 'HAL_REO1_RING_HP', 'HAL_REO1_RING_TP',
    'HAL_SEQ_WCSS_UMAC_REO_REG', 'HAL_DESC_REO_NON_QOS_TID',
    'HAL_REO_CMD_HDR_INFO0_CMD_NUMBER', 'HAL_REO_CMD_HDR_INFO0_STATUS_REQUIRED',
    'HAL_REO_GET_QUEUE_STATS_INFO0_QUEUE_ADDR_HI', 'HAL_REO_GET_QUEUE_STATS_INFO0_CLEAR_STATS',
    'HAL_REO_UPD_RX_QUEUE_INFO0_QUEUE_ADDR_HI', 'HAL_REO_UPD_RX_QUEUE_INFO0_UPD_BA_WINDOW_SIZE',
    'HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN_CHECK', 'HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN_SIZE',
    'HAL_REO_UPD_RX_QUEUE_INFO0_UPD_SVLD', 'HAL_REO_UPD_RX_QUEUE_INFO0_UPD_SSN',
    'HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN_VALID', 'HAL_REO_UPD_RX_QUEUE_INFO0_UPD_PN',
    'HAL_REO_UPD_RX_QUEUE_INFO1_RX_QUEUE_NUMBER', 'HAL_REO_UPD_RX_QUEUE_INFO1_PN_CHECK',
    'HAL_REO_UPD_RX_QUEUE_INFO2_BA_WINDOW_SIZE', 'HAL_REO_UPD_RX_QUEUE_INFO2_PN_SIZE',
    'HAL_REO_UPD_RX_QUEUE_INFO2_SVLD', 'HAL_REO_UPD_RX_QUEUE_INFO2_SSN',
    'HAL_RX_REO_QUEUE_PN_SIZE_48',
    'HAL_REO_EXEC_STATUS_SUCCESS', 'HAL_REO_EXEC_STATUS_BLOCKED', 'HAL_REO_EXEC_STATUS_FAILED',
    'HAL_REO_EXEC_STATUS_RESOURCE_BLOCKED',
    'HAL_REO_STATUS_HDR_INFO0_STATUS_NUM', 'HAL_REO_STATUS_HDR_INFO0_EXEC_TIME', 'HAL_REO_STATUS_HDR_INFO0_EXEC_STATUS',
    'HAL_REO_GET_QUEUE_STATS_STATUS_INFO0_SSN', 'HAL_REO_GET_QUEUE_STATS_STATUS_INFO0_CUR_IDX',
    'HAL_REO_GET_QUEUE_STATS_STATUS_INFO1_MPDU_COUNT', 'HAL_REO_GET_QUEUE_STATS_STATUS_INFO1_MSDU_COUNT',
    'HAL_REO_GET_QUEUE_STATS_STATUS_INFO2_TIMEOUT_COUNT', 'HAL_REO_GET_QUEUE_STATS_STATUS_INFO2_FDTB_COUNT',
    'HAL_REO_GET_QUEUE_STATS_STATUS_INFO2_DUPLICATE_COUNT', 'HAL_REO_GET_QUEUE_STATS_STATUS_INFO3_FIO_COUNT',
    'HAL_REO_GET_QUEUE_STATS_STATUS_INFO3_BAR_RCVD_CNT', 'HAL_REO_GET_QUEUE_STATS_STATUS_INFO4_LATE_RX_MPDU',
    'HAL_REO_GET_QUEUE_STATS_STATUS_INFO4_WINDOW_JMP2K', 'HAL_REO_GET_QUEUE_STATS_STATUS_INFO4_HOLE_COUNT',
    'HAL_REO_GET_QUEUE_STATS_STATUS_INFO5_LOOPING_CNT',
    # M7-1: Block Ack action frames as net80211 reads them (ieee80211_recv_addba_req, ieee80211_input.c:3023)
    'IEEE80211_FC0_SUBTYPE_ACTION', 'IEEE80211_FC1_PROTECTED', 'IEEE80211_CATEG_BA',
    'IEEE80211_ACTION_ADDBA_REQ', 'IEEE80211_ACTION_ADDBA_RESP', 'IEEE80211_ACTION_DELBA',
    'IEEE80211_ADDBA_AMSDU', 'IEEE80211_ADDBA_BA_POLICY', 'IEEE80211_ADDBA_TID_MASK', 'IEEE80211_ADDBA_BUFSZ_MASK',
    'IEEE80211_DELBA_INITIATOR', 'IEEE80211_DELBA_TID_INFO_MASK',
    # M7-4: error rings REO2SW0 (hal_reo_dest_ring) and WBM2SW3 (hal_wbm_release_ring_rx), codes for ReoErrRaw
    'HAL_REO_DEST_RING_INFO0_BUFFER_TYPE', 'HAL_REO_DEST_RING_INFO0_PUSH_REASON', 'HAL_REO_DEST_RING_INFO0_ERROR_CODE',
    'HAL_REO_DEST_RING_PUSH_REASON_ERR_DETECTED', 'HAL_REO_DEST_RING_ERROR_CODE_PN_CHECK_FAILED',
    'HAL_REO_DEST_RING_ERROR_CODE_PN_ERR_FLAG_SET', 'HAL_REO_DEST_RING_ERROR_CODE_MAX',
    'HAL_WBM_RELEASE_INFO0_REL_SRC_MODULE', 'HAL_WBM_RELEASE_INFO0_DESC_TYPE', 'HAL_WBM_RELEASE_INFO0_RXDMA_PUSH_REASON',
    'HAL_WBM_RELEASE_INFO0_RXDMA_ERROR_CODE', 'HAL_WBM_RELEASE_INFO0_REO_PUSH_REASON', 'HAL_WBM_RELEASE_INFO0_REO_ERROR_CODE',
    'HAL_WBM_RELEASE_RX_INFO0_CC_STATUS', 'HAL_WBM_REL_SRC_MODULE_RXDMA', 'HAL_WBM_REL_SRC_MODULE_REO',
    'HAL_WBM_REL_DESC_TYPE_REL_MSDU', 'HAL_REO_DEST_RING_BUFFER_TYPE_MSDU', 'RX_MPDU_DESC_INFO0_DA_MCBC', 'RX_MSDU_DESC_INFO0_DA_MCBC'
)
$structs = 'hal_tlv_64_hdr', 'hal_reo_get_queue_stats', 'hal_reo_update_rx_queue', 'hal_reo_status_hdr',
           'hal_reo_get_queue_stats_status', 'hal_reo_dest_ring', 'hal_wbm_release_ring_rx', 'rx_mpdu_desc', 'rx_msdu_desc'

$o = New-Object System.Collections.Generic.List[string]
$o.Add('/* Generated by tools\reo-constants.ps1 from OpenBSD qwz and net80211 (build\m2-reference, ISC/BSD); WCN_ATH12K_*: values of ath12k for the cross-check. Do not edit by hand. */')
$o.Add('#ifndef WCN_REO_REGS_H')
$o.Add('#define WCN_REO_REGS_H')
foreach ($n in $names) {
    $c = Find-Constant $n
    $o.Add(('#define WCN_{0,-56} 0x{1:X}u /* {2} */' -f $n, $c.Value, $c.Where))
}
# M7-4: те же поля колец ошибок по ath12k (build\ath12k-reference, только числа для сверки; код не копируется).
# Нет имени у ath12k -- строка-комментарий; значение другое -- помечается, драйвер читает обе раскладки.
$ath = 'HAL_REO_DEST_RING_INFO0_BUFFER_TYPE', 'HAL_REO_DEST_RING_INFO0_PUSH_REASON', 'HAL_REO_DEST_RING_INFO0_ERROR_CODE',
       'HAL_REO_DEST_RING_PUSH_REASON_ERR_DETECTED', 'HAL_REO_DEST_RING_ERROR_CODE_PN_CHECK_FAILED',
       'HAL_REO_DEST_RING_ERROR_CODE_PN_ERR_FLAG_SET', 'HAL_REO_DEST_RING_ERROR_CODE_MAX',
       'HAL_WBM_RELEASE_INFO0_REL_SRC_MODULE', 'HAL_WBM_RELEASE_INFO0_DESC_TYPE', 'HAL_WBM_RELEASE_INFO0_RXDMA_PUSH_REASON',
       'HAL_WBM_RELEASE_INFO0_RXDMA_ERROR_CODE', 'HAL_WBM_RELEASE_INFO0_REO_PUSH_REASON', 'HAL_WBM_RELEASE_INFO0_REO_ERROR_CODE',
       'HAL_WBM_RELEASE_RX_INFO0_CC_STATUS', 'HAL_WBM_REL_SRC_MODULE_RXDMA', 'HAL_WBM_REL_SRC_MODULE_REO',
       'HAL_WBM_REL_DESC_TYPE_REL_MSDU', 'HAL_REO_DEST_RING_BUFFER_TYPE_MSDU', 'RX_MPDU_DESC_INFO0_DA_MCBC',
       'RX_MSDU_DESC_INFO0_DA_MCBC'
foreach ($n in $ath) {
    $q = Find-Constant $n
    try { $c = Find-Constant $n @('hal.h', 'wifi7_hal_desc.h') } catch { $c = $null }
    if (-not $c) { $o.Add(('/* ath12k: no {0} (qwz 0x{1:X}) */' -f $n, $q.Value)); continue }
    $note = if ($c.Value -ne $q.Value) { ', DIFFERS from qwz 0x{0:X}' -f $q.Value } else { '' }
    $o.Add(('#define WCN_ATH12K_{0,-49} 0x{1:X}u /* {2}{3} */' -f $n, $c.Value, $c.Where, $note))
}
# кольца WCN7850 (wcn7850_regs в qwz.c)
foreach ($n in 'hal_reo_cmd_ring_base', 'hal_reo_status_ring_base') {
    $lines = $files['qwz.c']; $begin = -1
    for ($i = 0; $i -lt $lines.Count; ++$i) { if ($lines[$i] -match '^const struct ath12k_hw_regs wcn7850_regs = \{') { $begin = $i; break } }
    if ($begin -lt 0) { throw 'нет wcn7850_regs' }
    $found = $false
    for ($i = $begin; $lines[$i] -notmatch '^\};'; ++$i) {
        if ($lines[$i] -match "^\s*\.$n\s*=\s*(0x[0-9A-Fa-f]+),") {
            $o.Add(('#define WCN_{0,-56} 0x{1:X}u /* qwz.c:{2}, wcn7850_regs */' -f $n.ToUpper(), (Get-Value $Matches[1]), ($i + 1)))
            $found = $true; break
        }
    }
    if (-not $found) { throw "нет .$n в wcn7850_regs" }
}
foreach ($s in $structs) {
    $d = Get-Struct $s
    $o.Add(('#define WCN_SIZEOF_{0,-49} {1} /* {2} */' -f $s, $d.Size, $d.Where))
    foreach ($f in $d.Fields.Keys) { $o.Add(('#define WCN_OFF_{0,-52} {1}' -f "${s}_$f", $d.Fields[$f])) }
}
$o.Add('#endif')
[IO.File]::WriteAllLines((Join-Path (Get-Location) $Out), $o, (New-Object Text.UTF8Encoding($false)))
"{0}: {1} строк" -f $Out, $o.Count
