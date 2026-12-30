# Contributing

Thanks for helping! Issues, findings about other boards, documentation and code are all welcome, also when a coding agent helped you.

## Ways to help

- **You have another board**: the most useful contribution. [Add your board](docs/hardware/add-a-board.md) explains how to find out the pins
  with a coding agent.
- **Something doesn't work**: look at [Troubleshooting](docs/guides/troubleshooting.md), then
  [open an issue](https://github.com/markusressel/esphome-pulsar-nixie/issues/new/choose) with the log.
- **An idea**: open an issue before you write a lot of code, so that we can agree on how it should work.

Never post your Wi-Fi name or password, `secrets.yaml`, the API key, or anything from `backups/`.

## Set up

You need [ESPHome](https://esphome.io) 2026.12 or newer, [just](https://github.com/casey/just), [uv](https://docs.astral.sh/uv/), `cmake`, `ninja` and
`gtest`. No clock is needed for the tests.

```shell
just secrets      # once: creates secrets.yaml, the placeholders are enough to build
just test         # C++ tests and the tests of the scripts
just compile      # builds the firmware
just docs         # builds the documentation, broken links fail
```

[Development](docs/development/index.md) has the layout of the project and all commands.

## Rules

- **Decisions belong into the headers** (`ambient.h`, `clock_display.h`, `effects.h`, `faces.h`, `noise.h`, `status.h`, `text.h`, `tube_frame.h`, `tube_wear.h`, `values.h`). They don't access the hardware
  and are tested on the PC. `nixie_tubes.cpp` and the YAML files only connect them.
- **Tests**: every change of behaviour comes with one. `just test` fails under 100 % line and branch coverage of the headers.
- **Safe for the tubes**: at most one tube is lit at a time, no tube may stay lit when the main loop hangs, or the clock restarts or updates, and
  the pins without a known purpose stay low. (After a crash one digit stays lit until the clock has started again: nothing can prevent that.)
- **Names of entities are fixed**: ESPHome identifies an entity by its name. A rename creates a new one in Home Assistant, and its history and
  its setting are lost. Moving it to another device resets its setting.
- **Hardware facts need a source**: a photo, an address in the original firmware, or a measurement. Say whether it is proven or likely.
- **No code of the original firmware**: it is closed. Describe what it does.
- **Documentation**: change it together with the code. After changing an animation, an effect or a state run `just docs-images`.

## Pull requests

- One topic per pull request, with a title that users understand.
- Say what you tested, and on which board. "Not tested on a clock" is fine, but say so.
- Contributions are licensed under the [AGPL-3.0](LICENSE).

## Coding agents

Agents find their instructions in [AGENTS.md](AGENTS.md). You are responsible for what your agent submits: read it before you open the pull
request, and test it. An agent must not flash a clock unless you tell it to.
