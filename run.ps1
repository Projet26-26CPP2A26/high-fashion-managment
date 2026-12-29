param([switch]$Verifier, [switch]$Veilleur)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$build = Join-Path $root 'build\Desktop_Qt_6_7_3_MinGW_64_bit_Debug'
$exe = Join-Path $build 'debug\AUREA.exe'
$arduino = Join-Path $root 'Employes\Arduino'
$sketch = Join-Path $arduino 'pointage_badge'
$hex = Join-Path $arduino 'build\pointage_badge.ino.hex'
$sent = Join-Path $arduino 'build\televerse.txt'
$cli = Join-Path $env:USERPROFILE 'arduino-cli\arduino-cli.exe'
$warnings = 0
. (Join-Path $root 'Outils\qt.ps1')

function Show-Warning($text) {
    $script:warnings++
    Write-Host ('     Attention : ' + $text) -ForegroundColor Yellow
}

function Get-Aurea {
    Get-CimInstance Win32_Process -Filter "Name='AUREA.exe'" -ErrorAction SilentlyContinue
}

function Get-OpenApp {
    @(Get-Aurea | Where-Object { $_.CommandLine -notlike '*--watch*' })
}

function Stop-Watcher {
    Get-Aurea | Where-Object { $_.CommandLine -like '*--watch*' } | ForEach-Object {
        Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
    }
    Start-Sleep -Milliseconds 500
}

function Get-ArduinoPort {
    $devices = Get-CimInstance Win32_PnPEntity -ErrorAction SilentlyContinue | Where-Object {
        $_.Name -match '\((COM\d+)\)' -and ($_.DeviceID -match 'VID_(2341|2A03|1A86|0403)' -or $_.Name -match 'Arduino')
    }
    foreach ($d in $devices) {
        if ($d.Name -match '\((COM\d+)\)') { return $Matches[1] }
    }
    return $null
}

try {
    Write-Host '1/5  Configuration'
    if (-not (Test-Path (Join-Path $root 'aurea.client.ini'))) {
        throw 'aurea.client.ini est absent. Lancez Server.bat sur le PC serveur, puis copiez ici le fichier aurea.client.ini.'
    }
    $tools = Find-Qt
    $qt = $tools.Kit
    $mingw = $tools.Mingw
    $env:PATH = "$qt;$mingw;" + $env:PATH

    Write-Host '2/5  Compilation AUREA'
    try {
        $sources = Get-ChildItem $root -Recurse -File -Include *.cpp, *.h, *.ui, *.pro, *.qrc, *.qss |
            Where-Object { $_.FullName -notlike "$root\build*" }
        $newest = ($sources | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime
        if (-not (Test-Path $exe) -or $newest -gt (Get-Item $exe).LastWriteTime) {
            if ((Get-OpenApp).Count) { throw 'fermez AUREA pour recompiler.' }
            Stop-Watcher
            Build-Project (Join-Path $root 'AUREA.pro') $build @('CONFIG+=debug') 'debug'
            (Get-Item $exe).LastWriteTime = Get-Date
            Write-Host '     Programme recompilé.'
        }
    } catch { Show-Warning $_.Exception.Message }
    if (-not (Test-Path $exe)) { throw 'AUREA n''est pas compilé : ouvrez le projet une fois dans Qt Creator.' }

    Write-Host '3/5  Arduino'
    $port = Get-ArduinoPort
    try {
        $ino = Join-Path $sketch 'pointage_badge.ino'
        if (-not (Test-Path $cli)) { throw 'arduino-cli est introuvable.' }
        if (-not (Test-Path $hex) -or (Get-Item $ino).LastWriteTime -gt (Get-Item $hex).LastWriteTime) {
            & $cli compile -b arduino:avr:uno --output-dir (Split-Path $hex) $sketch | Out-Null
            if ($LASTEXITCODE) { throw 'la compilation Arduino a échoué.' }
        }
        if (-not $port) {
            Write-Host '     Carte non branchée : connexion par mot de passe.'
        } elseif (-not (Test-Path $sent) -or (Get-Item $hex).LastWriteTime -gt (Get-Item $sent).LastWriteTime) {
            if ((Get-OpenApp).Count) { throw 'fermez AUREA pour téléverser le nouveau programme Arduino.' }
            Stop-Watcher
            $release = 1..8 | ForEach-Object { New-Object IO.Pipes.NamedPipeServerStream('AUREA_app', 'InOut', 254, 'Byte', 'Asynchronous') }
            Start-Sleep 4
            & $cli upload -p $port -b arduino:avr:uno --input-dir (Split-Path $hex) $sketch | Out-Null
            $release | ForEach-Object { $_.Dispose() }
            if ($LASTEXITCODE) { throw "le téléversement sur $port a échoué (port occupé ?)." }
            Set-Content $sent $port
            Write-Host "     Programme téléversé sur $port."
        } else {
            Write-Host "     Carte prête sur $port."
        }
    } catch { Show-Warning $_.Exception.Message }

    Write-Host '4/5  Wokwi'
    if ($port) {
        Remove-Item Env:AUREA_WOKWI -ErrorAction SilentlyContinue
        Write-Host '     Inutile : la vraie carte est branchée.'
    } elseif (-not $Veilleur) {
        try {
            $code = (Get-Command code.cmd -ErrorAction SilentlyContinue | Select-Object -First 1).Source
            if (-not $code) { $code = Join-Path $env:LOCALAPPDATA 'Programs\Microsoft VS Code\bin\code.cmd' }
            if (-not (Test-Path $code)) { throw 'VS Code est introuvable, pas de lecteur simulé.' }
            $env:AUREA_WOKWI = '1'
            if (-not $Verifier) { & $code $arduino }
        } catch { Show-Warning $_.Exception.Message }
    }

    Write-Host '5/5  AUREA'
    if ($Verifier) {
        Write-Host '     Vérification seulement.'
    } elseif ($Veilleur) {
        if (-not @(Get-Aurea).Count) {
            Start-Process $exe -ArgumentList '--watch' -WorkingDirectory $build -WindowStyle Hidden | Out-Null
        }
        Write-Host '     Veilleur de badges actif : un badge ouvre AUREA.'
    } elseif ((Get-OpenApp).Count) {
        Write-Host '     AUREA est déjà ouvert.'
    } else {
        Stop-Watcher
        $app = Start-Process $exe -WorkingDirectory $build -PassThru
        $null = $app.Handle
        Start-Sleep 3
        if ($app.HasExited -and $app.ExitCode -ne 0) { throw ('AUREA a quitté au démarrage (code ' + $app.ExitCode + ').') }
    }
    Write-Host 'Terminé.' -ForegroundColor Green
    if ($warnings) { Start-Sleep 6 } else { Start-Sleep 1 }
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
