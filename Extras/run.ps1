param([switch]$Verifier, [switch]$Veilleur)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$build = Join-Path $root 'build\Desktop_Qt_6_7_3_MinGW_64_bit_Debug'
$exe = Join-Path $build 'debug\AureaEmployes.exe'
$arduino = Join-Path $root 'Arduino'
$sketch = Join-Path $arduino 'pointage_badge'
$hex = Join-Path $arduino 'build\pointage_badge.ino.hex'
$sent = Join-Path $arduino 'build\televerse.txt'
$cli = Join-Path $env:USERPROFILE 'arduino-cli\arduino-cli.exe'
$qt = 'C:\Qt\6.7.3\mingw_64\bin'
$mingw = 'C:\Qt\Tools\mingw1120_64\bin'
$warnings = 0

function Show-Warning($text) {
    $script:warnings++
    Write-Host ('     Attention : ' + $text) -ForegroundColor Yellow
}

function Get-Aurea {
    Get-CimInstance Win32_Process -Filter "Name='AureaEmployes.exe'" -ErrorAction SilentlyContinue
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

function Wait-Oracle {
    $limit = (Get-Date).AddMinutes(3)
    $lsnr = Get-Command lsnrctl -ErrorAction SilentlyContinue
    while ((Get-Date) -lt $limit) {
        $open = $false
        try {
            $tcp = New-Object Net.Sockets.TcpClient
            $tcp.Connect('127.0.0.1', 1521)
            $open = $tcp.Connected
            $tcp.Close()
        } catch {}
        if ($open) {
            if (-not $lsnr) { Start-Sleep 10; return $true }
            $status = (& $lsnr.Source status 2>$null) -join "`n"
            if ($status -match 'Service "XE[^"]*"[^\n]*\n[^\n]*READY') { return $true }
        }
        Start-Sleep 3
    }
    return $false
}

try {
    Write-Host '1/6  Configuration'
    $settings = Join-Path $root '.qtcreator\AureaEmployes.pro.user'
    if (Test-Path $settings) {
        $user = Get-Content $settings -Raw -Encoding UTF8
        foreach ($m in [regex]::Matches($user, '>(AUREA_[A-Z_]+)=([^<]*)<')) {
            [Environment]::SetEnvironmentVariable($m.Groups[1].Value, [Net.WebUtility]::HtmlDecode($m.Groups[2].Value), 'Process')
        }
    }
    if (-not $env:AUREA_ORACLE_PASSWORD) { Show-Warning 'le mot de passe Oracle est absent de Qt Creator.' }
    $env:PATH = "$qt;$mingw;" + $env:PATH
    $startup = [Environment]::GetFolderPath('Startup')
    $link = Join-Path $startup 'AUREA veilleur.lnk'
    if (-not (Test-Path $link)) {
        $shell = New-Object -ComObject WScript.Shell
        $short = $shell.CreateShortcut($link)
        $short.TargetPath = Join-Path $root 'Run.bat'
        $short.Arguments = '-Veilleur'
        $short.WorkingDirectory = $root
        $short.WindowStyle = 7
        $short.Save()
        Write-Host '     Veilleur de badges ajouté au démarrage de Windows.'
    }

    Write-Host '2/6  Compilation AUREA'
    try {
        $sources = Get-ChildItem $root -Recurse -File -Include *.cpp, *.h, *.ui, *.pro, *.qrc, *.qss |
            Where-Object { $_.FullName -notlike "$root\build*" }
        $newest = ($sources | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime
        if (-not (Test-Path $exe) -or $newest -gt (Get-Item $exe).LastWriteTime) {
            if ((Get-OpenApp).Count) { throw 'fermez AUREA pour recompiler.' }
            Stop-Watcher
            New-Item -ItemType Directory -Force $build | Out-Null
            Push-Location $build
            try {
                $pro = Join-Path $root 'AureaEmployes.pro'
                if (-not (Test-Path 'Makefile') -or (Get-Item $pro).LastWriteTime -gt (Get-Item 'Makefile').LastWriteTime) {
                    & "$qt\qmake.exe" $pro -spec win32-g++ 'CONFIG+=debug' | Out-Null
                    if ($LASTEXITCODE) { throw 'qmake a échoué.' }
                }
                & "$mingw\mingw32-make.exe" -f Makefile.Debug -j8 2>&1 | Where-Object { $_ -match 'error' } | ForEach-Object { Write-Host "     $_" }
                if ($LASTEXITCODE) { throw 'la compilation a échoué.' }
                (Get-Item $exe).LastWriteTime = Get-Date
            } finally { Pop-Location }
            Write-Host '     Programme recompilé.'
        }
    } catch { Show-Warning $_.Exception.Message }
    if (-not (Test-Path $exe)) { throw 'AUREA n''est pas compilé : ouvrez le projet une fois dans Qt Creator.' }

    Write-Host '3/6  Oracle'
    $stopped = @('OracleXETNSListener', 'OracleServiceXE' | Where-Object { (Get-Service $_).Status -ne 'Running' -or (Get-Service $_).StartType -ne 'Automatic' })
    if ($stopped.Count) {
        $commands = ($stopped | ForEach-Object { "Set-Service $_ -StartupType Automatic; Start-Service $_" }) -join '; '
        Start-Process powershell -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList "-NoProfile -Command $commands"
        foreach ($s in $stopped) { (Get-Service $s).WaitForStatus('Running', '00:01:30') }
    }
    if (-not (Wait-Oracle)) { Show-Warning 'Oracle met du temps à démarrer, AUREA réessaiera.' }

    Write-Host '4/6  Arduino'
    $port = Get-ArduinoPort
    try {
        $ino = Join-Path $sketch 'pointage_badge.ino'
        if (-not (Test-Path $cli)) { throw 'arduino-cli est introuvable.' }
        if (-not (Test-Path $hex) -or (Get-Item $ino).LastWriteTime -gt (Get-Item $hex).LastWriteTime) {
            & $cli compile -b arduino:avr:uno --output-dir (Split-Path $hex) $sketch | Out-Null
            if ($LASTEXITCODE) { throw 'la compilation Arduino a échoué.' }
        }
        if (-not $port) {
            Write-Host '     Carte non branchée : le badge virtuel reste disponible.'
        } elseif (-not (Test-Path $sent) -or (Get-Item $hex).LastWriteTime -gt (Get-Item $sent).LastWriteTime) {
            if ((Get-OpenApp).Count) { throw 'fermez AUREA pour téléverser le nouveau programme Arduino.' }
            Stop-Watcher
            & $cli upload -p $port -b arduino:avr:uno --input-dir (Split-Path $hex) $sketch | Out-Null
            if ($LASTEXITCODE) { throw "le téléversement sur $port a échoué (port occupé ?)." }
            Set-Content $sent $port
            Write-Host "     Programme téléversé sur $port."
        } else {
            Write-Host "     Carte prête sur $port."
        }
    } catch { Show-Warning $_.Exception.Message }

    Write-Host '5/6  Wokwi'
    if ($port) {
        Remove-Item Env:AUREA_WOKWI -ErrorAction SilentlyContinue
        Write-Host '     Inutile : la vraie carte est branchée.'
    } elseif (-not $Veilleur) {
        try {
            $code = (Get-Command code.cmd -ErrorAction SilentlyContinue | Select-Object -First 1).Source
            if (-not $code) { $code = Join-Path $env:LOCALAPPDATA 'Programs\Microsoft VS Code\bin\code.cmd' }
            if (-not (Test-Path $code)) { throw 'VS Code est introuvable, le badge virtuel reste disponible.' }
            $env:AUREA_WOKWI = '1'
            if (-not $Verifier) { & $code $arduino }
        } catch { Show-Warning $_.Exception.Message }
    }

    Write-Host '6/6  AUREA'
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
