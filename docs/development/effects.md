# Effects

The reasons behind the effects that the original firmware doesn't have. How they look: [Animations and effects](../guides/animations.md) and
[Ambient effects](../guides/ambient-effects.md). The timings of the original ones are in [the original firmware](../hardware/in-16x6-v1.0/original-firmware.md).

## Where it is

| Part | Does |
|---|---|
| [`effects.h`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/components/nixie_tubes/effects.h) | The pictures of all effects and animations, from the time since their start. Nothing in there remembers anything, except `Animation`. |
| [`ambient.h`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/components/nixie_tubes/ambient.h) | When an ambient effect plays, and how much light each tube gets then |
| `clock_display.h` | Decides what plays when, and puts everything together in `get_picture()` |
| `packages/clock.yaml` | The options. **Digit Effect** and **Nixie Effect** have a table from the option to the enum, as each has only some of the effects. New options go to the end. |
| `tests/cpp/test_effects.cpp`, `test_new_options.cpp`, `test_ambient.cpp` | The pictures, their timing in the order of the real loop, and the rules below |

## The order of the digits in the tube

"Cathode order" needs to know how the digits of an IN-16 are stacked. We use this order, from the front to the back:

**6 5 2 4 8 0 3 7 9 1**

It is **likely, not proven**:

- [A hobby blog][theledroom] lists it as the "possible order of IN-16", from looking at pictures.
- [Photos of every lit digit][swissnixie] fit the groups: which digits are near the front and which near the back. They don't show the
  order of neighbours.

It is only in one place, `CATHODE_STACK` in `effects.h`. If you can look into a tube from the side, please [tell us][issues]. A wrong
order can't harm the tubes.

## Digit effects and nixie effects

| Rule | Why |
|---|---|
| A digit effect ends with the change of the second | The dots light up then, and the new digit has to be there. So the length has to be known before: `changed_digits_duration()`. |
| "Cathode order" counts back from the end | The ways through the tube are not equally long. This way all tubes get there together. |
| "Odometer" spins a digit if it changes by more than one, in both directions | If it only spun when the new digit is lower, a countdown would spin its last digit every second |
| "Odometer" blends all other digits, in the last 0.4 s | They have to land with the last digit that spins |
| "Decode" ranks the seeds of the tubes | Every tube gets its own place in the order, so there are never two at once. The seed comes from the start time. |
| In "Decode" even and odd digits take turns | So no tube shows the same digit twice in a row, without remembering the last one |
| "Decode" leaves dark tubes dark | With "hh:mm", random digits on the last two tubes would look like seconds |
| "Decode" and "Rubber band" play over the running time, also without a digit effect | With a fixed target they would end with an old second. The other nixie effects are short enough at normal speed, and stay as they were. |
| When a value or another clock face gives way to the time in the middle of a second, the target is fixed | Like with all nixie effects. The second can change meanwhile: the digit is then corrected right after the effect. |
| "Slot machine" and "Cathode order" as animations play without a digit effect or nixie effect | The tubes have to know where they stop |
| "Slot machine" keeps the order 0 to 9 | That is how a reel is readable. The depth of the tube has an effect of its own. |
| "Glints" as an animation sinks to a dim glow between the flashes and the end | The light can't get brighter than normal at 100 %, so the flashes need something darker around them |
| "Pendulum" goes on in the wake and sleep animations | One of its dots is always lit. The other modes hold their dots, because a dark second would hide them. |

## Ambient effects

They only change the lit time of a tube, in the middle of everything else in `get_picture()`:

1. More light goes where the light of "Glow" goes. If both come together, the larger one counts.
2. Less light comes next. It stops at **Fade Minimum Pulse**, only the glitch goes to 0.
3. Then the fades of the digits and the display, and at last the split between two digits that blend.

After the split it would be too late: single pulses would be shorter than 20 µs, and both together longer than the slot of the tube.
The wear is counted from the finished picture, so it is right without knowing about them.

| Rule | Why |
|---|---|
| They only play over a steady picture. A digit effect doesn't count, as it only takes a part of the tubes. | Two effects on the whole display would look like a mistake |
| What is due while it can't play is left out, with a new random time | If it stayed due, all of them would play right after the tubes wake up. If the time started anew during each pause, some would never come: with **Show Every** 30 seconds the wave and the glitch would have no chance. |
| 5 seconds of rest after each one, and after each pause | Two effects back to back are too much. It also keeps them away from a nixie effect. |
| What is due while another one plays, or in the rest, waits. The one that has waited the longest comes first. | At a fixed order, the wave and the glints could keep the glitch from ever coming. This way at most the two others come before it. |
| A switch or a new speed plays without the rest | Somebody wants to see it now |
| Glints only get brighter with room for 1.5 times the light, and all of them darker without it | Less isn't visible as a sparkle, and both kinds at once would look like a mistake |
| Glints are on 3 to 5 tubes, and soft | A jump on a single tube looks like a loose contact |
| The glitch is on 2 or 3 tubes, with random starts and lengths | Even turns look like a machine. The other tubes stay lit, so the time stays readable. |
| A new speed plays an effect that is off, too | So you can choose the speed before you switch it on. It is left out like everything else while nothing can play, so a restored speed doesn't play at the start. |
| Nothing plays at the start | It needs no code: the restored switches count as turned on while the tubes are still dark, which leaves the first one out |
| The random times come from the time and a counter | No start time gets older than some hours, so the wrap-around of the milliseconds after 49.7 days doesn't matter |
| The main loop only runs faster while one plays, and they never count as busy | They must not delay a restart |

## What only a clock can show

The tests run on the PC, and nobody has measured these effects on tubes:

- whether single digits are still readable when they are lit for 40 or 50 ms, in "Odometer", "Cathode order", "Decode" and "Rubber band"
- whether the order of the digits looks like a movement through the tube
- how strong the wave and the glints look, above all at a low brightness
- whether the pendulum looks soft: the dots get a new brightness every 20 ms

[theledroom]: https://theledroom.wordpress.com/2017/02/11/el_nixie-tube/
[swissnixie]: https://www.swissnixie.com/index.php?tubeID=IN16
[issues]: https://github.com/markusressel/esphome-pulsar-nixie/issues
