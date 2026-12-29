# Prépare puis lance le serveur AUREA. Relançable : ce qui est déjà prêt est gardé.
param([switch]$Preparer, [string]$MotDePasse)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$settings = Join-Path $root 'serveur.local.ini'
$clientSettings = Join-Path $root 'aurea.client.ini'
$folder = Join-Path $root 'build\serveur'
$exe = Join-Path $folder 'AUREA_Server.exe'
$rule = 'AUREA Serveur'
. (Join-Path $root 'Outils\qt.ps1')
. (Join-Path $root 'Outils\prive.ps1')

function Get-Address {
    $route = Get-NetRoute -DestinationPrefix '0.0.0.0/0' -ErrorAction SilentlyContinue |
        Sort-Object { $_.RouteMetric + (Get-NetIPInterface -InterfaceIndex $_.InterfaceIndex -AddressFamily IPv4).InterfaceMetric } |
        Select-Object -First 1
    if ($route) {
        $address = Get-NetIPAddress -InterfaceIndex $route.InterfaceIndex -AddressFamily IPv4 -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($address) { return $address.IPAddress }
    }
    return '127.0.0.1'
}

# Réponse du serveur sans son journal : Windows PowerShell prendrait celui-ci pour une erreur.
function Read-Server([string]$option) {
    $ErrorActionPreference = 'Continue'
    return (& $exe --config $settings $option 2>$null) -join "`n"
}

try {
    if ($MotDePasse) {
        if (-not (Test-Path $exe)) { throw 'lancez d''abord Server.bat une première fois.' }
        & $exe --config $settings --nouveau-mot-de-passe $MotDePasse
        exit $LASTEXITCODE
    }
    if (@(Get-Process AUREA_Server -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }).Count) {
        Write-Host 'Le serveur AUREA est déjà lancé.' -ForegroundColor Green
        exit 0
    }
    Write-Host '1/5  Programme serveur'
    Build-Project (Join-Path $root 'Serveur\Serveur.pro') $folder

    Write-Host '2/5  Base de données'
    if (-not (Test-Path $settings) -or -not (Select-String -Path $settings -Pattern '^preparee=oui' -Quiet)) {
        & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root 'Database\create.ps1')
        if ($LASTEXITCODE) { throw 'la base de données n''est pas prête.' }
    }

    Write-Host '3/5  Certificat'
    if (-not (Select-String -Path $settings -Pattern '^\[serveur\]' -Quiet)) {
        $random = New-Object byte[] 24
        [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($random)
        $secret = -join ($random | ForEach-Object { $_.ToString('x2') })
        $pfx = Join-Path $root 'aurea.pfx'
        & (Join-Path $root 'Outils\certificat.ps1') -Sortie $pfx -MotDePasse $secret -Nom 'AUREA'
        Protect-File $pfx
        $lines = @('[serveur]', 'https=8443', 'wss=8444', 'certificat=aurea.pfx', "certificat_motdepasse=$secret", '') + [IO.File]::ReadAllLines($settings)
        Set-PrivateFile $settings $lines
    }
    $print = (Read-Server '--empreinte').Trim()
    if ($print -notmatch '^[0-9a-f]{64}$') { throw 'le certificat du serveur est illisible.' }
    $ini = [IO.File]::ReadAllText($settings)
    $https = if ($ini -match '(?m)^https=(\d+)') { $Matches[1] } else { '8443' }
    $wss = if ($ini -match '(?m)^wss=(\d+)') { $Matches[1] } else { '8444' }
    $address = Get-Address
    [IO.File]::WriteAllLines($clientSettings, @('[serveur]', "adresse=$address", "https=$https", "wss=$wss", "empreinte=$print"))
    Write-Host "     Réglages des postes écrits dans aurea.client.ini (adresse $address)."

    Write-Host '4/5  Administrateur'
    $state = Read-Server '--verifier'
    if ($state -match 'Aucun administrateur') {
        $login = Read-Host 'Identifiant du premier administrateur (par exemple : responsable.rh)'
        & $exe --config $settings --creer-admin $login
        if ($LASTEXITCODE) { throw 'le compte administrateur n''a pas été créé. Relancez ce script.' }
    } elseif ($state -notmatch 'Base pr') { throw 'la base de données ne répond pas. Vérifiez que le service OracleServiceXE est démarré.' }

    Write-Host '5/5  Réseau'
    if (-not (Get-NetFirewallRule -DisplayName $rule -ErrorAction SilentlyContinue)) {
        Write-Host "     Le pare-feu de Windows bloque encore les autres PC (ports $https et $wss, réseaux privés seulement)."
        if ((Read-Host '     Les autoriser ? Windows demandera une confirmation (O/N)') -match '^[oO]') {
            $command = "New-NetFirewallRule -DisplayName '$rule' -Direction Inbound -Action Allow -Protocol TCP -LocalPort $https,$wss -Program '$($exe.Replace("'", "''"))' -Profile Private | Out-Null"
            $encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($command))
            Start-Process powershell -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList "-NoProfile -EncodedCommand $encoded"
        } else { Write-Host '     Seul ce PC pourra se connecter.' }
    }
    if ($Preparer) { Write-Host 'Serveur prêt.' -ForegroundColor Green; exit 0 }
    Write-Host 'Serveur lancé. Gardez cette fenêtre ouverte ; Ctrl+C pour arrêter.' -ForegroundColor Green
    & $exe --config $settings
    exit $LASTEXITCODE
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
