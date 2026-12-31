"""The documentation lists everything that Home Assistant shows"""
import re
from pathlib import Path

ROOT = Path(__file__).parents[2]
CONFIG = (ROOT / "packages" / "clock.yaml").read_text()
ENTITIES = (ROOT / "docs" / "reference" / "entities.md").read_text()


def test_all_entities_are_in_the_reference():
    # without the names of the sub-devices and of the device itself
    configs = [CONFIG.split("\npackages:")[1], (ROOT / "packages" / "tube.yaml").read_text()]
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
    names = re.findall(r'\{"(\w+)", Face::', header)
    assert len(names) >= 10
    guide = (ROOT / "docs" / "guides" / "show-values.md").read_text()
    assert [name for name in names if f"`{name}`" not in guide] == []
    # the message for a wrong name
    message = re.search(r"use up to 10 of.*?\n.*", CONFIG)[0]
    assert [name for name in names if name not in message] == []


def test_all_faces_are_documented():
    guide = (ROOT / "docs" / "guides" / "clock-faces.md").read_text()
    faces = get_options("Main Clock Face")[1:]
    assert [face for face in faces if f"| {face} |" not in guide] == []
    # each one has a switch, in the same order
    switches = re.findall(r"name: Show (.+)\n(?:    .*\n)*?.*set_extra_face\(", CONFIG)
    assert [name.lower() for name in switches] == [face.lower() for face in faces]


def test_no_accidental_emojis():
    # the site turns ":mm:" into a flag, except in code
    for page in (ROOT / "docs").rglob("*.md"):
        text = re.sub(r"```.*?```|`[^`\n]*`", "", page.read_text(), flags=re.DOTALL)
        assert re.findall(r":[a-z][a-z0-9_+-]*:", text) == [], page.name


def get_options(name: str) -> list[str]:
    options = re.search(rf"^    name: {name}\n(?:    .*\n)*?    options: \[(.+)\]$", CONFIG, re.MULTILINE)[1]
    return [option.strip('"') for option in re.findall(r'"[^"]+"|[^,\s][^,]*', options)]


def test_all_effects_are_documented():
    guide = (ROOT / "docs" / "guides" / "animations.md").read_text()
    for option in get_options("Wake Animation"):
        assert option == "None" or f"### {option}\n" in guide
    digit_effects, nixie_effects = guide.split("### Digit effects\n")[1].split("### Nixie effects\n")
    for name, text in [("Digit Effect", digit_effects), ("Nixie Effect", nixie_effects)]:
        assert [option for option in get_options(name) if option != "None" and f"**{option}**" not in text] == []
    assert '"Pendulum"' in guide
    assert '"Blip"' in guide


def test_the_clock_faces_have_all_dots_modes():
    # the position of the option is the mode
    assert get_options("Clock Face Dots") == ["Automatic", *get_options("Dots Blink")]


def test_every_effect_option_has_its_effect():
    # the position of the option is the index of the table
    tables = re.findall(r"static const Effect EFFECTS\[\] = \{(.+?)\};", CONFIG, re.DOTALL)
    assert len(tables) == 2
    for name, table in zip(["Digit Effect", "Nixie Effect"], tables, strict=True):
        effects = [effect.lower() for effect in re.findall(r"Effect::(\w+)", table)]
        assert effects == [option.lower().replace(" ", "_").replace("flip_in_sequence", "flip_sequence") for option in get_options(name)]
