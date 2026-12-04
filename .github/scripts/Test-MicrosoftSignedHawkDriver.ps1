[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$DriverPath,

    [Parameter(Mandatory)]
    [string]$TestCertificatePath,

    [string]$VersionPath = (Join-Path $PSScriptRoot '..\..\Versions\HAWK_SIGNED.VERSION')
)

$ErrorActionPreference = 'Stop'

$driverPathFull = [System.IO.Path]::GetFullPath($DriverPath)
$testCertificatePathFull = [System.IO.Path]::GetFullPath($TestCertificatePath)
$versionPathFull = [System.IO.Path]::GetFullPath($VersionPath)

if (-not (Test-Path -LiteralPath $driverPathFull -PathType Leaf)) {
    throw "The Microsoft-signed HAWK driver is missing: $driverPathFull"
}

if (-not (Test-Path -LiteralPath $testCertificatePathFull -PathType Leaf)) {
    throw "The HAWK test certificate is missing: $testCertificatePathFull"
}

if (-not (Test-Path -LiteralPath $versionPathFull -PathType Leaf)) {
    throw "The signed HAWK version file is missing: $versionPathFull"
}

$expectedVersionText = (Get-Content -LiteralPath $versionPathFull -Raw).Trim()

if ($expectedVersionText -notmatch '^\d+\.\d+\.\d+$') {
    throw "The signed HAWK version in ${versionPathFull} is invalid: $expectedVersionText"
}

$expectedVersionSource = [Version]::Parse($expectedVersionText)
$expectedVersion = [Version]::new(
    $expectedVersionSource.Major,
    $expectedVersionSource.Minor,
    $expectedVersionSource.Build,
    0
)
$actualVersionText = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($driverPathFull).FileVersion
$actualVersion = [Version]::Parse((($actualVersionText -replace ' ', '') -replace ',', '.'))

if ($actualVersion -ne $expectedVersion) {
    throw "HAWK.sys version mismatch. Expected $expectedVersion, found $actualVersion."
}

$signature = Get-AuthenticodeSignature -LiteralPath $driverPathFull
$testCertificate =
    [System.Security.Cryptography.X509Certificates.X509Certificate2]::new(
        $testCertificatePathFull
    )

if (-not $signature.SignerCertificate -or $signature.Status -ne 'Valid') {
    throw 'HAWK.sys does not have a valid embedded Authenticode signature.'
}

if ($signature.SignerCertificate.Thumbprint -eq $testCertificate.Thumbprint) {
    throw 'The test-signed HAWK.sys must not be used for a release.'
}

if ($signature.SignerCertificate.Subject -notmatch 'Microsoft') {
    throw "HAWK.sys is not signed by Microsoft: $($signature.SignerCertificate.Subject)"
}

Write-Host "Validated Microsoft-signed HAWK driver: $driverPathFull"
Write-Host "Version: $actualVersion"
Write-Host "Signer: $($signature.SignerCertificate.Subject)"
