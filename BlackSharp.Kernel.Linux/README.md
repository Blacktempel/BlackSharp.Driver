# BlackSharp Linux kernel modules

This directory contains the two narrow Linux kernel components used by
BlackSharp when normal hwmon and I2C interfaces cannot expose the
required data:

- `blacksharp_hw.ko` provides the versioned `/dev/blacksharp-hw` ABI for
  Super I/O detection/register reads, ACPI EC transactions and allowlisted EC
  MMIO/PCI/indexed-I/O reads.
- `blacksharp_i801.ko` registers a virtual I2C adapter in front of an existing
  `i2c_i801` adapter. Ordinary transactions are forwarded unchanged. Only the
  DDR5 SPD page-select `PROC_CALL` in READ direction is handled directly.

The modules do not replace `i2c_i801.ko`. This is intentional: using the
distribution's original driver for every normal transfer avoids copying and
maintaining the full Intel driver and preserves fixes supplied with the running
kernel.

## Security model

`/dev/blacksharp-hw` is created as `0600` and every ioctl additionally checks
`CAP_SYS_RAWIO`. Configuration-space writes are never exposed. Runtime Super
I/O and ACPI EC writes are enabled by the module and installed configuration
(`allow_writes=1`). This is because sensor initialization and fan control require
them. Read-only diagnostics can disable runtime writes explicitly with
`allow_writes=0`. Detection may enable the already decoded hardware-monitor
logical device or clear the documented Nuvoton I/O-space lock for exact known
chip IDs; this can be disabled with `initialize_hardware=0`.

The I801 exception accepts only all of the following at the same time:

- Intel `i2c_i801` parent adapter;
- SMBus `PROC_CALL` with READ direction;
- SPD address `0x50` through `0x57`;
- command `0x0B`;
- two-byte payload whose high byte is zero and whose page is `0x00` through
  `0x07`.

Any other READ-direction process call is rejected with `EACCES`; ordinary
I2C/SMBus transfers are forwarded to the parent adapter. Direct access is made
while holding the original adapter's root bus lock and while its PCI device is
runtime-resumed.

## Supported low-level paths

The Super I/O detector ports the relevant HAWK probing rules for National,
SMSC, Nuvoton/Winbond, ITE, Fintek, VIA-compatible, ASUS-compatible and Aspeed
chips. It supports conventional indexed runtime I/O, banked Nuvoton I/O,
NCT6686/NCT6687/NCT5887 eSIO paging and the direct SMSC layouts. ACPI EC register
and command operations use the synchronized kernel functions `ec_read`,
`ec_write` and `ec_transaction`; raw polling of ports `0x62/0x66` is not used.
The OEM command IOCTL permits fan writes only when the firmware-reported
baseboard matches a supported Compal profile. Each profile restricts the
command and its one-byte payload. A write-capable handle and the
`allow_writes` setting are required.

The EC MMIO read ioctl uses allowlists for these registers:

- Intel EC mailbox fan/pump/DDR offsets;
- Intel firmware temperature/fan/voltage byte ranges;
- AMD EC fan/pump/DDR/M.2 offsets;
- ITE H2RAM fan/pump offsets;
- Intel CS1/GIR1 water-leak indexed byte.

Arbitrary physical addresses, PCI devices, widths and offsets are rejected.

## Prerequisites

The package names below apply to Ubuntu and Debian. Equivalent development
packages are required on other distributions.

```bash
sudo apt update
sudo apt install --yes build-essential dkms kmod linux-headers-$(uname -r)
```

The installed headers must exactly match the running kernel:

```bash
uname -r
test -e /lib/modules/$(uname -r)/build/Makefile
```

Secure Boot normally rejects an unsigned DKMS module. The distribution's
DKMS/MOK enrollment workflow must be completed before loading the modules. The
state can be confirmed with `mokutil --sb-state` after enrollment and reboot.

## DKMS installation

The installation command is executed from the repository root:

```bash
cd BlackSharp.Kernel.Linux
sudo sh scripts/install.sh
```

The installer reads its package version from the source bundle's `VERSION`
file or, in a repository checkout, `Versions/DKMS.VERSION`. It performs the
kernel-module installation:

