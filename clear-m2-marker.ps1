#Requires -RunAsAdministrator
param([switch]$ColdPowerRemoved, [switch]$DryRun)

$ErrorActionPreference = 'Stop'
if (!$ColdPowerRemoved -and !$DryRun) {
    throw 'Confirm complete power removal since the last DMA transfer with -ColdPowerRemoved.'
}

$subkey = 'SYSTEM\CurrentControlSet\Services\wcn7850\State\MhiColdTransferM2'
$path = "HKLM:\$subkey"
if (!(Test-Path -LiteralPath $path)) { throw 'The M2 marker is already absent.' }
if ((Get-Item -LiteralPath $path).SubKeyCount) { throw 'The M2 marker has unexpected subkeys.' }

if ($DryRun) {
    # Same checks and the same key access as the real removal; nothing is deleted or changed.
    $admins = [System.Security.Principal.SecurityIdentifier]::new('S-1-5-32-544')
    $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,
                                                     [Microsoft.Win32.RegistryView]::Registry64)
    try {
        $key = $base.OpenSubKey($subkey, 'ReadWriteSubTree', 'ReadPermissions, ChangePermissions')
        if (!$key) { throw 'The M2 marker could not be opened.' }
        try {
            $owner = $key.GetAccessControl().GetOwner([System.Security.Principal.SecurityIdentifier])
            if ($owner -ne $admins) { throw "The M2 marker is owned by $owner, not Administrators." }
        } finally { $key.Dispose() }
    } finally { $base.Dispose() }
    Write-Output 'DryRun: M2 marker present, no subkeys, owner Administrators, ACL readable and writable. Nothing changed.'
    exit 0
}

if (!('WcnM2.RegistryLeaf' -as [type])) {
    Add-Type -Namespace WcnM2 -Name RegistryLeaf -MemberDefinition @'
    [System.Runtime.InteropServices.DllImport("advapi32.dll",
        CharSet = System.Runtime.InteropServices.CharSet.Unicode, ExactSpelling = true)]
    public static extern int RegDeleteKeyExW(System.IntPtr root, string path, int view, int reserved);
'@
}
$root = [IntPtr](-2147483646)
$result = [WcnM2.RegistryLeaf]::RegDeleteKeyExW($root, $subkey, 0x100, 0)
if ($result -eq 5) {
    $admins = [System.Security.Principal.SecurityIdentifier]::new('S-1-5-32-544')
    # Get-Acl reports this key as missing; read the ACL through the opened key instead.
    $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,
                                                     [Microsoft.Win32.RegistryView]::Registry64)
    try {
        $key = $base.OpenSubKey($subkey, 'ReadWriteSubTree', 'ReadPermissions, ChangePermissions')
        if (!$key) { throw 'The M2 marker disappeared before its permissions could be updated.' }
        try {
            $acl = $key.GetAccessControl()
            if ($acl.GetOwner([System.Security.Principal.SecurityIdentifier]) -ne $admins) {
                throw 'The M2 marker is not owned by the Administrators group.'
            }
            $original = $acl.GetSecurityDescriptorBinaryForm()
            $rule = [System.Security.AccessControl.RegistryAccessRule]::new($admins, 'Delete', 'Allow')
            $acl.AddAccessRule($rule)
            $key.SetAccessControl($acl)
            $result = [WcnM2.RegistryLeaf]::RegDeleteKeyExW($root, $subkey, 0x100, 0)
            if ($result -ne 0) {
                $acl.SetSecurityDescriptorBinaryForm($original, 'Access')
                $key.SetAccessControl($acl)
            }
        } finally { $key.Dispose() }
    } finally { $base.Dispose() }
}
if ($result -ne 0) { throw [System.ComponentModel.Win32Exception]::new($result) }
Write-Output 'M2 marker removed.'
