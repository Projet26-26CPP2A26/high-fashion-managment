$env:NLS_LANG = 'FRENCH_FRANCE.AL32UTF8'
$OutputEncoding = New-Object Text.UTF8Encoding $false
[Console]::OutputEncoding = $OutputEncoding

function Find-SqlPlus {
    $known = Get-Command sqlplus.exe -ErrorAction SilentlyContinue
    if ($known) { return $known.Source }
    foreach ($key in Get-ChildItem 'HKLM:\SOFTWARE\ORACLE' -ErrorAction SilentlyContinue) {
        $oracleHome = $key.GetValue('ORACLE_HOME')
        if ($oracleHome -and (Test-Path "$oracleHome\bin\sqlplus.exe")) { return "$oracleHome\bin\sqlplus.exe" }
    }
    throw 'Oracle est introuvable sur ce PC.'
}

function Read-Secret([string]$label) {
    $secure = Read-Host $label -AsSecureString
    return (New-Object Net.NetworkCredential('', $secure)).Password
}

function Find-Service {
    foreach ($name in 'XEPDB1', 'XE') {
        $answer = "CONNECT personne/rien@//localhost:1521/$name`nEXIT" | & $sqlplus -S -L /nolog
        if ("$answer" -match 'ORA-01017') { return $name }
    }
    throw "Oracle ne répond pas. Vérifiez que le service OracleServiceXE est démarré."
}

function Test-Oracle([string]$user, [string]$secret) {
    $lines = @("CONNECT $user/`"$secret`"@//localhost:1521/$service", 'SELECT 7*6 FROM dual;', 'EXIT')
    return [bool](($lines | & $sqlplus -S -L /nolog) -match '^\s*42\s*$')
}

function Invoke-Oracle([string]$user, [string]$secret, [string]$file, [string]$arguments) {
    $lines = @('WHENEVER SQLERROR EXIT FAILURE', "CONNECT $user/`"$secret`"@//localhost:1521/$service", "@`"$file`" $arguments", 'EXIT SUCCESS')
    $lines | & $sqlplus -S -L /nolog | Out-Host
    if ($LASTEXITCODE) { throw "Oracle a refusé l'étape $(Split-Path $file -Leaf)." }
}
