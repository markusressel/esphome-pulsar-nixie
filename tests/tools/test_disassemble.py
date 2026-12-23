import runpy
import struct
import sys

import pytest

import disassemble  # tools/ is on the PYTHONPATH


def app_image(*segments):
    image = bytes([0xE9, len(segments)]) + bytes(22)
    for address, data in segments:
        image += struct.pack("<II", address, len(data)) + data
    return image


SEGMENTS = [(0x3C0C0020, b"data"), (0x42000020, b"code"), (0x40380000, b"iram")]


def test_segments():
    assert list(disassemble.segments(app_image(*SEGMENTS))) == SEGMENTS


@pytest.mark.parametrize("raw", [False, True])
def test_disassembles_only_the_code(tmp_path, monkeypatch, raw):
    image, out = tmp_path / "app.bin", tmp_path / "out"
    image.write_bytes(app_image(*SEGMENTS))
    commands = []
    monkeypatch.setattr(disassemble.subprocess, "run", lambda command, **_: commands.append(command))
    monkeypatch.setattr(sys, "argv", ["disassemble.py", str(image), str(out)] + ["--raw"] * raw)
    runpy.run_path(disassemble.__file__, run_name="__main__")
    assert [command[-2] for command in commands] == ["--adjust-vma=0x42000020", "--adjust-vma=0x40380000"]
    assert all(("no-aliases,numeric" in command) == raw for command in commands)
    assert (out / "seg_3c0c0020.bin").read_bytes() == b"data"
