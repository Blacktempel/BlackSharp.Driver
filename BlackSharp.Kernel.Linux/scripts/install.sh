#!/bin/sh
set -eu

PACKAGE_NAME="blacksharp-hardware"
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SOURCE_DIR=$(dirname -- "$SCRIPT_DIR")
VERSION_FILE="$SOURCE_DIR/VERSION"

if [ ! -f "$VERSION_FILE" ]; then
    VERSION_FILE="$SOURCE_DIR/../Versions/DKMS.VERSION"
fi

if [ ! -f "$VERSION_FILE" ]; then
    echo "Missing DKMS VERSION file." >&2
    exit 1
fi

PACKAGE_VERSION=$(tr -d '\r\n' < "$VERSION_FILE")

case "$PACKAGE_VERSION" in
    ''|*[!0-9.]*|.*|*.|*..*)
        echo "Invalid DKMS version: $PACKAGE_VERSION" >&2
        exit 1
        ;;
esac

if [ "$(printf '%s' "$PACKAGE_VERSION" | awk -F. '{ print NF }')" -ne 3 ]; then
    echo "Invalid DKMS version: $PACKAGE_VERSION" >&2
    exit 1
fi

TARGET_DIR="/usr/src/${PACKAGE_NAME}-${PACKAGE_VERSION}"
KERNEL_RELEASE=$(uname -r)
KERNEL_BUILD_DIR="/lib/modules/${KERNEL_RELEASE}/build"

if [ "$(id -u)" -ne 0 ]; then
    echo "Run this installer as root (for example through pkexec or sudo)." >&2
    exit 1
fi

for command in awk cat chmod chown cp depmod dkms find grep install make mktemp modprobe mv rm sed tr uname; do
    if ! command -v "$command" >/dev/null 2>&1; then
        echo "Missing command: $command" >&2
        exit 1
    fi
done

if [ ! -f "$KERNEL_BUILD_DIR/Makefile" ]; then
    echo "Missing kernel headers for ${KERNEL_RELEASE}: ${KERNEL_BUILD_DIR}" >&2
    echo "Install linux-headers-${KERNEL_RELEASE} before retrying." >&2
    exit 1
fi

if [ "$SOURCE_DIR" = "$TARGET_DIR" ]; then
    echo "Run this installer from an extracted source bundle, not from $TARGET_DIR." >&2
    exit 1
fi

for source_file in Makefile Kbuild dkms.conf.in; do
    if [ ! -f "$SOURCE_DIR/$source_file" ]; then
        echo "Missing kernel module source file: $SOURCE_DIR/$source_file" >&2
        exit 1
    fi
done

# DKMS can execute package configuration during a status query. Reject every
# unsafe existing source tree before replacing sources or invoking DKMS.
if [ -L /usr/src ] || [ ! -d /usr/src ] \
    || [ "$(find /usr/src -maxdepth 0 \( ! -user root -o -perm /022 \) -print || printf '%s' 'metadata-unavailable')" ]; then
    echo "The DKMS source parent must be a protected root-owned directory: /usr/src" >&2
    exit 1
fi

for source_directory in "/usr/src/${PACKAGE_NAME}-"*; do
    if [ ! -e "$source_directory" ] && [ ! -L "$source_directory" ]; then
        continue
    fi

    if [ -L "$source_directory" ] || [ ! -d "$source_directory" ] \
        || [ "$(find -P "$source_directory" \( ! -type d -a ! -type f -o ! -user root -o ! -group root -o -perm /022 \) -print -quit || printf '%s' 'metadata-unavailable')" ]; then
        echo "Unsafe DKMS source tree: $source_directory. Remove unsafe sources explicitly before retrying." >&2
        exit 1
    fi
done

STAGING_DIR=$(mktemp -d "/usr/src/.${PACKAGE_NAME}-${PACKAGE_VERSION}.XXXXXX")

