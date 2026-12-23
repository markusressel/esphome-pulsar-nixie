"""tools/backup.sh with a fake esptool."""
import hashlib
import os
import shutil
import subprocess
from pathlib import Path

import pytest

SCRIPT = Path(__file__).parents[2] / "tools" / "backup.sh"
FAKE_ESPTOOL = """#!/usr/bin/env bash
for last; do :; done
if [[ "$*" == *get-security-info* ]]; then
    printf 'Secure Boot: %s\\nFlash Encryption: %s\\n' "$FAKE_SECURE_BOOT" "$FAKE_ENCRYPTION"
elif [[ "$last" == *verify.bin ]]; then
    printf '%s' "$FAKE_SECOND_READ" > "$last"
else
    printf 'flash' > "$last"
fi
"""


@pytest.fixture
def backup(tmp_path):
    (tmp_path / "tools").mkdir()
    (tmp_path / "backups").mkdir()
    (tmp_path / "bin").mkdir()
    shutil.copy(SCRIPT, tmp_path / "tools")
    esptool = tmp_path / "bin" / "esptool"
    esptool.write_text(FAKE_ESPTOOL)
    esptool.chmod(0o755)

    def run(*args, secure_boot="Disabled", encryption="Disabled", second_read="flash"):
        env = os.environ | {
            "PATH": f"{tmp_path / 'bin'}:{os.environ['PATH']}",
            "FAKE_SECURE_BOOT": secure_boot,
            "FAKE_ENCRYPTION": encryption,
            "FAKE_SECOND_READ": second_read,
        }
        result = subprocess.run(
            [tmp_path / "tools" / "backup.sh", *args], env=env, capture_output=True, text=True, timeout=20
        )
        return result, next((tmp_path / "backups").iterdir(), None)

    return run


def test_backup_with_checksum(backup):
    result, target = backup("/dev/fake")
    assert result.returncode == 0, result.stderr
    assert (target / "flash.bin").read_text() == "flash"
    assert (target / "flash.bin.sha256").read_text().split()[0] == hashlib.sha256(b"flash").hexdigest()
    assert (target / "flash.bin").stat().st_mode & 0o077 == 0
    assert not (target / "verify.bin").exists()


def test_stops_with_flash_encryption(backup):
    result, target = backup("/dev/fake", encryption="Enabled")
    assert result.returncode == 1
    assert "encryption" in result.stderr
    assert not (target / "flash.bin").exists()


def test_warns_about_secure_boot(backup):
    result, _ = backup("/dev/fake", secure_boot="Enabled")
    assert result.returncode == 0
    assert "WARNING: secure boot" in result.stderr


def test_stops_when_the_reads_differ(backup):
    result, target = backup("/dev/fake", second_read="other")
    assert result.returncode == 1
    assert "differ" in result.stderr
    assert not (target / "flash.bin.sha256").exists()
    # it must not look like a backup
    assert not (target / "flash.bin").exists()


def test_restores_the_oldest_backup_with_a_checksum(backup, tmp_path):
    _, target = backup("/dev/fake")
    shutil.copy(SCRIPT.parents[1] / "Justfile", tmp_path)
    unverified = tmp_path / "backups" / "2000-01-01_000000"
    unverified.mkdir()
    (unverified / "flash.bin").write_text("corrupt")
    (tmp_path / "bin" / "esptool").write_text('#!/usr/bin/env bash\necho "$@" > written\n')
    env = os.environ | {"PATH": f"{tmp_path / 'bin'}:{os.environ['PATH']}"}

    def restore():
        return subprocess.run(
            ["just", "--yes", "restore", "/dev/fake"], cwd=tmp_path, env=env, capture_output=True, text=True, timeout=20
        )

    result = restore()
    assert result.returncode == 0, result.stderr
    assert (tmp_path / "written").read_text().split()[-1] == f"backups/{target.name}/flash.bin"

    # a damaged one is not written
    (tmp_path / "written").unlink()
    (target / "flash.bin").write_text("damaged")
    assert restore().returncode != 0
    assert not (tmp_path / "written").exists()
