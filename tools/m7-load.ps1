# M7-11. Dot-sourced by run-m3b.ps1. Only with the owner's explicit permission
# for one cold run and /tmp/wcn-load.bin. No network activity on import.
function Write-LoadLine($Context, [string]$Line) {
    $record = '{0:HH:mm:ss.fff} {1}' -f (Get-Date), $Line
    Add-Content -LiteralPath $Context.Log -Value $record -Encoding UTF8
    Write-Host $record
}

function Assert-LoadRoute($Context) {
    $path = @(Find-NetRoute -RemoteIPAddress $Context.Target -ErrorAction Stop)
    $route = @($path | Where-Object { $_.DestinationPrefix })
    $source = @($path | Where-Object { $_.IPAddress })
    if ($route.Count -ne 1 -or $source.Count -ne 1 -or
        $route[0].InterfaceIndex -ne $Context.Index -or $source[0].InterfaceIndex -ne $Context.Index -or
        $source[0].IPAddress -ne $Context.Address -or $route[0].InterfaceAlias -ne 'Ethernet 4') {
        throw 'Wi-Fi route/source mismatch'
    }
    Write-LoadLine $Context "Ethernet 4 ifIndex=$($Context.Index) $($Context.Address) -> $($Context.Target) prefix=$($route[0].DestinationPrefix)"
}

function Assert-LoadLink($Context) {
    if ((Get-Date) -ge $Context.Until) { throw 'Load deadline' }
    $nic = Get-NetAdapter -Name 'Ethernet 4' -ErrorAction Stop
    if ($nic.Status -ne 'Up' -or $nic.ifIndex -ne $Context.Index -or $nic.PnPDeviceID -ne $Context.Device) {
        throw 'Wi-Fi link lost'
    }
}

function Start-LoadProcess([string]$File, [string]$Arguments) {
    $p = [Diagnostics.Process]::new()
    $p.StartInfo.FileName = $File
    $p.StartInfo.Arguments = $Arguments
    $p.StartInfo.UseShellExecute = $false
    $p.StartInfo.CreateNoWindow = $true
    $p.StartInfo.RedirectStandardInput = $true
    $p.StartInfo.RedirectStandardOutput = $true
    $p.StartInfo.RedirectStandardError = $true
    if (!$p.Start()) { throw "Cannot start $File" }
    return $p
}

function Close-LoadProcess($Process) {
    if (!$Process) { return }
    try {
        if (!$Process.HasExited) { $Process.Kill(); $null = $Process.WaitForExit(3000) }
    } finally { $Process.Dispose() }
}

function Wait-LoadProcess($Context, $Process, $Transfer = $null) {
    while (!$Process.WaitForExit(500)) {
        if ($Transfer -and $Transfer.IsCompleted) {
            $null = $Transfer.GetAwaiter().GetResult()
            $Process.StandardInput.BaseStream.Close()
            $Transfer = $null
        }
        if ((Get-Date) -ge $Context.NextCheck) {
            Assert-LoadLink $Context
            $Context.NextCheck = (Get-Date).AddSeconds(3)
        }
    }
    if ($Transfer) { $null = $Transfer.GetAwaiter().GetResult() }
}

