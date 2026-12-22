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
