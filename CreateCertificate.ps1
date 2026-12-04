[CmdletBinding()]
param(
    [string]$Subject = 'CN=HAWK Test Certificate',

    [string]$CertificatePath = (Join-Path $PSScriptRoot 'TestCert.cer'),

    [string]$PfxPath = (Join-Path $PSScriptRoot 'TestCert.pfx'),

    [Security.SecureString]$PfxPassword,

    [DateTime]$NotAfter = (Get-Date).AddYears(10),

    [string]$LocalBuildPropertiesPath = (
        Join-Path $PSScriptRoot 'HAWK.TestSigning.local.props'
    ),

    [switch]$Force
)

$ErrorActionPreference = 'Stop'

function Protect-PrivateFile {
    param(
        [Parameter(Mandatory)]
        [string]$Path
    )

    $currentUser =
        [Security.Principal.WindowsIdentity]::GetCurrent().User
    $accessRule = [Security.AccessControl.FileSystemAccessRule]::new(
        $currentUser,
        [Security.AccessControl.FileSystemRights]::FullControl,
        [Security.AccessControl.AccessControlType]::Allow
    )
    $accessControl = [Security.AccessControl.FileSecurity]::new()
    $accessControl.SetAccessRuleProtection($true, $false)
    $accessControl.AddAccessRule($accessRule)
    Set-Acl -LiteralPath $Path -AclObject $accessControl
}

if ($NotAfter -le (Get-Date)) {
    throw 'The certificate expiration date must be in the future.'
}

$certificatePathFull = [System.IO.Path]::GetFullPath($CertificatePath)
$pfxPathFull = [System.IO.Path]::GetFullPath($PfxPath)
$localBuildPropertiesPathFull =
    [System.IO.Path]::GetFullPath($LocalBuildPropertiesPath)

# Export the generated certificate to every location consumed by the build and packaging workflow.
foreach ($outputPath in @(
    $certificatePathFull
    $pfxPathFull
    $localBuildPropertiesPathFull
)) {
    if ((Test-Path -LiteralPath $outputPath) -and -not $Force) {
        throw "The certificate output already exists: $outputPath. Use -Force to replace it."
    }

    $outputDirectory = Split-Path -Parent $outputPath

    if ($outputDirectory) {
        New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
    }
}

if ($null -eq $PfxPassword) {
    $PfxPassword = Read-Host `
        -Prompt 'Password for the local HAWK test-signing PFX' `
        -AsSecureString
}

if ($PfxPassword.Length -eq 0) {
    throw 'The test-signing PFX password must not be empty.'
}

$certificate = $null

try {
    $certificate = New-SelfSignedCertificate `
        -Subject $Subject `
        -FriendlyName 'HAWK private test-signing certificate' `
        -Type CodeSigningCert `
        -CertStoreLocation 'Cert:\CurrentUser\My' `
        -KeyAlgorithm RSA `
        -KeyLength 3072 `
        -KeyExportPolicy Exportable `
        -HashAlgorithm SHA256 `
        -NotAfter $NotAfter

    Export-Certificate `
        -Cert $certificate `
        -FilePath $certificatePathFull `
        -Force |
        Out-Null

    Export-PfxCertificate `
        -Cert $certificate `
        -FilePath $pfxPathFull `
        -Password $PfxPassword `
        -ChainOption EndEntityCertOnly `
        -NoProperties `
        -Force |
        Out-Null

    $passwordPointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR(
        $PfxPassword
    )

    try {
        $plainTextPassword =
            [Runtime.InteropServices.Marshal]::PtrToStringBSTR($passwordPointer)
        $escapedPfxPath =
            [Security.SecurityElement]::Escape($pfxPathFull)
        $escapedPassword =
            [Security.SecurityElement]::Escape($plainTextPassword)
        $localBuildProperties = @"
<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <PropertyGroup>
    <TestCertificatePfxPath>$escapedPfxPath</TestCertificatePfxPath>
    <TestCertificatePassword>$escapedPassword</TestCertificatePassword>
  </PropertyGroup>
</Project>
"@

        $localBuildProperties = [Text.RegularExpressions.Regex]::Replace(
            $localBuildProperties,
            "\r\n|\r|\n",
            "`r`n"
        )
        [IO.File]::WriteAllText(
            $localBuildPropertiesPathFull,
            $localBuildProperties,
            [Text.UTF8Encoding]::new($false)
        )
        Protect-PrivateFile -Path $pfxPathFull
        Protect-PrivateFile -Path $localBuildPropertiesPathFull
    }
    finally {
        if ($passwordPointer -ne [IntPtr]::Zero) {
            [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($passwordPointer)
        }

        $plainTextPassword = $null
    }

    Write-Host "Public certificate: $certificatePathFull"
    Write-Host "Private test certificate: $pfxPathFull"
    Write-Host "Local MSBuild configuration: $localBuildPropertiesPathFull"
    Write-Host "Subject: $($certificate.Subject)"
    Write-Host "Thumbprint: $($certificate.Thumbprint)"
    Write-Host "Expires: $($certificate.NotAfter.ToString('O'))"

}
finally {
    if ($certificate) {
        Remove-Item -LiteralPath "Cert:\CurrentUser\My\$($certificate.Thumbprint)" -Force
    }
}
