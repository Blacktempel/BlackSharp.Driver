[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$SignToolPath,

    [Parameter(Mandatory)]
    [string]$CertificatePath,

    [Parameter(Mandatory)]
    [string]$DriverPath
)

$ErrorActionPreference = 'Stop'

$certificatePassword = $env:HAWK_TEST_CERTIFICATE_PASSWORD

if ([string]::IsNullOrWhiteSpace($certificatePassword)) {
    throw 'The HAWK test-signing certificate password was not provided.'
}

if (-not (Test-Path -LiteralPath $SignToolPath -PathType Leaf)) {
    throw "SignTool was not found: $SignToolPath"
}

if (-not (Test-Path -LiteralPath $CertificatePath -PathType Leaf)) {
    throw "The HAWK test-signing certificate was not found: $CertificatePath"
}

if (-not (Test-Path -LiteralPath $DriverPath -PathType Leaf)) {
    throw "The HAWK driver was not found: $DriverPath"
}

& $SignToolPath sign `
    /fd SHA256 `
    /v `
    /f $CertificatePath `
    /p $certificatePassword `
    $DriverPath

if ($LASTEXITCODE -ne 0) {
    throw "Driver test-signing failed with exit code $LASTEXITCODE."
}
