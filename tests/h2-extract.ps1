param([string]$Out)
$ErrorActionPreference='Stop'
$source = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot '..\src\wdi_miniport.c')
$functions = foreach ($name in 'TxTakeService','TxComplete','TxRemove','TxClose','TxSuspend','Pause','Restart','QueueFrame','TxCopy','TxDrain','Send','CancelSend','OidSet','M6KeyFrameWipe') {
    $match = [regex]::Match($source, "(?ms)^static (NDIS_STATUS|VOID|void|unsigned|PNET_BUFFER_LIST) $name\([^\r\n]*\)\r?\n\{.*?^\}")
    if (!$match.Success) { throw "Cannot extract $name" }
    $match.Value
}
$ref = [regex]::Match($source, '(?s)nt = ObReferenceObjectByHandle\(thread,.*?ZwClose\(thread\);')
if (!$ref.Success) { throw 'Cannot extract thread reference branch' }
$functions += 'static int TestRef(WcnAdapter *a) { int status = NDIS_STATUS_SUCCESS, nt; (void)a;'
$functions += $ref.Value
$functions += 'return status; }'
Set-Content -LiteralPath $Out -Value $functions -Encoding ascii
# Compile the production REO loop against an in-memory status ring. Keep the two
# versions' polling and number matching intact. Tracing is stubbed by the mock.
$jobs = [regex]::Match($source,'(?m)^typedef struct \{ unsigned kind, tid, window, ssn_valid, ssn; \} M7ReoJob;')
$batch = [regex]::Match($source,'(?ms)^enum \{ M7ReoJobsMax = .*?^static const char \*M7ReoBatch\(.*?^\}')
if (!$jobs.Success -or !$batch.Success) { throw 'Cannot extract REO batch' }
Set-Content -LiteralPath (Join-Path (Split-Path $Out) 'batch.inc') -Value @($jobs.Value,$batch.Value) -Encoding ascii