# Removes only the private snapshot reserved by this invocation when installation exits early.
cleanup_staging()
{
    if [ -n "$STAGING_DIR" ]; then
        rm -rf -- "$STAGING_DIR"
    fi
}

trap cleanup_staging EXIT HUP INT TERM

# Never preserve source ownership, modes, ACLs or links into a user-writable tree.
# Copy links as links into the private snapshot first, then reject them without
# following them. This also catches links substituted during the source copy.
cp -P --no-preserve=ownership,mode -- \
    "$SOURCE_DIR/Makefile" "$SOURCE_DIR/Kbuild" "$SOURCE_DIR/dkms.conf.in" "$STAGING_DIR/"
cp -R -P --no-preserve=ownership,mode -- "$SOURCE_DIR/src" "$SOURCE_DIR/include" "$STAGING_DIR/"
if [ "$VERSION_FILE" = "$SOURCE_DIR/../Versions/DKMS.VERSION" ]; then
    cp -P --no-preserve=ownership,mode -- \
        "$SOURCE_DIR/../Shared/include/blacksharp_ec_command_policy.h" \
        "$SOURCE_DIR/../Shared/include/ite8883_bridge.h" \
        "$SOURCE_DIR/../Shared/include/lenovo_legion_ec_packet.h" \
        "$SOURCE_DIR/../Shared/include/lenovo_legion_ec_impl.h" \
        "$SOURCE_DIR/../Shared/include/lenovo_legion_ec_identity.h" \
        "$SOURCE_DIR/../Shared/include/string_utilities.h" "$STAGING_DIR/include/"
fi
for optional_directory in scripts tools LICENSES; do
    if [ -e "$SOURCE_DIR/$optional_directory" ] || [ -L "$SOURCE_DIR/$optional_directory" ]; then
        cp -R -P --no-preserve=ownership,mode -- "$SOURCE_DIR/$optional_directory" "$STAGING_DIR/"
    fi
done
for optional_file in LICENSE.GPL-2.0 README.md; do
    if [ -e "$SOURCE_DIR/$optional_file" ] || [ -L "$SOURCE_DIR/$optional_file" ]; then
        cp -P --no-preserve=ownership,mode -- "$SOURCE_DIR/$optional_file" "$STAGING_DIR/"
    fi
done

if [ "$(find "$STAGING_DIR" ! -type d ! -type f -print -quit || printf '%s' 'metadata-unavailable')" ]; then
    echo "The DKMS source snapshot contains a symbolic link or special file." >&2
    exit 1
fi

printf '%s\n' "$PACKAGE_VERSION" > "$STAGING_DIR/VERSION"
sed "s/@DKMS_VERSION@/$PACKAGE_VERSION/g" \
    "$STAGING_DIR/dkms.conf.in" > "$STAGING_DIR/dkms.conf"

# Secure the new source snapshot while its parent is still private: later
# automatic kernel rebuilds execute these files with root privileges.
chown -R root:root -- "$STAGING_DIR"
find "$STAGING_DIR" -type f -exec chmod 0644 {} +
find "$STAGING_DIR" -type d -exec chmod 0755 {} +

if [ "$(find "$STAGING_DIR" \( ! -user root -o ! -group root -o -perm /022 \) -print -quit || printf '%s' 'metadata-unavailable')" ]; then
    echo "Could not secure the DKMS source snapshot." >&2
    exit 1
fi

# Publish only the current source snapshot after all existing trees passed
# validation. TARGET_DIR contains the fixed package name and a numeric version.
rm -rf -- "$TARGET_DIR"
mv -- "$STAGING_DIR" "$TARGET_DIR"
STAGING_DIR=

# Reports whether DKMS has installed the requested package for the running kernel.
is_current_installed()
{
    dkms status -m "$PACKAGE_NAME" -v "$PACKAGE_VERSION" -k "$KERNEL_RELEASE" 2>/dev/null \
        | grep -Fq ': installed'
}

