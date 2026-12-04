# Attestation Signing (Driver)

This project now includes the base files for attestation signing:

- `HAWK.inf.in` (versioned package input; materialized as `HAWK.inf`)
- `HAWK.sys` (build output)
- `HAWK.pdb` (build output)
- `HAWK.cat` (generated)
- `Driver_Attestation.cab` (generated)

## Prerequisites

- WDK installed (required for `Inf2Cat.exe`)
- EV code signing certificate (to sign the CAB)
- Hardware Developer Program / Partner Center access

## 1) Build the driver

Example (`Release|x64`):

`msbuild HAWK\HAWK.vcxproj /t:Rebuild /p:"Configuration=Release;Platform=x64;EnableTestSigning=false"`

## 2) Create the package (`INF + CAT + CAB`)

`powershell -ExecutionPolicy Bypass -File HAWK\attestation-package.ps1 -Configuration Release -Platform x64`

Optional: sign immediately:

`powershell -ExecutionPolicy Bypass -File HAWK\attestation-package.ps1 -Configuration Release -Platform x64 -CertThumbprint <YOUR_EV_THUMBPRINT>`

Output location:

`HAWK\package\x64\Release\Driver_Attestation.cab`

## 3) Upload to Microsoft Attestation

- Upload the signed CAB in Hardware Dashboard
- Download the returned package from Microsoft
- Distribute the signed package returned by Microsoft with your final portable driver bundle
- Keep the Microsoft-signed `HAWK.sys`/`HAWK.cat` together and verify the extracted file before loading it


## Portable loader integrity check

The `BlackSharp.Driver` build automatically generates `ExpectedDriverHash` from
the exact `HAWK.sys` that it compresses and embeds. The runtime verifies the
extracted file against this value before loading the driver. No manually
maintained hash is required.

This internal integrity hash is independent of the SHA-256 settings required by
Microsoft for Authenticode and Attestation Signing.
