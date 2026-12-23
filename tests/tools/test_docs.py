"""The documentation lists everything that Home Assistant shows"""
import re
from pathlib import Path

ROOT = Path(__file__).parents[2]
CONFIG = (ROOT / "nixiepixel.yaml").read_text()
ENTITIES = (ROOT / "docs" / "reference" / "entities.md").read_text()


def test_all_entities_are_in_the_reference():
    # without the names of the sub-devices and of the device itself
    configs = [CONFIG.split("\npackages:")[1], *(path.read_text() for path in (ROOT / "packages").glob("*.yaml"))]
    names = {name for text in configs for name in re.findall(r"^\s+(?:- )?name: (.+)$", text, re.MULTILINE)}
    assert len(names) > 60
    names = {name.replace("${tube}", "1-6").replace("${digit}", "0-9") for name in names}
    assert {name for name in names if f"**{name}**" not in ENTITIES} == set()


def test_all_actions_are_in_the_reference():
    actions = re.findall(r"^    - action: (\w+)$", CONFIG, re.MULTILINE)
    assert len(actions) >= 4
    assert [action for action in actions if f"`esphome.nixiepixel_{action}`" not in ENTITIES] == []


def test_all_values_on_cue_are_documented():
    header = (ROOT / "components" / "nixie_tubes" / "values.h").read_text()
    names = re.findall(r'\{"(\w+)", \{Value::', header)
    assert len(names) >= 10
    guide = (ROOT / "docs" / "guides" / "show-values.md").read_text()
    assert [name for name in names if f"`{name}`" not in guide] == []
    # the message for a wrong name
    message = re.search(r"use up to 10 of.*?\n.*", CONFIG)[0]
    assert [name for name in names if name not in message] == []


def test_all_faces_are_documented():
    guide = (ROOT / "docs" / "guides" / "clock-faces.md").read_text()
    options = re.findall(r'options: \[(?:Time|"Off"), (Countdown, .+)\]', CONFIG)
    assert len(options) == 2 and options[0] == options[1]
    assert [face for face in options[0].split(", ") if f"| {face} |" not in guide] == []
