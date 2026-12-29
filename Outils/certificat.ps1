param([Parameter(Mandatory)][string]$Sortie, [Parameter(Mandatory)][string]$MotDePasse, [string]$Nom = 'AUREA', [int]$Annees = 5)
$ErrorActionPreference = 'Stop'
$magasin = 'Cert:\CurrentUser\My'
$certificat = New-SelfSignedCertificate -DnsName $Nom -CertStoreLocation $magasin -KeyAlgorithm RSA -KeyLength 2048 -KeyExportPolicy Exportable -NotAfter (Get-Date).AddYears($Annees)
try {
    Export-PfxCertificate -Cert $certificat -FilePath $Sortie -Password (ConvertTo-SecureString $MotDePasse -AsPlainText -Force) | Out-Null
} finally {
    Remove-Item (Join-Path $magasin $certificat.Thumbprint) -DeleteKey
}