function Get-LoadSshArguments($Context, [string]$Direction) {
    # The AP key is already pinned under its management address by ap-check.
    # An exclusively created file is unlinked while open, even a lost SSH
    # connection cannot leave a named file. Hash the bytes read back from disk.
    $program = @"
import hashlib, os, sys
n = 100000000
down = '$Direction' == 'down'
path = '/tmp/wcn-load.bin'
os.umask(0o077)
with open(path, 'x+b') as f:
    os.unlink(path)
    left = n
    while left:
        size = min(1048576, left)
        data = os.urandom(size) if down else sys.stdin.buffer.read(size)
        if len(data) != size or f.write(data) != size:
            raise IOError('short block')
        left -= size
    if not down and sys.stdin.buffer.read(1):
        raise IOError('extra input')
    f.seek(0)
    h = hashlib.sha256()
    for data in iter(lambda: f.read(1048576), b''):
        h.update(data)
        if down:
            sys.stdout.buffer.write(data)
    if f.tell() != n:
        raise IOError('size')
    sys.stdout.buffer.flush()
    print('WCN-SHA256=' + h.hexdigest(), file=sys.stderr)
"@
    $encoded = [Convert]::ToBase64String([Text.Encoding]::ASCII.GetBytes($program))
    $remote = "python3 -B -c 'import base64,sys;exec(base64.b64decode(sys.argv[1]))' $encoded"
    return "-T -o BatchMode=yes -o StrictHostKeyChecking=yes -o HostKeyAlias=192.168.137.2 -o CheckHostIP=no -o UpdateHostKeys=no -o ClearAllForwardings=yes -o ControlMaster=no -o ConnectTimeout=10 -o ServerAliveInterval=5 -o ServerAliveCountMax=3 -b $($Context.Address) ubuntu@$($Context.Target) $remote"
}

function Invoke-LoadTransfer($Context, [int]$Phase, [ValidateSet('down','up')]$Direction) {
    Assert-LoadLink $Context
    Assert-LoadRoute $Context
    $n = 100000000
    $block = [byte[]]::new($n)
    $upload = $Direction -eq 'up'
    if ($upload) {
        $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
        try { $rng.GetBytes($block) } finally { $rng.Dispose() }
    }
    $output = [IO.MemoryStream]::new($block, 0, $n, $true)
    $output.SetLength(0)
    $p = $null
    Write-LoadLine $Context "phase=$Phase $Direction start"
    $clock = [Diagnostics.Stopwatch]::StartNew()
    try {
        $p = Start-LoadProcess "$env:SystemRoot\System32\OpenSSH\ssh.exe" (Get-LoadSshArguments $Context $Direction)
        $err = $p.StandardError.ReadToEndAsync()
        $write = $null
        if ($upload) {
            $read = $p.StandardOutput.BaseStream.CopyToAsync([IO.Stream]::Null)
            $write = $p.StandardInput.BaseStream.WriteAsync($block, 0, $n)
        } else {
            $p.StandardInput.BaseStream.Close()
            $read = $p.StandardOutput.BaseStream.CopyToAsync($output)
        }
        # A refused upload can close the stdin pipe before WriteAsync finishes.
        $pipeFailure = $null
        try {
            Wait-LoadProcess $Context $p $write
            $null = $read.GetAwaiter().GetResult()
        } catch {
            if (!$upload -or !$write.IsFaulted -or !$p.WaitForExit(1000)) { throw }
            $pipeFailure = $_
        }
        $stderr = $err.GetAwaiter().GetResult()
        $clock.Stop()
        # Report only the recognized failure class, never the full SSH stderr.
        if ($p.ExitCode -ne 0 -and $stderr -match '(?im)^ssh: connect to host 10\.131\.38\.74 port \d+: Connection refused\s*$') {
            throw "phase=$Phase $Direction SSH connection refused 192.0.2.74 rc=$($p.ExitCode)"
        }
        if ($pipeFailure) { throw $pipeFailure }
        $hashes = [regex]::Matches($stderr, '(?m)^WCN-SHA256=([a-f0-9]{64})\r?$')
        if ($p.ExitCode -ne 0 -or $hashes.Count -ne 1 -or (!$upload -and $output.Length -ne $n)) {
            throw "phase=$Phase $Direction SSH/size failure rc=$($p.ExitCode) received=$($output.Length) hashes=$($hashes.Count)"
        }
        $remote = $hashes[0].Groups[1].Value
        $sha = [Security.Cryptography.SHA256]::Create()
        try { $local = [BitConverter]::ToString($sha.ComputeHash($block)).Replace('-', '').ToLowerInvariant() }
        finally { $sha.Dispose() }
        Write-LoadLine $Context "phase=$Phase $Direction bytes=$n ms=$($clock.ElapsedMilliseconds) local=$local remote=$remote"
        if ($local -cne $remote) { throw "phase=$Phase $Direction SHA-256 mismatch" }
    } finally {
        Close-LoadProcess $p
        $output.Dispose()
    }
}

