# Security Policy

## Supported versions

Security reports are assessed against the latest published release of
BlackSharp.Driver. Security fixes, when provided, target that release. Older
releases are not supported, and compatibility between current managed
components and older native driver versions is not guaranteed.

Deploy the managed assembly, the HAWK Windows driver, the Linux native bridge
and the Linux DKMS modules from the same release.

| Version | Security support |
| --- | --- |
| Latest published release | ✅ Supported |
| Older releases | ❌ Not supported |

## Reporting a vulnerability

Do **not** report suspected security vulnerabilities through a public GitHub
issue, discussion or another public support channel. If you already have a
fix, follow [Submitting a fix](#submitting-a-fix) below. Otherwise, use the
private reporting channel.

Use GitHub's private vulnerability reporting form:

[Report a vulnerability privately](https://github.com/Blacktempel/BlackSharp.Driver/security/advisories/new)

## Submitting a fix

If you already have a fix for the vulnerability, you are welcome to open a
pull request immediately.

A security fix must be tested thoroughly before submission.

Do not include secrets, private data or exploit code in a pull request.

If publishing the pull request would reveal a previously
private and readily exploitable vulnerability before users can update, submit
the report and patch through the private channel first so that disclosure and
release can be coordinated safely.

All regular [contribution requirements](README.md#contributing) continue to
apply.

## What to include

Provide enough information to reproduce and assess the issue safely:

- the affected BlackSharp.Driver release or commit;
- the operating system, kernel version, architecture and .NET version (where applicable);
- the affected hardware and driver component;
- a description of the vulnerability and its potential impact;
- minimal reproduction steps or a proof of concept;
- relevant diagnostics, logs or exception details after removing secrets and
  other sensitive information;
- any known mitigations or workarounds;
- whether the vulnerability has been disclosed to anyone else.

## Handling and disclosure

Reports are reviewed on a best-effort basis. The maintainer may request further
information, confirm the affected components and coordinate a fix or mitigation
with the reporter. No fixed response or resolution time is guaranteed.

Please allow a reasonable amount of time for investigation and remediation.
Do not publish vulnerability details before a fix or mitigation is available
unless a disclosure timeline has been agreed with the maintainer. Reporter
credit can be included in a release note or advisory when requested and
appropriate.

## Non-security issues

Crashes, unsupported hardware, installation problems and ordinary defects that
do not have a security impact should be reported through the public
[GitHub issue tracker](https://github.com/Blacktempel/BlackSharp.Driver/issues).
