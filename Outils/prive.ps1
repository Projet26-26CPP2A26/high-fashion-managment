# Écrit un fichier que seul l'utilisateur Windows actuel peut lire.
function Set-PrivateFile([string]$path, [string[]]$lines) {
    if (-not (Test-Path $path)) { New-Item -ItemType File $path | Out-Null }
    Protect-File $path
    [IO.File]::WriteAllLines($path, $lines, (New-Object Text.UTF8Encoding $false))
}

function Protect-File([string]$path) {
    $me = [Security.Principal.WindowsIdentity]::GetCurrent().User
    $acl = New-Object Security.AccessControl.FileSecurity
    $acl.SetOwner($me)
    $acl.SetAccessRuleProtection($true, $false)
    $acl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule $me, 'FullControl', 'Allow'))
    [IO.File]::SetAccessControl($path, $acl)
}
