param([string[]]$Options = @())
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
. (Join-Path $root 'Outils\qt.ps1')
try {
    Build-Project (Join-Path $root 'Serveur\Serveur.pro') (Join-Path $root 'build\serveur')
    $folder = Join-Path $root 'build\tests-client'
    Build-Project (Join-Path $PSScriptRoot 'Client\Client.pro') $folder
    & (Join-Path $folder 'Client.exe') @Options
    exit $LASTEXITCODE
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
