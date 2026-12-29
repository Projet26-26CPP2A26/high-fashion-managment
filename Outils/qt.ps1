function Find-Qt {
    foreach ($root in 'C:\Qt', 'D:\QT') {
        $kit = Join-Path $root '6.7.3\mingw_64\bin'
        $mingw = Join-Path $root 'Tools\mingw1120_64\bin'
        if ((Test-Path (Join-Path $kit 'qmake.exe')) -and (Test-Path (Join-Path $mingw 'g++.exe'))) {
            return @{ Kit = $kit; Mingw = $mingw }
        }
    }
    throw 'Qt 6.7.3 (MinGW 64 bits) est introuvable dans C:\Qt et D:\QT.'
}

function Build-Project([string]$pro, [string]$folder, [string[]]$config = @(), [string]$target = '', [int]$jobs = 6) {
    $qt = Find-Qt
    $env:PATH = "$($qt.Kit);$($qt.Mingw);" + $env:PATH
    New-Item -ItemType Directory -Force $folder | Out-Null
    Push-Location $folder
    try {
        & "$($qt.Kit)\qmake.exe" $pro -spec win32-g++ @config | Out-Null
        if ($LASTEXITCODE) { throw "qmake a échoué pour $(Split-Path $pro -Leaf)." }
        $log = Join-Path $folder 'compilation.log'
        cmd /c "mingw32-make.exe -j$jobs $target > `"$log`" 2>&1"
        if ($LASTEXITCODE) {
            Get-Content $log | Where-Object { $_ -match 'error:|undefined reference|multiple definition|Error \d' -and $_ -notmatch '^g\+\+' } |
                Select-Object -First 25 | ForEach-Object { Write-Host $_ }
            throw "la compilation de $(Split-Path $pro -Leaf) a échoué (journal : $log)."
        }
    } finally { Pop-Location }
}
