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

# Builds the firmware and flashes it over USB. Replaces the original firmware!
flash port="/dev/ttyACM0": test
    test -s backups/2026-10-21_original/backup.bin
    esphome run --device {{ port }} nixiepixel.yaml

# Writes the original flash image back over USB
[confirm("Overwrite the whole flash with the original firmware 1.2.0? (y/N)")]
restore-original port="/dev/ttyACM0":
    cd backups/2026-10-21_original && sha256sum -c SHA256SUMS
    esptool --chip esp32c3 --port {{ port }} write-flash 0 backups/2026-10-21_original/backup.bin
