# Development

## Layout

| Path | Purpose |
|---|---|
| [`nixiepixel.yaml`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/nixiepixel.yaml) | The complete configuration of the clock: name, Wi-Fi, keys |
| `packages/clock.yaml`, `packages/tube.yaml`, `packages/dot.yaml` | The clock itself: pins, entities, actions. Also used from other repositories, so it has no `!secret` and no local paths. |
| `components/nixie_tubes/clock_display.h` | Decides everything the clock shows |
| `components/nixie_tubes/effects.h`, `faces.h`, `text.h`, `values.h` | Effects, animations, clock faces, messages, values on cue |
| `components/nixie_tubes/ambient.h` | The ambient effects, see [Effects](effects.md) |
| `components/nixie_tubes/status.h` | The start, a missing Wi-Fi and a missing Home Assistant, see [Display of the state](status-display.md) |
| `components/nixie_tubes/tube_frame.h` | The words for the shift registers and the multiplexing |
| `components/nixie_tubes/tube_wear.h` | The estimate of the wear, see [Tube wear](tube-wear.md) |
| `components/nixie_tubes/nixie_tubes.cpp` | The thin layer to the hardware: timer interrupt, pins, storage |
| `tests/` | Tests that run on the PC |
| `tools/` | Backup, disassembler, pictures of this documentation |

All decisions about what the clock shows belong into the headers: they don't access the hardware, so they are tested on the PC.

## Commands

| Command | What it does |
|---|---|
| `just test` | C++ tests (GoogleTest, also with sanitizers) and the tests of the scripts (pytest). Fails under 100 % line and branch coverage. |
| `just lint` | Style and typical mistakes in Python, shell scripts, workflows and C++ |
| `just check` | Checks the configuration |
| `just test-config` | Tests that the configuration refuses wrong pin options. Needs ESPHome. |
| `just compile` | Builds the firmware |
| `just check-interrupt` | After `just compile`: checks that the interrupt of the tubes doesn't use the flash. Otherwise the clock crashes when it saves something. |
| `just flash <port or IP address>` | Tests, builds and installs it. Needs a backup. |
| `just docs` | Builds this documentation into `site/`. Broken links fail. |
| `just docs-serve` | Serves it on http://localhost:8001 and rebuilds it on changes |
| `just docs-images` | Draws the icon and the pictures of the animations, effects and states from the code of the firmware. Run it after changing one of them. |

The tests need `cmake`, `ninja`, `gtest` and [uv](https://docs.astral.sh/uv/).

GitHub runs the tests and builds the firmware for every push and pull request, and publishes this documentation from `main`.

## Background

- [Supported hardware](../hardware/index.md): a page per board, with the pins and what the original firmware does
- [Tube wear](tube-wear.md): what is known about it, and the model
- [Display of the state](status-display.md): what the clock shows while it isn't connected, and the reasons
- [Effects](effects.md): the reasons for the times and rules of the effects that the original firmware doesn't have
- [Contributing](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/CONTRIBUTING.md)
