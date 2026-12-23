#!/usr/bin/env bash
# Backs up the whole flash of the clock's ESP32-C3 over USB. Only reads. Usage: tools/backup.sh [port]
set -euo pipefail
umask 077

cd "$(dirname "$0")/.."

port="${1:-}"
if [[ -z "$port" ]]; then
    shopt -s nullglob
    # the USB interface of the ESP32-C3 itself
    ports=(/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_*)
    if [[ ${#ports[@]} -ne 1 ]]; then
        echo "Found ${#ports[@]} ESP32 USB ports, expected 1. Connect the clock, or pass the port: tools/backup.sh /dev/ttyACM0" >&2
        exit 1
    fi
    port="${ports[0]}"
fi

target="backups/$(date +%Y-%m-%d_%H%M%S)"
mkdir "$target"
echo "Backing up $port to $target"

esptool --chip esp32c3 --port "$port" get-security-info | tee "$target/security-info.txt"
if ! grep -q "Flash Encryption: Disabled" "$target/security-info.txt"; then
    echo "Flash encryption is not reported as disabled: a backup could not be used on another chip. Stopping." >&2
    exit 1
fi

if ! grep -q "Secure Boot: Disabled" "$target/security-info.txt"; then
    echo "WARNING: secure boot is not reported as disabled. This chip will probably refuse custom firmware." >&2
fi

# read twice: a transfer error must not end up in the only backup
esptool --chip esp32c3 --port "$port" read-flash 0 ALL "$target/unverified.bin"
esptool --chip esp32c3 --port "$port" read-flash 0 ALL "$target/verify.bin"
if ! cmp "$target/unverified.bin" "$target/verify.bin"; then
    echo "The two reads differ. The clock may have written to its flash in between: run it again." >&2
    exit 1
fi
rm "$target/verify.bin"
mv "$target/unverified.bin" "$target/flash.bin"

(cd "$target" && sha256sum flash.bin | tee flash.bin.sha256)
echo "Done: $target ($(stat -c %s "$target/flash.bin") bytes). Keep a second copy somewhere else."