1. copies this source tree to `/usr/src/blacksharp-hardware-*`;
2. runs `dkms add`, `dkms build` and `dkms install`;
3. writes the load order to
   `/etc/modules-load.d/blacksharp-hardware.conf`;
4. writes the operational module defaults, including runtime writes required
   for sensor initialization and fan control, to
   `/etc/modprobe.d/blacksharp-hardware.conf`;
5. loads `i2c-dev`, `i2c-i801`, `blacksharp_i801` and `blacksharp_hw`.

Re-running the installer recognizes an already active current version. During
an update it builds and installs the new version before unloading the active
modules. It then loads and verifies the new module versions and only afterwards
removes every older DKMS registration and `/usr/src/blacksharp-hardware-*`
source copy. A build failure therefore leaves the previously loaded version in
place.

## Manual pre-installation build

This build detects compiler and API errors against the current kernel:

```bash
cd BlackSharp.Kernel.Linux
make clean
make -j"$(nproc)"
modinfo ./blacksharp_hw.ko
modinfo ./blacksharp_i801.ko
```

Expected results are two `.ko` files and no compiler warnings.

The diagnostic userspace programs are built separately:

```bash
make user-tools
```

## Native bridge and application build

The managed `BlackSharp.Driver` embeds `libBlackSharp.NativeHardware.so`. The
bridge translates mainboard and EC control requests to `/dev/blacksharp-hw`.
For an I801 controller with a virtual BlackSharp adapter, the bridge exposes
the virtual adapter instead of the original adapter at the same PCI address.

Building the bridge requires CMake 3.16 or later, a C++17 compiler and
`linux/i2c-dev.h` (from `linux-libc-dev` on Ubuntu/Debian).

The native bridge validation commands are:

```bash
cmake -S BlackSharp.Native.Linux \
      -B BlackSharp.Native.Linux/build \
      -DCMAKE_BUILD_TYPE=Debug \
      -DBUILD_TESTING=ON
cmake --build BlackSharp.Native.Linux/build --parallel
ctest --test-dir BlackSharp.Native.Linux/build --output-on-failure
```

The service or application is then rebuilt normally. The MSBuild target in
`BlackSharp.Driver.csproj` builds, compresses and embeds the Linux native
library when the build runs on Linux.

## Post-load baseline test

The baseline test is:

```bash
cd BlackSharp.Kernel.Linux
sudo sh scripts/test.sh
```

The command builds the ABI diagnostic, prints loaded modules and virtual
adapters, triggers detection and prints each kernel descriptor. It does not
perform user-controlled runtime writes or the SPD page-selection process call;
the documented fixed detection-time initialization remains active unless the
module was loaded with `initialize_hardware=0`.

The kernel log and installed state provide the remaining baseline checks:

```bash
sudo dmesg --level=err,warn,info | grep -E 'blacksharp|i801'
ls -l /dev/blacksharp-hw /dev/i2c-*
dkms status blacksharp-hardware/*
```

A typical adapter list contains both entries, for example:

```text
i2c-0  SMBus I801 adapter at efa0
i2c-10 BlackSharp I801 adapter
```

The duplicate is expected at kernel level. The BlackSharp native bridge hides
the original entry for the same PCI controller and uses `i2c-10`.

## Explicit I801 `PROC_CALL READ` test

This test is restricted to a machine with DDR5 SPD devices and is performed
only after the baseline tests pass. The virtual bus is located with:

```bash
grep -H '^BlackSharp I801 adapter' /sys/class/i2c-dev/i2c-*/name
```

The returned bus number replaces `10` in the example below, which selects page
zero on SPD address `0x50`:

```bash
sudo ./BlackSharp.Kernel.Linux/build/blacksharp-i801-test \
    --adapter 10 --address 0x50 --page 0 --execute
```

The tool refuses a non-BlackSharp adapter, any address outside `0x50..0x57`, a
page above `0x07` or execution without the explicit `--execute` switch. After
a nonzero-page test it selects page zero again. Test one populated SPD address
first. `ENXIO` means the address did not acknowledge;
`EACCES` means the request did not match the kernel allowlist; `EBUSY` means the
controller or its I/O region was active elsewhere; `ETIMEDOUT` means the host
transaction did not finish within 200 ms.

