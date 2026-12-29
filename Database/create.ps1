param([switch]$Test)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$account = if ($Test) { 'integration_test' } else { 'integration' }
$settings = Join-Path $root $(if ($Test) { 'serveur.test.ini' } else { 'serveur.local.ini' })
. (Join-Path $PSScriptRoot 'oracle.ps1')
. (Join-Path $root 'Outils\prive.ps1')

function New-Password {
    $letters = 'abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789'
    $random = New-Object byte[] 24
    [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($random)
    return 'A' + -join ($random | ForEach-Object { $letters[$_ % $letters.Length] })
}

# Garde la partie [serveur] du fichier s'il y en a une. preparee=oui n'est écrit qu'à la fin.
function Save-Settings([string]$ready) {
    $kept = @()
    $inside = $false
    if ((Test-Path $settings) -and -not $Test) {
        foreach ($line in [IO.File]::ReadAllLines($settings)) {
            if ($line -match '^\[(.+)\]') { $inside = $Matches[1] -eq 'oracle' }
            if (-not $inside) { $kept += $line }
        }
    }
    Set-PrivateFile $settings ($kept + @('[oracle]', 'hote=localhost', 'port=1521', "service=$service", "utilisateur=$account",
        ('motdepasse="' + $password.Replace('\', '\\').Replace('"', '\"') + '"'), "preparee=$ready"))
}

function Test-Row([string]$user, [string]$secret, [string]$query) {
    $lines = @("CONNECT $user/`"$secret`"@//localhost:1521/$service", $query, 'EXIT')
    return [bool](($lines | & $sqlplus -S -L /nolog) -match '^DEJA_LA')
}

try {
    Write-Host "Création de la base Oracle $($account.ToUpper())" -ForegroundColor Yellow
    if ($Test) { Write-Host 'Base séparée, réservée aux essais : aucune donnée réelle n''est touchée.' }
    $sqlplus = Find-SqlPlus
    $service = Find-Service
    $system = $null
    for ($try = 1; -not $system; $try++) {
        $typed = Read-Secret 'Mot de passe Oracle de SYSTEM (choisi pendant l''installation)'
        if ($typed -and (Test-Oracle 'system' $typed)) { $system = $typed; break }
        if ($try -ge 4) { throw 'mot de passe refusé 4 fois. Relancez ce script plus tard, Oracle finit par bloquer le compte.' }
        Write-Host 'Mot de passe refusé par Oracle, recommencez.' -ForegroundColor Red
    }
    # Une base INTEGRATION déjà remplie est gardée : seules les tables du mode multi-utilisateur y sont ajoutées.
    $exists = -not $Test -and (Test-Row 'system' $system "SELECT 'DEJA_LA' FROM dba_users WHERE username = 'INTEGRATION';")
    if ($exists) {
        Write-Host 'La base INTEGRATION existe déjà : ses données sont gardées.'
        $password = $null
        # Un essai précédent interrompu a déjà enregistré le mot de passe.
        if ((Test-Path $settings) -and [IO.File]::ReadAllText($settings) -match '(?m)^motdepasse="([A-Za-z0-9]+)"') {
            if (Test-Oracle $account $Matches[1]) { $password = $Matches[1] }
        }
        for ($try = 1; -not $password; $try++) {
            $typed = Read-Secret 'Mot de passe actuel de INTEGRATION'
            if ($typed -and (Test-Oracle $account $typed)) { $password = $typed; break }
            if ($try -ge 4) { throw 'mot de passe refusé 4 fois. Relancez ce script plus tard.' }
            Write-Host 'Mot de passe refusé par Oracle, recommencez.' -ForegroundColor Red
        }
        Save-Settings 'non'
    } else {
        $password = New-Password
        Save-Settings 'non'
        Invoke-Oracle 'system' $system (Join-Path $PSScriptRoot '01_user.sql') "$password $account"
    }
    if (-not (Test-Row $account $password "SELECT 'DEJA_LA' FROM user_tables WHERE table_name = 'EMPLOYEES';")) {
        Invoke-Oracle $account $password (Join-Path $PSScriptRoot '02_tables.sql')
        Invoke-Oracle $account $password (Join-Path $PSScriptRoot '03_demo.sql')
    }
    Invoke-Oracle $account $password (Join-Path $PSScriptRoot '04_multi_utilisateur.sql')
    Save-Settings 'oui'
    Write-Host "Base $($account.ToUpper()) prête." -ForegroundColor Green
} catch {
    Write-Host ('Erreur : ' + $_.Exception.Message) -ForegroundColor Red
    exit 1
}
