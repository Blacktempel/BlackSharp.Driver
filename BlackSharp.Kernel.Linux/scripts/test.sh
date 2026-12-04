#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SOURCE_DIR=$(dirname -- "$SCRIPT_DIR")

make -C "$SOURCE_DIR" user-tools

echo "Loaded modules:"
lsmod | grep -E '^(blacksharp_hw|blacksharp_i801|i2c_i801|i2c_dev)[[:space:]]' || true

ALLOW_WRITES_PARAMETER="/sys/module/blacksharp_hw/parameters/allow_writes"
if [ ! -r "$ALLOW_WRITES_PARAMETER" ]; then
    echo "Could not read the blacksharp_hw allow_writes parameter." >&2
    exit 1
fi

case "$(cat "$ALLOW_WRITES_PARAMETER")" in
    1|Y|y)
        echo "blacksharp_hw runtime writes: enabled"
        ;;
    *)
        echo "blacksharp_hw runtime writes are disabled." >&2
        exit 1
        ;;
esac

echo "BlackSharp I801 adapters:"
for name_file in /sys/class/i2c-dev/i2c-*/name; do
    [ -r "$name_file" ] || continue
    if grep -q '^BlackSharp I801 adapter' "$name_file"; then
        printf '%s: ' "$(basename "$(dirname "$name_file")")"
        cat "$name_file"
    fi
done

exec "$SOURCE_DIR/build/blacksharp-hw-test"
