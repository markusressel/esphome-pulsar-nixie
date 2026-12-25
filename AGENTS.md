# Guide for coding agents

An ESPHome firmware for the PulsarNixieClock. Read [CONTRIBUTING.md](CONTRIBUTING.md) first: its rules apply to you too. This file only has what
is different for agents.

## Never

- **Never flash, erase or restore a clock** (`just flash`, `just restore`, `esphome run`, `esphome upload`, `esptool write-flash`, `esptool
  erase-flash`) unless the user asks for exactly that, each time. The tubes run on about 170 V, and wrong pins can destroy them.
- **Never flash a board that isn't in [Supported hardware](docs/hardware/index.md).** Ask the user what is printed on the board.
- **Never read out, print, commit or upload secrets**: `secrets.yaml`, `local/`, and everything in `backups/` except its README. The flash
  images there contain the Wi-Fi password and the closed firmware of the maker.
- **Never guess a pin.** If you can't prove it, write that it is unknown.
- Don't publish code or a disassembly of the original firmware. Describe its behaviour, with addresses.

## Where things are

| Path | Purpose |
|---|---|
| `nixiepixel.yaml` | The complete configuration of the clock: name, Wi-Fi, keys |
| `packages/clock.yaml`, `packages/tube.yaml`, `packages/dot.yaml` | The clock itself: pins, entities, actions. Also used from other repositories, so it has no `!secret` and no local paths. |
| `components/nixie_tubes/*.h` | Everything the clock decides. No ESPHome includes, except in `nixie_tubes.h`. |
| `components/nixie_tubes/nixie_tubes.cpp`, `nixie_tubes.h` | The layer to the hardware, as thin as possible. Not covered by the tests. |
| `tests/cpp/`, `tests/tools/`, `tests/config/` | GoogleTest and pytest. `test_random.cpp` does random things to the clock, also with new features: add them there. |
| `docs/hardware/` | A folder per board: parts, pins, and what its original firmware does |
| `docs/`, `zensical.toml` | The documentation. A new page also goes into `nav`. |
| `tools/docs_images/` | Draws the pictures of the documentation from the code of the firmware |

## How to work

1. Find what else uses what you change: `ClockDisplay` combines time, messages, values, effects, animations, states, calibration and cathode
   protection. Go through how they overlap, also with the tubes off, without a known time, and when an animation is interrupted.
2. Times are `uint32_t` milliseconds that wrap around. Only compare differences.
3. The timer interrupt reads what the main loop writes: keep these values atomic, and the interrupt short.
4. Write the test first if you fix a bug. Then run all of these:

```shell
just test
just lint
just compile
just check-interrupt
just docs
```

5. Report honestly: what you ran, what failed, and what nobody has tested on a clock.

Options of the selects are stored by their position: add new ones at the end.

## Analysing another board

[Add your board](docs/hardware/add-a-board.md) has the task and its rules. Only read. The result has the form of
[IN-16x6 v1.0](docs/hardware/in-16x6-v1.0/index.md) and [its original firmware](docs/hardware/in-16x6-v1.0/original-firmware.md).

To support a board in the code:

- Give it its own configuration, and share the entities through `packages/`. `nixiepixel.yaml` has to keep working unchanged for IN-16x6 v1.0.
- A driver with another protocol than the shift registers needs its own word or pin logic next to `tube_frame.h`, with tests.
- Pins that must not float or be high at the start go into `low_pins`, so that they are safe before anything else runs.
- Add its page and photo in `docs/hardware/`, and a row to its index with the status "Untested" until somebody ran it on that board.