## Super I/O and EC tests

The diagnostic output should list the actual Super I/O and one ACPI EC. A
descriptor with `RuntimeBaseInvalid` means detection was valid but the
firmware did not configure a usable hardware-monitor range.

If register reads return `EBUSY`, existing ownership by a kernel hwmon driver
can be checked with:

```bash
grep -R . /sys/class/hwmon/hwmon*/name
sudo cat /proc/ioports | grep -Ei 'nct|w836|it87|fintek|smsc|super.?io'
```

The existing hwmon provider takes precedence when it already owns the range.
Two independent register drivers must never access the same indexed port
concurrently. A busy configuration port must be attributed to its owner before
any driver is unbound.

The following commands perform a read-only test:

```bash
sudo modprobe -r blacksharp_hw
sudo modprobe blacksharp_hw allow_writes=0 initialize_hardware=0
sudo ./BlackSharp.Kernel.Linux/build/blacksharp-hw-test
```

Runtime writes remain disabled for that read-only diagnostic. Sensor
initialization and fan-control tests require the installed operational settings;
configuration-space writes remain forbidden:

```bash
sudo modprobe -r blacksharp_hw
sudo modprobe blacksharp_hw allow_writes=1 initialize_hardware=1
```

The installed operational module parameters must be restored immediately after
the read-only diagnostic.

## Troubleshooting

### Modules fail to load

```bash
sudo modprobe blacksharp_hw
sudo modprobe blacksharp_i801
sudo dmesg | tail -n 100
```

- `Key was rejected by service`: Secure-Boot signing/MOK issue.
- `Unknown symbol ec_*`: the kernel was built without the required exported
  ACPI EC interface; check `CONFIG_ACPI_EC` and the exact kernel headers.
- no virtual adapter on an Intel I801 system: load `i2c-i801` first, then reload
  `blacksharp_i801`, or pass the known original bus as `parent_bus=N`.
- `/dev/blacksharp-hw` returns `EPERM`: the service requires root privileges or
  `CAP_SYS_RAWIO`; file permissions alone are intentionally insufficient.
- Super I/O controls are present but sensors are missing: verify that
  `/sys/module/blacksharp_hw/parameters/allow_writes` reports `Y`. Re-run the
  installer if runtime writes are disabled.

### Kernel updates

DKMS rebuilds automatically during a kernel update. The installed state should
be verified before a using application starts on the new kernel:

```bash
dkms status blacksharp-hardware/*
modinfo -F vermagic blacksharp_hw
uname -r
```

The `vermagic` kernel release must match the running kernel. A mismatch is
repaired with:

```bash
sudo dkms autoinstall -k "$(uname -r)"
```

### Complete removal

```bash
cd BlackSharp.Kernel.Linux
sudo sh scripts/uninstall.sh
```

This unloads the two BlackSharp modules, removes all registered
`blacksharp-hardware` DKMS versions and their configuration files. Then it deletes
the validated `/usr/src/blacksharp-hardware-*` source directories. It leaves
the distribution's `i2c_i801` driver loaded.

## Validation criteria

The implementation is ready for a target machine when all of these are true:

1. both modules compile without warnings against the running kernel headers;
2. `dkms status` reports `installed` for the running kernel;
3. `scripts/test.sh` reports enabled runtime writes, ABI 1 and a stable chip
   count;
4. on systems with an I801 parent adapter, a virtual BlackSharp I801 adapter
   exists and the original remains loaded;
5. where that adapter has DDR5 SPD devices, the explicit page-zero process-call
   test succeeds on a populated SPD address;
6. Super I/O/EC reads are stable over repeated refreshes and `dmesg` contains
   no timeout, bus, lockup or resource-conflict messages.

## License

The kernel-module sources and shared headers are dual-licensed under
[MPL-2.0](../LICENSE) or [GPL-2.0-only](LICENSE.GPL-2.0), as marked in their
SPDX headers.

The userspace diagnostic source files use [MPL-2.0](../LICENSE).
