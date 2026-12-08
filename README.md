<h1 align="center">BlackSharp.Driver</h1>

<p align="center">
    <img src="Assets/BlackSharpDriverLogoFull.png" width="192" height="192" alt="BlackSharp.Driver logo"/>
</p>

[![Windows](https://img.shields.io/badge/Windows-x64-0078D4?logo=windows)](#platform-support)
[![Linux](https://img.shields.io/badge/Linux-x64-FCC624?logo=linux&logoColor=black)](#platform-support)
[![Build](https://img.shields.io/github/actions/workflow/status/Blacktempel/BlackSharp.Driver/build.yml?branch=master&label=Build&logo=githubactions&logoColor=white)](https://github.com/Blacktempel/BlackSharp.Driver/actions/workflows/build.yml)
[![NuGet](https://img.shields.io/nuget/v/BlackSharp.Driver?label=NuGet&color=AD1800&logo=nuget&logoColor=white)](https://www.nuget.org/packages/BlackSharp.Driver/)
[![NuGet downloads](https://img.shields.io/nuget/dt/BlackSharp.Driver?label=Downloads&color=AD1800&logo=nuget&logoColor=white)](https://www.nuget.org/packages/BlackSharp.Driver/)
[![.NET Framework](https://img.shields.io/badge/Framework-4.7.2%20%7C%204.8.1-512BD4?logo=dotnet&logoColor=white&labelColor=555555)](#supported-net-versions)
[![.NET](https://img.shields.io/badge/8%20%7C%209%20%7C%2010%20%7C%2011-912BD4?logo=dotnet&logoColor=white&labelColor=555555)](#supported-net-versions)
[![GitHub Sponsors](https://img.shields.io/badge/GitHub%20Sponsors-Sponsor-EA4AAA?logo=githubsponsors&logoColor=white)](https://github.com/sponsors/Blacktempel)
[![PayPal](https://img.shields.io/badge/PayPal-Donate-003087?logo=paypal&logoColor=white)](https://paypal.me/Blacktempel)
[![License](https://img.shields.io/badge/License-MPL--2.0-FF7518)](LICENSE)
[![Latest release](https://img.shields.io/github/v/release/Blacktempel/BlackSharp.Driver?display_name=tag&label=Release&color=007EC6&logo=github&logoColor=white)](https://github.com/Blacktempel/BlackSharp.Driver/releases/latest)

**One managed hardware-access API. Native performance on Windows and Linux.**

BlackSharp.Driver provides a reusable, cross-platform foundation for
applications and libraries that need low-level hardware access. Its managed API
offers controlled access to processor registers, PCI
configuration space, physical memory, I/O ports, SMBus, embedded controllers,
mainboard monitoring chips and other platform-specific hardware interfaces.

On Windows, calls are handled by the purpose-built **HAWK kernel driver**. On
Linux, the same managed API is backed by a native bridge, standard kernel
interfaces and optional DKMS modules. Applications can share their
hardware logic across both operating systems.

## Key capabilities

- **A consistent cross-platform API** for Windows and Linux hardware access
- **Deep CPU access**, including CPUID, MSRs, Intel mailboxes and sideband
  interfaces, AMD SMN, SMU, PMT and FCH operations
- **Mainboard access** through PCI configuration space, physical memory, I/O
  ports, SMBus/I2C, Super I/O and embedded-controller interfaces
- **Read-only IPMI monitoring** through firmware-described KCS registers on
  Windows and the operating system's IPMI character devices on Linux
- **Specialized GPU paths** for supported NVIDIA and AMD telemetry operations
- **Additional Windows paths** for ACPI thermal-zone, supported network
  adapter temperatures and ATA SMART fallback
- **Deployment-ready native components** embedded directly into the managed
  assembly, with extraction, integrity validation and lifecycle management
- **Production-oriented behavior** with synchronized access, non-throwing
  `Try*` APIs, detailed Windows startup diagnostics and configurable cleanup

## Platform support

| Platform | Native backend | Integration |
| --- | --- | --- |
| [![Windows](https://img.shields.io/badge/Windows-x64-0078D4?logo=windows)](#platform-support) | HAWK kernel driver | The embedded driver is extracted, hash validated, registered as an on-demand service and opened by the managed API. |
| [![Linux](https://img.shields.io/badge/Linux-x64-FCC624?logo=linux&logoColor=black)](#platform-support) | Native C++ bridge and optional DKMS modules | Uses standard Linux hardware interfaces. The embedded `blacksharp-hardware` DKMS package adds Super I/O, EC access and an I801 DDR5 SPD operation. |

## Supported .NET versions

| Target | Support |
| --- | --- |
| .NET Framework 4.7.2 | ✅ |
| .NET Framework 4.8.1 | ✅ |
| .NET Standard 2.0 | ✅ |
| .NET 8 | ✅ |
| .NET 9 | ✅ |
| .NET 10 | ✅ |
| .NET 11 | ✅ |

Low-level hardware access requires the permissions expected by the operating
system. Windows applications normally need administrator privileges to manage
the HAWK service. Linux access may require root privileges or `CAP_SYS_RAWIO`,
depending on the requested operation.

### Windows

HAWK exposes a versioned IOCTL interface for hardware monitoring and control.
`DriverDevice.TryOpen()` extracts the driver, verifies that it matches the
embedded payload, installs and starts the service, then initializes the device
handle. Disposal can stop the service, remove it and delete the extracted
driver; each cleanup step is configurable through `DriverOptions`.

Production distributions should use a properly signed HAWK binary. See
[`HAWK/TestSigning.md`](HAWK/TestSigning.md) for development and
[`HAWK/AttestationSigning.md`](HAWK/AttestationSigning.md) for Microsoft
attestation-signing preparation.

### Linux

The managed assembly contains `libBlackSharp.NativeHardware.so` and loads it at
runtime. For operations that cannot be implemented safely through regular Linux
interfaces, the assembly also carries a versioned DKMS source bundle with two
narrowly scoped modules:

- `blacksharp_hw` provides guarded Super I/O and ACPI embedded-controller access.
- `blacksharp_i801` provides a virtual adapter over the kernel's `i2c_i801`
  adapter for allowlisted DDR5 SPD page selection via SMBus `PROC_CALL READ`.

[`LinuxDkmsDriverInstaller`](BlackSharp.Driver/Services/Linux/LinuxDkmsDriverInstaller.cs)
can install and activate the embedded package. Installation runs in the
calling process's privilege context; the application or service host is
responsible for arranging root access. Automated installation supports Ubuntu,
Debian and derivatives identified through `/etc/os-release`. The installer
reports missing packages and uses `unzip` to extract the embedded bundle into a
private directory.

See [`BlackSharp.Kernel.Linux/README.md`](BlackSharp.Kernel.Linux/README.md) for
the security model, prerequisites, Secure Boot notes and manual diagnostics.

## Quick start

Reference `BlackSharp.Driver`, open the platform backend and use the same device
facade on Windows and Linux:

```csharp
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop.Structures;

if (!DriverDevice.TryOpen(out var driver, out var openFailure))
{
    Console.Error.WriteLine(openFailure?.ToString() ?? DriverDevice.LastOpenDiagnostic.ToString());
    return;
}

using (driver)
{
    var processor = new CPULogicalProcessorTarget(group: 0, number: 0);

    if (driver.TryExecuteCPUID(processor, leaf: 0, subleaf: 0, out var cpuid, out var failure))
    {
        Console.WriteLine($"Maximum CPUID leaf: 0x{cpuid.Eax:X8}");
    }
    else
    {
        Console.Error.WriteLine(failure);
    }
}
```

`DriverDevice` also exposes typed operations for MSRs, PCI, SMBus, mainboard
chips, embedded controllers and supported vendor-specific CPU/GPU interfaces.

`Try*` methods report unsuccessful requests through `DriverIoctlFailure`,
which includes the control code and native error.

`TryOpen` can also throw for extraction, validation or Windows service errors.

On Linux, use `TryGetVersion` to check the native bridge: obtaining a
`DriverDevice` alone does not confirm that the bridge loaded.

### Linux DKMS setup

On supported Ubuntu and Debian systems, applications can ensure that the
embedded DKMS package is installed and active before opening the backend:

```csharp
using BlackSharp.Driver.Services.Linux;

var installation = await LinuxDkmsDriverInstaller.EnsureInstalledAsync();

if (!installation.IsSuccess)
{
    Console.Error.WriteLine(installation.Error);

    if (installation.MissingPackages.Count != 0)
    {
        Console.Error.WriteLine("Missing packages: " + string.Join(", ", installation.MissingPackages));
    }

    return;
}
```

The result reports its state, missing prerequisites, errors and installer
output. `AlreadyInstalled` means that the requested version is already active
and no installation was needed. If installation is required and the process
lacks root privileges, the result is `RequiresRoot`. Run the installer from a
privileged process to make changes.

To remove all BlackSharp DKMS module versions and their startup configuration:

```csharp
var uninstallation = await LinuxDkmsDriverInstaller.UninstallAsync();

if (!uninstallation.IsSuccess)
{
    Console.Error.WriteLine(uninstallation.Error);
}
```

Removal requires a process with root privileges and reports `RequiresRoot`
when those privileges are missing.

## Repository layout

| Path | Purpose |
| --- | --- |
| [`BlackSharp.Driver`](BlackSharp.Driver/) | Managed public API, platform selection and embedded native resources |
| [`HAWK`](HAWK/) | Windows kernel driver and signing documentation |
| [`BlackSharp.Native.Linux`](BlackSharp.Native.Linux/) | Linux native bridge and validation tests |
| [`BlackSharp.Kernel.Linux`](BlackSharp.Kernel.Linux/) | Optional Linux kernel modules, DKMS scripts and diagnostics |
| [`Shared`](Shared/) | Shared code between Windows and Linux native backends |
| [`Tools`](Tools/) | Driver-integrity generation and package-verification tools |
| [`UnitTests`](UnitTests/) | Managed unit tests |
| [`Versions`](Versions/) | Authoritative component version files |

## Versioning

Component build versions and the expected signed HAWK version are declared under
`Versions`:

- [`DRIVER.VERSION`](Versions/DRIVER.VERSION) controls the managed assembly, NuGet package, Git tag and
  GitHub release.
- [`HAWK.VERSION`](Versions/HAWK.VERSION) controls the file version when building HAWK from source.
- [`HAWK_SIGNED.VERSION`](Versions/HAWK_SIGNED.VERSION) specifies the expected version of the Microsoft-signed HAWK bundled in the release.
- [`LINUX_NATIVE.VERSION`](Versions/LINUX_NATIVE.VERSION) controls the Linux native bridge version.
- [`DKMS.VERSION`](Versions/DKMS.VERSION) controls both Linux kernel modules and the DKMS package version.

Compatibility with older driver versions is not guaranteed. Deploy the
managed assembly and its Windows or Linux native driver components from the
same release.

## Build

### Windows

Building HAWK requires Windows x64, Visual Studio with the C++ workload and the
SDK and WDK packages listed in `packages.config`.
Running managed tests also requires the runtime for each target tested.

### Linux

Linux native builds require CMake 3.16 or later, a `C++17` compiler,
`linux/i2c-dev.h` (provided by `linux-libc-dev` on Ubuntu/Debian).
Visual Studio Code with the C++ and .NET extensions is recommended.

The Linux build compiles and embeds the native bridge. The managed project also
packages the versioned DKMS sources as `BlackSharp.Kernel.Linux.zip` using the
.NET compression APIs.

## Troubleshooting and support

Low-level hardware access can fail because of operating-system permissions,
driver or module state, code signing, Secure Boot, firmware policy or another
driver already owning the requested hardware interface.

### Windows

Confirm that the application has the privileges required to install and start
HAWK. Ensure that the distributed driver is signed appropriately for the target
system. If `DriverDevice.TryOpen()` returns false or throws, inspect the
reported error plus `DriverDevice.LastOpenDiagnostic`. This records details
from the most recent Windows driver open attempt.

### Linux

Inspect the `LinuxDkmsInstallationResult`, especially `State`,
`MissingPackages`, `Error` and `Output`. Kernel headers, DKMS state, Secure Boot
and access permissions are common causes. The
[Linux driver troubleshooting guide](BlackSharp.Kernel.Linux/README.md#troubleshooting)
covers these topics in more detail.

### Reporting a problem

When opening a GitHub issue, include the BlackSharp.Driver release, operating
system and kernel version, architecture, .NET version, relevant hardware, the
attempted operation and the complete exception or native error. Add the
diagnostics described above when available, but remove secrets and other
sensitive information before posting.

### Security

Suspected security vulnerabilities must not be reported publicly; follow the
[security policy](SECURITY.md) instead.

## Contributing

Everyone is welcome and encouraged to contribute. Bug reports, documentation
improvements, tests, bug fixes and support for additional hardware or platform
capabilities are all valuable. Keep changes focused and follow the existing
architecture, naming conventions, formatting and code style. Where applicable,
include or update tests and documentation. Describe the affected operating
systems, hardware and validation performed in the pull request.

### AI-assisted contributions

Transparency about the use of artificial intelligence is required. Changes
created entirely by AI must be clearly marked as **AI-generated** in the pull
request description. Changes to which an AI tool contributed must likewise be
marked as **AI-assisted**, even when they were subsequently reviewed or edited
by the contributor. The disclosure should identify the affected parts of the
change. Contributors remain responsible for understanding, reviewing and
testing their submissions, as well as for their correctness, security and
license compliance.

_AI tools have supported the development of this project. This includes visual
assets, documentation and unit testing._

## Support the project

Developing and maintaining open source projects requires a substantial ongoing
investment in engineering time, test hardware and infrastructure, as well as
the costly EV code-signing certificate used for trusted Windows driver
releases. The project remains free and open source, and donations are always
entirely voluntary. If this project saves you time or forms part of your
own software, please consider supporting its continued development through
one of these channels:

[![GitHub Sponsors](https://img.shields.io/badge/GitHub%20Sponsors-Sponsor-EA4AAA?logo=githubsponsors&logoColor=white)](https://github.com/sponsors/Blacktempel)
[![PayPal](https://img.shields.io/badge/PayPal-Donate-003087?logo=paypal&logoColor=white)](https://paypal.me/Blacktempel)

Every contribution helps keep the driver maintained, tested and available
across Windows and Linux.

## License

HAWK and BlackSharp.Driver are licensed under the
[Mozilla Public License 2.0](LICENSE).

The Linux kernel-module sources with dual-license headers are also available under
[GPL-2.0-only](BlackSharp.Kernel.Linux/LICENSE.GPL-2.0).
