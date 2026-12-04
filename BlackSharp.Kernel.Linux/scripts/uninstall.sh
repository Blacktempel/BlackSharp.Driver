#!/bin/sh
set -eu

PACKAGE_NAME="blacksharp-hardware"

if [ "$(id -u)" -ne 0 ]; then
    echo "Run this uninstaller as root (for example through pkexec or sudo)." >&2
    exit 1
fi

for required_command in dkms find; do
    if ! command -v "$required_command" >/dev/null 2>&1; then
        echo "Missing command: $required_command" >&2
        exit 1
    fi
done

# DKMS status and remove may execute package configuration. Reject unsafe
# existing source trees before unloading modules or invoking DKMS.
if [ -L /usr/src ] || [ ! -d /usr/src ] \
    || [ "$(find /usr/src -maxdepth 0 \( ! -user root -o -perm /022 \) -print || printf '%s' 'metadata-unavailable')" ]; then
    echo "Unsafe DKMS source parent. Remove unsafe sources explicitly before retrying." >&2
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

for module in blacksharp_hw blacksharp_i801; do
    if [ -d "/sys/module/$module" ] && ! modprobe -r "$module"; then
        echo "$module is in use. Stop applications using the driver and retry." >&2
        exit 1
    fi
done

removed_versions=
dkms status -m "$PACKAGE_NAME" 2>/dev/null | while IFS= read -r status_line; do
    case "$status_line" in
        "$PACKAGE_NAME"/*)
            registered_version=${status_line#*/}
            registered_version=${registered_version%%,*}
            registered_version=${registered_version%%:*}

            if [ -n "$registered_version" ]; then
                case " $removed_versions " in
                    *" $registered_version "*) continue ;;
                esac

                removed_versions="$removed_versions $registered_version"
                dkms remove -m "$PACKAGE_NAME" -v "$registered_version" --all
            fi
            ;;
    esac
done

rm -f /etc/modules-load.d/blacksharp-hardware.conf
rm -f /etc/modprobe.d/blacksharp-hardware.conf

for source_directory in "/usr/src/${PACKAGE_NAME}-"*; do
    if [ -e "$source_directory" ]; then
        rm -rf -- "$source_directory"
    fi
done

depmod -a
echo "All BlackSharp kernel module versions were removed."
