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

# Runs all tests. Fails under 100 % coverage of the code without ESPHome.
[parallel]
test: test-cpp test-tools

# Tests what the clock shows and how it drives the tubes (GoogleTest)
test-cpp:
    cmake -S tests/cpp -B .build/tests -G Ninja > /dev/null
    # the counters of an older build don't fit, and the build itself runs the tests once to list them
    find .build/tests -name '*.gcda' -delete
    cmake --build .build/tests
    find .build/tests -name '*.gcda' -delete
    ctest --test-dir .build/tests --output-on-failure --parallel --quiet
    uvx gcovr@8.9 --root . --filter components/ --exclude-throw-branches --fail-under-line 100 --fail-under-branch 100 --txt-summary --txt-metric branch --txt - .build/tests

# Tests the scripts in tools/ (pytest)
test-tools:
    PYTHONPATH=tools uv run --no-project --with pytest==9.2.0 --with pytest-cov==7.1.0 pytest -q -p no:cacheprovider --cov=disassemble --cov-branch --cov-report=term-missing --cov-fail-under=100 tests/tools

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
    # only one with a checksum, which check-backup has checked
    checksums=(backups/*/flash.bin.sha256)
    image="${checksums[0]%.sha256}"
    echo "Restoring $image"
    esptool --chip esp32c3 --port "{{ port }}" write-flash 0 "$image"

# Fallback without a backup of 1.4.0: writes the image of 1.2.0 from October back over USB
[confirm("Overwrite the whole flash of the clock with the firmware 1.2.0 from October? (y/N)")]
restore-1-2-0 port="/dev/ttyACM0":
    cd backups/2026-10-21_original && sha256sum -c SHA256SUMS
    esptool --chip esp32c3 --port {{ port }} write-flash 0 backups/2026-10-21_original/backup.bin

# Builds the documentation site into site/ (strict: broken links fail)
docs:
    uvx zensical@0.1.7 build --clean --strict

# Serves the documentation on http://localhost:<port>, rebuilt on changes
docs-serve port="8001":
    uvx zensical@0.1.7 serve --dev-addr localhost:{{ port }}

# Draws the icon and the animations of the documentation from the code of the firmware
docs-images:
    python3 tools/docs_images/render.py docs/images
