"""`esphome config` with the pins of the component nixie_tubes"""
import subprocess
from pathlib import Path

import pytest

COMPONENTS = Path(__file__).parents[2] / "components"
CONFIG = """
esphome:
  name: test
esp32:
  variant: esp32c3
  framework:
    type: esp-idf
external_components:
  - source: {{type: local, path: {components}}}
nixie_tubes:
  data_pin: GPIO0
  clock_pin: GPIO1
  latch_pin: GPIO3
  low_pins: [{pin}]
"""


@pytest.mark.parametrize("pin, error", [
    ("GPIO5", None),
    ("{number: GPIO5, inverted: true}", "can't be inverted"),
    ("{number: GPIO5, mode: {output: true, pullup: true}}", "plain outputs"),
])
def test_refuses_what_the_driver_would_ignore(tmp_path, pin, error):
    config = tmp_path / "test.yaml"
    config.write_text(CONFIG.format(components=COMPONENTS, pin=pin))
    result = subprocess.run(["esphome", "config", config], capture_output=True, text=True, timeout=60)
    output = result.stdout + result.stderr
    assert (result.returncode == 0) == (error is None), output
    assert error is None or error in output
