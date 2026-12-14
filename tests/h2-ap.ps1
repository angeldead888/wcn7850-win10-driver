# Local-only mock. A function takes precedence over ssh.exe, no network access.
param([string]$Tool, [string]$Work)
$ErrorActionPreference = 'Stop'
$global:mockCalls = 0
$global:mockErrors = 0
function ssh {
    $global:mockCalls++
    if ($args -notcontains 'BatchMode=yes' -or $args -contains 'PubkeyAuthentication=no' -or
        $args[-1] -notlike "*bash -s $mode") {
        $global:mockErrors++
    }
    $global:LASTEXITCODE = 0
    'mock'
}
foreach ($mode in 'Check','Tail') {
    & $Tool -Mode $mode -Out (Join-Path $Work "$mode.mock")
}
if ($global:mockCalls -ne 2 -or $global:mockErrors) { throw "BatchMode test failed ($global:mockCalls calls, $global:mockErrors failures)" }
'BatchMode mock PASS'

