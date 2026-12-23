import subprocess
from types import SimpleNamespace

import pytest

import check_interrupt  # tools/ is on the PYTHONPATH

GOOD = """
firmware.elf:     file format elf32-littleriscv

40380100 <esphome::nixie_tubes::NixieTubes::on_timer(gptimer_t*, void*)>:
40380100:\taddi\tsp,sp,-128
40380102:\tlui\ta5,0x3fc90
40380104:\tj\t40380110 <esphome::nixie_tubes::NixieTubes::on_timer(gptimer_t*, void*)+0x10>
40380106:\tjal\t40380200 <gpio_set_level>
40380110:\tret

40380200 <gpio_set_level>:
40380200:\tlui\ta1,0x3c0cb
40380204:\tjal\t42000300 <esp_log>
40380208:\tjalr\t-288(ra) # 40000830 <__lshrdi3>

42000300 <esp_log>:
42000300:\tret

42000400 <unrelated>:
42000400:\tret
"""


def test_a_good_firmware():
    assert check_interrupt.find_problems(GOOD) == []


def test_finds_code_in_the_flash():
    bad = GOOD.replace("jalr\t-288(ra) # 40000830 <__lshrdi3>", "jal\t42000400 <unrelated>")
    assert check_interrupt.find_problems(bad) == ["unrelated at 0x42000400 is in the flash, called by gpio_set_level"]
    in_flash = GOOD.replace("40380100 <esphome", "42000100 <esphome")
    assert "on_timer" in check_interrupt.find_problems(in_flash)[0]


def test_finds_data_in_the_flash():
    problems = check_interrupt.find_problems(GOOD.replace("0x3fc90", "0x3c0cb"))
    assert len(problems) == 1
    assert "uses the flash" in problems[0]


def test_the_interrupt_has_to_be_there():
    assert check_interrupt.find_problems("") == ["0 functions are called NixieTubes::on_timer(...), expected one"]


@pytest.mark.parametrize("disassembly, code", [(GOOD, 0), ("", 1)])
def test_exit_code(monkeypatch, capsys, disassembly, code):
    monkeypatch.setattr(subprocess, "run", lambda command, **_: SimpleNamespace(stdout=disassembly))
    assert check_interrupt.main("firmware.elf", "objdump") == code
    assert capsys.readouterr().out
