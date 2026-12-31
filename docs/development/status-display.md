# Display of the state

What the clock shows while it starts or isn't connected, and why. How it looks and when it comes: [States](../guides/status.md).

The main rule: **once the clock has been set up, a known time wins.** The clock chip usually knows the time right after the start, so a missing
network is no reason to hide it. Without a time the tubes would be dark, so there a state is always better.

## Where it is

| Part | Does |
|---|---|
| [`status.h`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/components/nixie_tubes/status.h) | `Status::update()` decides on the state, `get_picture()` and `is_dot_on()` draw it. All times are constants there. |
| `clock_display.h` | `update_status()` tells it what else is on the tubes, and brings the time in afterwards. `get_picture()` and `get_dot_level()` put the state over the time. |
| `packages/clock.yaml` | Collects Wi-Fi, address, reason of the start and the mark of Home Assistant, every 20 ms (the address every second) |
| `tests/cpp/test_status.cpp` | Runs the state, the display and the wear together, in the order of the real loop |

The state only changes in `update_status()`, so the tubes and the dots always agree. It is a layer over the finished picture of the time,
where the calibration is too, and not a message like a text: without a time `clear()` blanks the display every 20 ms, and with one the time comes
back with the next picture. What is underneath goes on. The wear counts what is really lit, as always.

## Reasons

| Rule | Why |
|---|---|
| The start and the wait for the Wi-Fi only after the clock got power (`ESP_RST_POWERON`, `ESP_RST_BROWNOUT`) | The clock restarts by itself after 10 minutes without Wi-Fi and an hour without Home Assistant. Nobody is waiting then, and the time would disappear for nothing. |
| 30 s at most for the Wi-Fi | Somebody who has just plugged it in wants to know that it tries. After that the time is more useful. |
| The hint of a missing Wi-Fi after 5 minutes | Short interruptions don't matter. It has to be clearly less than the 10 minutes after which the clock restarts, or it would never come. |
| Hints start at second 53 | The nixie effect and the faces of **Show Every** start at second 15 by default (**Show at Second**), and five faces with their default durations take up to 22 s with the slowest flip. A hint takes up to 5 s, so it fits before the next minute. |
| A hint is left out if the time isn't back at second 53 | The date, the three values of the sensor and another face take 14 s and six nixie effects, if they come in one turn with their default durations. "Decode" at 60 % or less and "Rubber band" at 55 % or less make that 23 to 25 s, which is too long from second 30 on. With **Show Every** "30 seconds" the second turn starts at 45 by default, so two faces can be enough. A later hint wouldn't fit before the next minute. |
| The wake animation after a hint only if it ends within the minute, and before the next nixie effect or face | With a slow **Animation Speed** it would hide them. The time is just there then. |
| A wait of 30 s before the address, with a known time | A clock that was set up before it had this feature has no mark yet. Home Assistant connects within seconds then. |
| The address with a known time never after a restart by itself | Without Home Assistant the clock restarts every hour. Somebody who uses it that way would lose the time again and again. |
| The address stays for 10 s without Wi-Fi | With a Wi-Fi that comes and goes, the tubes would jump between two pictures. Such short interruptions don't start the wait of 30 s anew either. |
| A state never counts as busy, see `is_busy()` | It must not delay a restart, which may be what helps. |
| The wander ends at the end of a pass | A connection right after its start would only flash otherwise. |
| Each time is counted up to a maximum, instead of comparing with a start | `millis()` starts again after 49.7 days. A limit that was over would come back. |

## How it recognises Home Assistant

By its name: `on_client_connected` gets `client_info`, which starts with `Home Assistant`. Other clients connect too, like `esphome logs`, and
they also subscribe to the states, so a subscription is no sign. The mark is a global that is restored after a restart. It is written to the
flash only when it changes, so once in the life of the clock.

## The time of a new clock

The original firmware keeps local time in the clock chip, ESPHome expects UTC (see
[the original firmware](../hardware/in-16x6-v1.0/original-firmware.md#pins)). So a new clock may show a time that is wrong by the offset
of the time zone until Home Assistant connects for the first time and sets the chip. The clock can't notice that.

## What only a clock can show

The tests run on the PC. Nobody has measured there how fast the Wi-Fi connects, whether the blending of the wander looks smooth, or what
the reason of the start is with every power supply.
