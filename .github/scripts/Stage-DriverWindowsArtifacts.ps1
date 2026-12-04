[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$RepositoryDirectory,

    [Parameter(Mandatory)]
    [string]$ArtifactsDirectory,

    [Parameter(Mandatory)]
    [string]$TestCertificatePath,

    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',

    [ValidateSet('x64')]
    [string]$Platform = 'x64',

    [switch]$SkipAttestation
)

$ErrorActionPreference = 'Stop'

$repositoryDirectoryFull = [System.IO.Path]::GetFullPath($RepositoryDirectory)
$artifactsDirectoryFull = [System.IO.Path]::GetFullPath($ArtifactsDirectory)
$testCertificatePathFull = [System.IO.Path]::GetFullPath($TestCertificatePath)
$driverArtifactDirectory = Join-Path $artifactsDirectoryFull 'BlackSharp.Driver-windows-native-x64'

function Copy-RequiredFile {
    param(
        [Parameter(Mandatory)]
        [string]$Source,

        [Parameter(Mandatory)]
        [string]$Destination
    )

    if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) {
        throw "Required driver artifact file is missing: $Source"
    }

    $destinationDirectory = Split-Path -Parent $Destination
    New-Item -ItemType Directory -Path $destinationDirectory -Force | Out-Null
    Copy-Item -LiteralPath $Source -Destination $Destination -Force
}

if (-not $SkipAttestation) {
    $attestationSourceDirectory = Join-Path $repositoryDirectoryFull (
        "HAWK\package\$Platform\$Configuration"
    )
    $attestationDestinationDirectory = Join-Path $driverArtifactDirectory 'Attestation'

    # Stage the submission CAB and its component files together.
    foreach ($fileName in @('Driver_Attestation.cab', 'HAWK.inf', 'HAWK.sys', 'HAWK.pdb', 'HAWK.cat')) {
        Copy-RequiredFile `
            -Source (Join-Path $attestationSourceDirectory $fileName) `
            -Destination (Join-Path $attestationDestinationDirectory $fileName)
    }

    Copy-RequiredFile `
        -Source (Join-Path $repositoryDirectoryFull 'HAWK\attestation-package.ps1') `
        -Destination (Join-Path $attestationDestinationDirectory 'attestation-package.ps1')

    Copy-RequiredFile `
        -Source (Join-Path $repositoryDirectoryFull 'HAWK\AttestationSigning.md') `
        -Destination (Join-Path $attestationDestinationDirectory 'AttestationSigning.md')
}

$testSignedDirectory = Join-Path $driverArtifactDirectory 'TestSigned'

Copy-RequiredFile `
    -Source (Join-Path $repositoryDirectoryFull "$Platform\$Configuration\HAWK.sys") `
    -Destination (Join-Path $testSignedDirectory 'HAWK.sys')

Copy-RequiredFile `
    -Source $testCertificatePathFull `
    -Destination (Join-Path $testSignedDirectory 'HAWK-TestCertificate.cer')

Copy-RequiredFile `
    -Source (Join-Path $repositoryDirectoryFull 'HAWK\TestSigning.md') `
    -Destination (Join-Path $testSignedDirectory 'TestSigning.md')

Write-Host "Staged Windows driver artifacts in: $driverArtifactDirectory"
