[default]
default:
    @just --list

# Backs up the clock's flash over USB to backups/ (only reads)
backup port="":
    tools/backup.sh {{ port }}

# Checks the ESPHome configuration
check:
    esphome config nixiepixel.yaml > /dev/null

# Builds the firmware without flashing it
compile:
    esphome compile nixiepixel.yaml

# Tests the tube driver against simulated shift registers
test:
    g++ -std=c++20 -Wall -Wextra -Werror -o "${TMPDIR:-/tmp}/nixiepixel-test" tests/test_tube_frame.cpp && "${TMPDIR:-/tmp}/nixiepixel-test"

# Creates secrets.yaml with a new API key. Never overwrites an existing one.
secrets:
    #!/usr/bin/env bash
    set -euo pipefail
    umask 077
    if [[ -e secrets.yaml ]]; then
        echo "secrets.yaml already exists" >&2
        exit 1
    fi
    key="$(openssl rand -base64 32)"
    template="$(<secrets.example.yaml)"
    printf '%s\n' "${template/GENERATED_BY_JUST_SECRETS/"$key"}" > secrets.yaml

# Fails unless `just backup` has saved the flash of the clock and it is intact
check-backup:
    #!/usr/bin/env bash
    set -euo pipefail
    shopt -s nullglob
    checksums=(backups/*/flash.bin.sha256)
    if [[ ${#checksums[@]} -eq 0 ]]; then
        echo "No backup of the running firmware yet: run 'just backup' first." >&2
        exit 1
    fi
    for file in "${checksums[@]}"; do
        (cd "$(dirname "$file")" && sha256sum -c flash.bin.sha256)
    done

# Builds the firmware and flashes it over USB. Replaces the original firmware! Needs a backup made by `just backup`.
flash port="/dev/ttyACM0": check-backup test
    esphome run --device {{ port }} nixiepixel.yaml

# Writes the oldest backup made by `just backup` back over USB: the original firmware 1.4.0 with its settings
[confirm("Overwrite the whole flash of the clock with the first backup made by 'just backup'? (y/N)")]
restore port="/dev/ttyACM0": check-backup
    #!/usr/bin/env bash
    set -euo pipefail
    images=(backups/*/flash.bin)
    echo "Restoring ${images[0]}"
    esptool --chip esp32c3 --port "{{ port }}" write-flash 0 "${images[0]}"

# Fallback without a backup of 1.4.0: writes the image of 1.2.0 from October back over USB
[confirm("Overwrite the whole flash of the clock with the firmware 1.2.0 from October? (y/N)")]
restore-1-2-0 port="/dev/ttyACM0":
    cd backups/2026-10-21_original && sha256sum -c SHA256SUMS
    esptool --chip esp32c3 --port {{ port }} write-flash 0 backups/2026-10-21_original/backup.bin
