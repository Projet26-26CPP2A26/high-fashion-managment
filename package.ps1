# Fabrique dist\AUREA-Client : le dossier à copier sur chaque PC, sans Qt ni Oracle à installer.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$settings = Join-Path $root 'aurea.client.ini'
$build = Join-Path $root 'build\client'
$dist = Join-Path $root 'dist\AUREA-Client'
. (Join-Path $root 'Outils\qt.ps1')
try {
    if (-not (Test-Path $settings)) { throw 'aurea.client.ini est absent. Lancez d''abord Server.bat sur le PC serveur.' }
    $qt = Find-Qt
    Write-Host '1/2  Compilation'
    Build-Project (Join-Path $root 'AUREA.pro') $build @('CONFIG+=release') 'release'
    Write-Host '2/2  Dossier à copier'
    if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
    New-Item -ItemType Directory $dist | Out-Null
    Copy-Item (Join-Path $build 'release\AUREA.exe') $dist
    cmd /c "`"$($qt.Kit)\windeployqt.exe`" --release --compiler-runtime --no-system-d3d-compiler `"$dist\AUREA.exe`" > `"$build\windeployqt.log`" 2>&1"
    if ($LASTEXITCODE) { throw "windeployqt a échoué (journal : $build\windeployqt.log)." }
    Copy-Item $settings $dist
    foreach ($needed in 'Qt6WebSockets.dll', 'tls\qschannelbackend.dll', 'platforms\qwindows.dll') {
        if (-not (Test-Path (Join-Path $dist $needed))) { throw "$needed manque dans le dossier." }
    }
    Write-Host "Prêt : copiez $dist sur chaque PC, puis ouvrez AUREA.exe." -ForegroundColor Green
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
