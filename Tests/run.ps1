param([string[]]$Options = @())
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
. (Join-Path $root 'Outils\qt.ps1')
try {
    $folder = Join-Path $root 'build\tests'
    Build-Project (Join-Path $PSScriptRoot 'Tests.pro') $folder
    $pfx = Join-Path $folder 'test.pfx'
    if (-not (Test-Path $pfx)) {
        & (Join-Path $root 'Outils\certificat.ps1') -Sortie $pfx -MotDePasse 'certificat-de-test' -Nom 'aurea-test'
    }
    Push-Location $folder
    try { & (Join-Path $folder 'Tests.exe') @Options } finally { Pop-Location }
    exit $LASTEXITCODE
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
