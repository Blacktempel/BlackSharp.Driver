# Kernel Driver

This directory contains the native Windows kernel driver project.
The build output is `HAWK.sys`. The directory also contains the
versioned INF template and packaging script required to submit the driver binary
for Microsoft Attestation Signing.

Microsoft signing is required because modern x64 Windows versions
load kernel-mode drivers only when they carry a valid signature
trusted by Windows. Attestation Signing is the Microsoft signing
flow used for this driver package. WHCP/HLK certification is a
separate process and is _currently_ not covered here.

## Overview of Release process

1. Build the driver as `Release|x64`.
2. Create an attestation package containing `HAWK.inf`, `HAWK.sys`, `HAWK.pdb` and `HAWK.cat`.
3. Sign the CAB with the registered EV code-signing certificate.
4. Upload the signed CAB to Partner Center as an attestation submission.
5. Download the Microsoft-signed result.
6. Use the Microsoft-signed `HAWK.sys` as the final runtime binary.
7. Build the managed driver wrapper, which embeds the selected `HAWK.sys`
   and its integrity hash
8. Test on a clean target system.

## Prerequisites

- Windows 10/11 Desktop as the target platform.
- Windows Driver Kit (WDK), including `Inf2Cat.exe` and `signtool.exe`.
- Access to the Microsoft Partner Center / Hardware Developer Program.
- At least one valid EV code-signing certificate registered with the Partner Center account.
- Permission to sign CAB files with the EV certificate.

Important: The EV certificate does not replace the Microsoft signature.
It is used for organization verification, Partner Center certificate
association and signing the submission CAB. The signature that matters
for loading the kernel driver is added by Microsoft after the attestation submission.

## 1. Build the Driver

The build produces the driver files under:

```text
x64\Release\HAWK.sys
x64\Release\HAWK.pdb
```

Use the release build for the Microsoft submission.
Development test signatures are not relevant for the final signed driver binary.

## 2. Create the Attestation Package

Create the package with the existing script:

```powershell
powershell -ExecutionPolicy Bypass -File HAWK\attestation-package.ps1 -Configuration Release -Platform x64
```

The script performs the submission packaging steps:

- generates `HAWK.inf` from `HAWK.inf.in` and `Versions/HAWK.VERSION`, then copies `HAWK.sys` and `HAWK.pdb` into the package directory,
- generates `HAWK.cat` with `Inf2Cat.exe`,
- creates the CAB file for Partner Center.

Output:

```text
HAWK\package\x64\Release\Driver_Attestation.cab
```

## 3. Sign the CAB with the EV Certificate

The CAB file must be signed before upload with a certificate that is
registered with the Partner Center account. If the EV certificate is
available by thumbprint, the package script can sign it directly:

```powershell
powershell -ExecutionPolicy Bypass -File HAWK\attestation-package.ps1 -Configuration Release -Platform x64 -CertThumbprint <EV_CERT_THUMBPRINT>
```

Alternatively, sign the generated CAB manually:

```cmd
signtool sign /fd SHA256 /sha1 <EV_CERT_THUMBPRINT> /tr http://timestamp.digicert.com /td SHA256 /v HAWK\package\x64\Release\Driver_Attestation.cab
```

The exact `signtool` command can differ depending on the certificate authority,
HSM, or token setup. The important parts are SHA-256 signing and using a
code-signing certificate registered with Partner Center.

## 4. Submit the CAB in Partner Center

1. Open the Partner Center hardware dashboard:
   <https://partner.microsoft.com/dashboard/hardware/Search>
2. Select `Submit new hardware`.
3. Enter a clear product or submission name.
4. Upload the signed `Driver_Attestation.cab`.
5. Leave test-signing options disabled unless a CoDev or SSRK test flow is required.
6. Select the requested attestation signature under `Requested Signatures`.
7. Submit the package and wait for processing to finish.
8. Download the Microsoft-signed result.

Attestation Signing does not make the driver Windows Certified.
It only indicates that Windows trusts the driver signature.

## 5. Use the Microsoft-Signed HAWK.sys

After downloading the result from Partner Center, extract the returned package.
The Microsoft-signed `HAWK.sys` is the final runtime binary.

Place the final runtime binary at:

```text
HAWK\SignedDriver\HAWK.sys
```

