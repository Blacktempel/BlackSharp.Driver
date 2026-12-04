# Signed Runtime Driver

Place the final Microsoft-signed runtime driver here with the exact name:

```text
HAWK.sys
```

When this file exists, `BlackSharp.Driver` embeds it instead of the locally built
`x64\<Configuration>\HAWK.sys`. When it does not exist, normal development builds
continue to build, compress and embed the local driver.

Official release builds should additionally set:

```text
/p:RequireSignedHawkDriver=true
```

This makes the build fail if the signed runtime driver is missing. The
property checks for the file; the release workflow separately verifies the
Microsoft signature and the version from `Versions/HAWK_SIGNED.VERSION`. Do not
place an unsigned or test-signed driver in this directory.

Update `HAWK_SIGNED.VERSION` together with this binary. Keep both unchanged
when reusing the same signed driver in a release.

The embedding target generates a hash of the uncompressed driver payload.
The hash is compiled into the managed assembly and checked against the
extracted driver at startup. This applies to both the signed driver
and the locally built fallback.
