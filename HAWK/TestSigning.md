# HAWK Test Signing

The automated Windows build embeds a test-signed `HAWK.sys` in
`BlackSharp.Driver`. The repository contains only the public test certificate as
`TestCert.cer`. The matching private key and password are stored separately in
the following GitHub Actions repository secrets:

- `HAWK_TEST_CERTIFICATE_PFX_BASE64`
- `HAWK_TEST_CERTIFICATE_PASSWORD`

The workflow materializes the PFX below `RUNNER_TEMP`, uses it to sign the runtime
driver and deletes it before staging artifacts. The separate `Attestation`
directory in the driver artifact contains the unsigned driver package intended
for Microsoft Attestation Signing.

## Prepare a Test Computer

Run the following commands from an elevated command prompt, using the
certificate from the same build artifact as the binaries:

```cmd
certutil.exe -addstore Root HAWK-TestCertificate.cer
certutil.exe -addstore TrustedPublisher HAWK-TestCertificate.cer
bcdedit.exe /set testsigning on
```

Restart Windows after changing the boot configuration.

Secure Boot can prevent the `testsigning` option from being enabled. Use an
appropriately isolated development system and follow the operating system
guidance before changing Secure Boot or BitLocker settings.

To disable test mode after testing, run the following command from an elevated
command prompt and restart Windows:

```cmd
bcdedit.exe /set testsigning off
```

## Local Certificate Generation and Rotation

Run the solution-level helper from PowerShell and enter a non-empty PFX
password when prompted:

```powershell
.\CreateCertificate.ps1 -Force
```

The command replaces `TestCert.cer` and the ignored local `TestCert.pfx` with a
new ten-year test certificate. It also creates the ignored
`HAWK.TestSigning.local.props`, which supplies the local PFX path and password to
MSBuild. The temporary certificate is removed from the current user's personal
certificate store after export.

Only `TestCert.cer` may be committed. Never commit `TestCert.pfx` or
`HAWK.TestSigning.local.props`, even though it is only a test certificate.

For GitHub Actions, Base64-encode the complete new PFX and store the result as
`HAWK_TEST_CERTIFICATE_PFX_BASE64`. Store the same PFX password as
`HAWK_TEST_CERTIFICATE_PASSWORD`. Update both secrets together before running
the workflow. The public `TestCert.cer` and both repository secrets must always
refer to the same certificate generation.
