param(
    [ValidateSet('Debug','Release')]
    [string]$Configuration = 'Release',

    [ValidateSet('x64')]
    [string]$Platform = 'x64',

    [string]$OsList = '10_X64',

    [string]$WdkBinRoot,

    [string]$CabPath,

    [string]$CertThumbprint,

    [string]$TimestampUrl = 'http://timestamp.digicert.com'
)

$ErrorActionPreference = 'Stop'

$driverProjectDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repositoryDir = [System.IO.Path]::GetFullPath((Join-Path $driverProjectDir '..'))
$driverOutputDir = Join-Path $repositoryDir "$Platform\$Configuration"
$sysPath = Join-Path $driverOutputDir 'HAWK.sys'
$pdbPath = Join-Path $driverOutputDir 'HAWK.pdb'
$infTemplatePath = Join-Path $driverProjectDir 'HAWK.inf.in'
$versionPath = Join-Path $repositoryDir 'Versions\HAWK.VERSION'
$packageDir = Join-Path $driverProjectDir "package\$Platform\$Configuration"

if (-not (Test-Path $sysPath)) {
    throw "Driver not found: $sysPath. Please build Driver first (Configuration=$Configuration, Platform=$Platform)."
}

if (-not (Test-Path -LiteralPath $infTemplatePath -PathType Leaf)) {
    throw "INF template not found: $infTemplatePath"
}

if (-not (Test-Path -LiteralPath $versionPath -PathType Leaf)) {
    throw "HAWK version file not found: $versionPath"
}

if (-not (Test-Path $pdbPath)) {
    throw "PDB not found: $pdbPath. Please build with debug information enabled."
}

if (-not $CabPath) {
    $CabPath = Join-Path $packageDir 'Driver_Attestation.cab'
}

New-Item -ItemType Directory -Path $packageDir -Force | Out-Null

$hawkVersion = (Get-Content -LiteralPath $versionPath -Raw).Trim()

if ($hawkVersion -notmatch '^\d+\.\d+\.\d+$') {
    throw "Invalid HAWK version in ${versionPath}: $hawkVersion"
}

$infPath = Join-Path $packageDir 'HAWK.inf'
$infContent = (Get-Content -LiteralPath $infTemplatePath -Raw).Replace('@HAWK_VERSION@', $hawkVersion)

Set-Content -LiteralPath $infPath -Value $infContent -Encoding ASCII -NoNewline

Copy-Item -Path $sysPath -Destination (Join-Path $packageDir 'HAWK.sys') -Force
Copy-Item -Path $pdbPath -Destination (Join-Path $packageDir 'HAWK.pdb') -Force

$toolRoots = @()

if ($WdkBinRoot) {
    if (-not (Test-Path -LiteralPath $WdkBinRoot -PathType Container)) {
        throw "WDK tools directory not found: $WdkBinRoot"
    }

    $toolRoots += [System.IO.Path]::GetFullPath($WdkBinRoot)
}

$installedKitsBinRoot = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
if (Test-Path -LiteralPath $installedKitsBinRoot -PathType Container) {
    $toolRoots += $installedKitsBinRoot
}

$inf2cat = $null

# Search every configured WDK tool root until Inf2Cat is found.
foreach ($toolRoot in $toolRoots) {
    $inf2cat = Get-ChildItem -LiteralPath $toolRoot -Recurse -Filter 'Inf2Cat.exe' -File -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending |
        Select-Object -First 1 -ExpandProperty FullName

    if ($inf2cat) {
        break
    }
}

if (-not $inf2cat) {
    throw 'Inf2Cat.exe was not found. Restore the WDK NuGet package or install the WDK.'
}

& $inf2cat /driver:"$packageDir" /os:$OsList
if ($LASTEXITCODE -ne 0) {
    throw "Inf2Cat failed (ExitCode=$LASTEXITCODE)."
}

$ddfPath = Join-Path $packageDir 'DriverPackage.ddf'
$cabDir = Split-Path -Parent $CabPath
$cabName = Split-Path -Leaf $CabPath
New-Item -ItemType Directory -Path $cabDir -Force | Out-Null

$driverInfInPackage = Join-Path $packageDir 'HAWK.inf'
$driverSysInPackage = Join-Path $packageDir 'HAWK.sys'
$driverCatInPackage = Join-Path $packageDir 'HAWK.cat'
$driverPdbInPackage = Join-Path $packageDir 'HAWK.pdb'

$ddfLines = @(
    '.OPTION EXPLICIT'
    ".Set CabinetNameTemplate=$cabName"
    ".Set DiskDirectoryTemplate=$cabDir"
    '.Set CompressionType=MSZIP'
    '.Set Cabinet=on'
    '.Set Compress=on'
    '.Set DestinationDir=HAWK'
    "`"$driverInfInPackage`""
    "`"$driverSysInPackage`""
    "`"$driverPdbInPackage`""
    "`"$driverCatInPackage`""
)

Set-Content -Path $ddfPath -Value $ddfLines -Encoding ASCII

makecab /F $ddfPath | Out-Null
if ($LASTEXITCODE -ne 0) {
    throw "makecab failed (ExitCode=$LASTEXITCODE)."
}

if ($CertThumbprint) {
    $signtool = $null

    # Search every configured WDK tool root until the signing utility is found.
    foreach ($toolRoot in $toolRoots) {
        $signtool = Get-ChildItem -LiteralPath $toolRoot -Recurse -Filter 'signtool.exe' -File -ErrorAction SilentlyContinue |
            Sort-Object FullName -Descending |
            Select-Object -First 1 -ExpandProperty FullName

        if ($signtool) {
            break
        }
    }

    if (-not $signtool) {
        throw 'signtool.exe was not found.'
    }
    & $signtool sign /fd SHA256 /sha1 $CertThumbprint /tr $TimestampUrl /td SHA256 "$CabPath"
    if ($LASTEXITCODE -ne 0) {
        throw "CAB signing failed (ExitCode=$LASTEXITCODE)."
    }
}

Write-Host "Done. Attestation package: $CabPath"
Write-Host "Included: HAWK.inf, HAWK.sys, HAWK.pdb, HAWK.cat"
if (-not $CertThumbprint) {
    Write-Host 'Note: CAB is not signed yet. For attestation upload, the CAB must be signed with an EV certificate.'
}