if ! is_current_installed; then
    if dkms status -m "$PACKAGE_NAME" -v "$PACKAGE_VERSION" 2>/dev/null \
        | grep -Fq "${PACKAGE_NAME}/${PACKAGE_VERSION}"; then
        echo "Removing incomplete DKMS package ${PACKAGE_NAME}/${PACKAGE_VERSION}."
        dkms remove -m "$PACKAGE_NAME" -v "$PACKAGE_VERSION" --all
    fi

    dkms add -m "$PACKAGE_NAME" -v "$PACKAGE_VERSION"
    dkms build -m "$PACKAGE_NAME" -v "$PACKAGE_VERSION" -k "$KERNEL_RELEASE"
    dkms install -m "$PACKAGE_NAME" -v "$PACKAGE_VERSION" -k "$KERNEL_RELEASE"
fi

printf '%s\n' i2c_dev i2c_i801 blacksharp_i801 blacksharp_hw \
    > /etc/modules-load.d/blacksharp-hardware.conf
printf '%s\n' 'options blacksharp_hw allow_writes=1 initialize_hardware=1' \
    > /etc/modprobe.d/blacksharp-hardware.conf

# Keep the old, loaded modules in place until the new package has built and
# installed successfully. Only this short swap requires taking the driver down.
if [ -d /sys/module/blacksharp_hw ]; then
    if ! modprobe -r blacksharp_hw; then
        echo "blacksharp_hw is in use. Stop applications using the driver and retry." >&2
        exit 1
    fi
fi

if [ -d /sys/module/blacksharp_i801 ]; then
    if ! modprobe -r blacksharp_i801; then
        echo "blacksharp_i801 is in use. Stop applications using the driver and retry." >&2
        exit 1
    fi
fi

depmod -a
modprobe i2c_dev
modprobe i2c_i801
modprobe blacksharp_i801
modprobe blacksharp_hw

for module in blacksharp_hw blacksharp_i801; do
    loaded_version_file="/sys/module/${module}/version"

    if [ ! -r "$loaded_version_file" ]; then
        echo "Could not verify the loaded $module version." >&2
        exit 1
    fi

    loaded_version=$(tr -d '\r\n' < "$loaded_version_file")

    if [ "$loaded_version" != "$PACKAGE_VERSION" ]; then
        echo "$module version mismatch: expected $PACKAGE_VERSION, loaded $loaded_version." >&2
        exit 1
    fi
done

ALLOW_WRITES_PARAMETER="/sys/module/blacksharp_hw/parameters/allow_writes"
if [ ! -r "$ALLOW_WRITES_PARAMETER" ]; then
    echo "Could not verify the blacksharp_hw allow_writes parameter." >&2
    exit 1
fi

case "$(cat "$ALLOW_WRITES_PARAMETER")" in
    1|Y|y)
        ;;
    *)
        echo "blacksharp_hw loaded without runtime write access." >&2
        exit 1
        ;;
esac

# The new modules are now proven to be active. Remove every older DKMS
# registration and source copy so a later depmod cannot select stale modules.
dkms status -m "$PACKAGE_NAME" 2>/dev/null | while IFS= read -r status_line; do
    case "$status_line" in
        "$PACKAGE_NAME"/*)
            registered_version=${status_line#*/}
            registered_version=${registered_version%%,*}

            if [ -n "$registered_version" ] && [ "$registered_version" != "$PACKAGE_VERSION" ]; then
                echo "Removing old DKMS package ${PACKAGE_NAME}/${registered_version}."
                dkms remove -m "$PACKAGE_NAME" -v "$registered_version" --all
            fi
            ;;
    esac
done

for source_directory in "/usr/src/${PACKAGE_NAME}-"*; do
    if [ ! -e "$source_directory" ] || [ "$source_directory" = "$TARGET_DIR" ]; then
        continue
    fi

    rm -rf -- "$source_directory"
done

depmod -a
echo "BlackSharp kernel modules ${PACKAGE_VERSION} installed and loaded for ${KERNEL_RELEASE}."