function Invoke-LoadPhase($Context, [int]$Phase) {
    Assert-LoadLink $Context
    Assert-LoadRoute $Context
    $ping = $null
    $sourceId = 'M711Ping-' + [guid]::NewGuid().ToString()
    $subscribed = $false
    try {
        if ($Phase -ne 3) {
            $size = if ($Phase -eq 2) { '-f -l 1472' } else { '-l 32' }
            $arguments = "-4 -S $($Context.Address) -n 300 $size $($Context.Target)"
            Write-LoadLine $Context "phase=$Phase ping $arguments"
            $ping = Start-LoadProcess "$env:SystemRoot\System32\PING.EXE" $arguments
            $ping.StandardInput.Close()
            # Timestamp when each line reaches the local event queue, including
            # while the foreground thread is busy with the phase 4 transfers.
            Register-ObjectEvent -InputObject $ping -EventName OutputDataReceived -SourceIdentifier $sourceId | Out-Null
            $subscribed = $true
            $ping.BeginOutputReadLine()
            $errors = $ping.StandardError.ReadToEndAsync()
        }
        if ($Phase -ge 3) {
            Invoke-LoadTransfer $Context $Phase down
            Invoke-LoadTransfer $Context $Phase up
        }
        if ($ping) { Wait-LoadProcess $Context $ping }
    } finally {
        try {
            if ($subscribed -and $errors) {
                # An SSH stop in phase 4 also ends its parallel ping. Keep partial results.
                if (!$ping.HasExited) { $ping.Kill() }
                $ping.WaitForExit()  # flush asynchronous stdout callbacks
                $records = @(Get-Event -SourceIdentifier $sourceId -ErrorAction SilentlyContinue |
                    ForEach-Object {
                        $line = $_.SourceEventArgs.Data
                        if ($line) { '{0:HH:mm:ss.fff} phase={1} {2}' -f $_.TimeGenerated,$Phase,$line }
                    })
                $errText = $errors.GetAwaiter().GetResult()
                if ($errText) { $records += $errText }
                if ($records.Count) { Add-Content -LiteralPath $Context.Log -Value $records -Encoding UTF8 }
                $count = @($records | Where-Object { $_ -match 'TTL=\d+' }).Count
                Write-LoadLine $Context "phase=$Phase replies=$count/300 rc=$($ping.ExitCode)"
                if ($ping.ExitCode -ne 0 -or $count -lt 298) { $Context.PingFailed = $true }
            }
        } finally {
            if ($subscribed) {
                Unregister-Event -SourceIdentifier $sourceId -ErrorAction SilentlyContinue
                Remove-Event -SourceIdentifier $sourceId -ErrorAction SilentlyContinue
            }
            Close-LoadProcess $ping
        }
    }
}

function Invoke-M711Load($Adapter, $Address, $Until, $Log) {
    if ($Adapter.Name -ne 'Ethernet 4' -or $Address -notmatch '^\d+\.\d+\.\d+\.\d+$') { throw 'Wrong Wi-Fi adapter/address' }
    $ctx = @{ Address=$Address; Index=$Adapter.ifIndex; Device=$Adapter.PnPDeviceID; Target='192.0.2.74'
              Log=$Log; Until=$Until; NextCheck=(Get-Date); PingFailed=$false }
    foreach ($phase in 1..4) { Invoke-LoadPhase $ctx $phase }
    if ($ctx.PingFailed) { throw 'Ping loss >= 1% or ping error' }
    Write-LoadLine $ctx 'All load phases passed'
}
