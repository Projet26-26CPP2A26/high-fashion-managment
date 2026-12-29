$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$settings = Join-Path $root 'oracle.local.ini'
$env:NLS_LANG = 'FRENCH_FRANCE.AL32UTF8'

function Read-Secret([string]$label) {
    $secure = Read-Host $label -AsSecureString
    return (New-Object Net.NetworkCredential('', $secure)).Password
}

function Test-Oracle([string]$user, [string]$secret) {
    $lines = @("CONNECT $user/`"$secret`"@XE", 'SELECT 7*6 FROM dual;', 'EXIT')
    return [bool](($lines | & sqlplus -S -L /nolog) -match '^\s*42\s*$')
}

function Invoke-Oracle([string]$user, [string]$secret, [string]$file, [string]$argument) {
    $lines = @('WHENEVER SQLERROR EXIT FAILURE', "CONNECT $user/`"$secret`"@XE", "@`"$file`" $argument", 'EXIT SUCCESS')
    $lines | & sqlplus -S -L /nolog | Out-Host
    if ($LASTEXITCODE) { throw "Oracle a refusé l'étape $(Split-Path $file -Leaf)." }
}

try {
    Write-Host 'Création de la base Oracle INTEGRATION' -ForegroundColor Yellow
    $system = Read-Secret 'Mot de passe Oracle de SYSTEM'
    while (-not (Test-Oracle 'system' $system)) {
        Write-Host 'Mot de passe refusé par Oracle, recommencez.' -ForegroundColor Red
        $system = Read-Secret 'Mot de passe Oracle de SYSTEM'
    }
    $password = Read-Secret 'Nouveau mot de passe pour INTEGRATION (4 à 30 lettres ou chiffres)'
    while ($password -notmatch '^[A-Za-z][A-Za-z0-9]{3,29}$') {
        Write-Host 'Choisissez 4 à 30 lettres ou chiffres, en commençant par une lettre.' -ForegroundColor Red
        $password = Read-Secret 'Nouveau mot de passe pour INTEGRATION (4 à 30 lettres ou chiffres)'
    }
    Invoke-Oracle 'system' $system (Join-Path $PSScriptRoot '01_user.sql') $password
    Set-Content $settings @('[oracle]', 'dsn=Source_Projet2A', 'user=integration', "password=$password") -Encoding ascii
    Invoke-Oracle 'integration' $password (Join-Path $PSScriptRoot '02_tables.sql')
    Invoke-Oracle 'integration' $password (Join-Path $PSScriptRoot '03_demo.sql')
    Write-Host 'Base INTEGRATION prête.' -ForegroundColor Green
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
