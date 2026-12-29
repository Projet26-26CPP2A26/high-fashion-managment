param([switch]$Test)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$settings = Join-Path $root $(if ($Test) { 'serveur.test.ini' } else { 'serveur.local.ini' })
. (Join-Path $PSScriptRoot 'oracle.ps1')

function Read-Setting([string[]]$names) {
    foreach ($line in Get-Content $settings) {
        foreach ($name in $names) { if ($line -match "^$name=(.*)$") { return $Matches[1].Trim().Trim('"') } }
    }
    throw "Réglage $($names[0]) absent de $(Split-Path $settings -Leaf)."
}

try {
    if (-not (Test-Path $settings)) { throw "$(Split-Path $settings -Leaf) est introuvable : créez d'abord la base." }
    $sqlplus = Find-SqlPlus
    $service = Find-Service
    Invoke-Oracle (Read-Setting 'utilisateur', 'user') (Read-Setting 'motdepasse', 'password') (Join-Path $PSScriptRoot '04_multi_utilisateur.sql')
    Write-Host 'Base mise à jour, données conservées.' -ForegroundColor Green
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