The `BlackSharp.Driver` build checks this location first. If the file exists,
it is compressed and embedded as `HAWK.sys.gz` instead of the locally built driver.
If it does not exist, development builds continue to use `x64\<Configuration>\HAWK.sys`.

Official release builds should require the signed file explicitly:

```cmd
dotnet build BlackSharp.Driver\BlackSharp.Driver.csproj -c Release /p:RequireSignedHawkDriver=true
```

This prevents the build from falling back to the locally built driver.
The property requires the file to exist. Signature and version validation
are separate checks in the release workflow. The INF, CAT and CAB files
remain part of the submission package and therefore are not embedded.

Typical flow:

1. Take the Microsoft-signed `HAWK.sys` from the returned package.
2. Copy it to `HAWK\SignedDriver\HAWK.sys`.
3. Set `Versions/HAWK_SIGNED.VERSION` to the signed driver's version.
4. Build with `/p:RequireSignedHawkDriver=true`.
5. The build automatically computes and embeds the hash of exactly this file.

If a consuming loader performs runtime extraction or hash verification,
it must verify the exact Microsoft-signed `HAWK.sys` that came back from Partner Center.

## 6. Verify the Automatically Embedded HAWK.sys Hash

The embedding target computes a hash of the decompressed
`HAWK.sys.gz` payload and writes it to an intermediate C# source file under
`obj`. At startup, the managed assembly verifies that the extracted
driver matches the embedded payload and checks the expected hash.
No tracked source file or manually maintained hash needs to be updated.

This internal integrity check is independent of Microsoft driver signing.

If the signed file is absent and the build allows a local fallback:
the same process hashes and embeds the locally built driver.

## 7. Verify the Signature

Run the same check used by the release workflow from the repository root:

```powershell
& .\.github\scripts\Test-MicrosoftSignedHawkDriver.ps1 `
    -DriverPath .\HAWK\SignedDriver\HAWK.sys `
    -TestCertificatePath .\TestCert.cer
```

The check requires a valid Authenticode signature from Microsoft, rejects the
test certificate and compares the file version with `Versions/HAWK_SIGNED.VERSION`.
Test driver loading separately on the target system.

## 8. Test on a Clean Target System

The final test should run on a system that is not influenced by development settings:

- Secure Boot enabled.
- No `bcdedit /set testsigning on`.
- No local test certificate workaround.
- Optional: Memory Integrity / HVCI enabled if that matters for target systems.

The runtime path must work:

1. The consuming application or installer provides the Microsoft-signed `HAWK.sys`.
2. The extracted driver matches the embedded payload and the expected hash.
3. The kernel service is created or updated.
4. The service starts without signature errors.
5. The device handle can be opened.

Common failure sources:

- The CAB was not signed with a certificate registered with Partner Center.
- A locally test-signed `HAWK.sys` was packaged or distributed by mistake.
- The Microsoft-signed file from Partner Center was not used after download.
- The configured hash belongs to a different build variant.
- The target system has HVCI / Memory Integrity enabled and the driver does not meet the required constraints.

## Support HAWK development

Developing and maintaining a Windows kernel driver requires substantial time,
specialized test systems and hardware, build and validation infrastructure
and ongoing work to remain compatible with current Windows security
requirements. Official releases also depend on a costly EV code-signing
certificate that must be obtained and renewed for authenticated Partner Center
submissions and Microsoft Attestation Signing.

HAWK remains free, open source and donations are entirely voluntary. If
the driver is useful to you or your software depends on it, please consider
helping offset these recurring costs and supporting continued development,
testing and signed releases:

[![GitHub Sponsors](https://img.shields.io/badge/GitHub%20Sponsors-Sponsor-EA4AAA?logo=githubsponsors&logoColor=white)](https://github.com/sponsors/Blacktempel)
[![PayPal](https://img.shields.io/badge/PayPal-Donate-003087?logo=paypal&logoColor=white)](https://paypal.me/Blacktempel)

Every contribution helps keep HAWK maintained, tested and available as a
properly signed Windows driver.

## Relevant Microsoft Documentation

- Attestation Signing:
  <https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/code-signing-attestation>
- Driver Signing Options:
  <https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings>
- Code Signing Requirements:
  <https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/code-signing-reqs>
- Hardware Developer Program:
  <https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/hardware-program-register>
