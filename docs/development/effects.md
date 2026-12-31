# Effects

The reasons behind the effects that the original firmware doesn't have. How they look: [Animations and effects](../guides/animations.md) and
[Ambient effects](../guides/ambient-effects.md). The timings of the original ones are in [the original firmware](../hardware/in-16x6-v1.0/original-firmware.md).

## Where it is

| Part | Does |
|---|---|
| [`effects.h`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/components/nixie_tubes/effects.h) | The pictures of all effects and animations, from the time since their start. Nothing in there remembers anything, except `Animation`. |
| [`ambient.h`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/components/nixie_tubes/ambient.h) | When an ambient effect plays, and how much light each tube gets then |
| [`noise.h`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/components/nixie_tubes/noise.h) | The candles, the Geiger counter and the digits of the noise face |
| `clock_display.h` | Decides what plays when, and puts everything together in `get_picture()` |
| `packages/clock.yaml` | The options. **Digit Effect** and **Nixie Effect** have a table from the option to the enum, as each has only some of the effects. New options go to the end. |
| `tests/cpp/test_effects.cpp`, `test_new_options.cpp`, `test_ambient.cpp`, `test_noise.cpp` | The pictures, their timing in the order of the real loop, and the rules below |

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
| In a nixie effect, the old and the new picture both go on | A copy of the digits would stand still for up to 0.9 seconds, and end with an old second. `ClockDisplay` has two layers for it, each with its own source (time, face, timer or text) and digit effect. `transition_picture()` takes each tube from one of them. |
| The nixie effects move numbers of tubes instead of digits | So they don't have to know the pictures, and it is the same code whether the picture changes or stays. "Cathode order" and "Odometer" need the digits, so they can't be nixie effects. |
| A dot belongs to the two tubes next to it | It moves with them in the shifts and in "Rubber band", fades with them, and changes to the new picture when the effect has passed both. A flip or a random digit doesn't make it dark. |
| "Crossfade" blends the brighter digit of each picture | A tube can only light two digits in its slot, and each picture can already blend two with its digit effect |
| A nixie effect that is interrupted by another one jumps to its end | A third layer would hardly ever be seen |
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

## Candle and Geiger counter

Their light is multiplied with the one of the other ambient effects, at the same place in `get_picture()`.

A light that flickers at random all the time looks like a cheap LED candle. A [single candle burns steadily][candle] in still air. Flames that
do oscillate, bundles of three and more candles, do it about 10 to 12 times per second. We found no measurement of a single candle in a
draft: the shape and strength of its disturbance below are chosen by eye from the simulated curves.

The first version trembled 8 to 10 times per second in a draft. On the tubes that looked like a fault, not like a flame: the eye is most
sensitive to a flicker at about this pace, and neon follows every step at once. So the light now has nothing faster than about 2 swings per
second, which a test checks.

| Rule | Why |
|---|---|
| Mostly steady, with a slow drift | That is what a candle in a room does. The flicker is the exception. |
| One draft for the whole row of tubes and dots | They stand in the same room. Independent flames look like separate lamps. |
| It comes from the left, the right, the front, or spreads from one place, 0.08 to 0.25 s later from one place to the next | With a random direction and speed no two are the same. In this time a neighbor starts to duck before the first one is up again, so the movement is visible and has no steps. |
| The next draft starts when the last one is over on all of them | Two at once would hide the direction |
| A draft makes a flame duck and waver together, and it calms down slowly | Both have the same cause |
| The wavering is a damped swing pushed by noise, with another pace for each tube | A sine or a table repeats itself, and equal paces would beat |
| The light goes through a low-pass filter at the end | No corner where a draft begins or a limit is reached |
| The intensity is a power of the light, not a factor | It makes the dips deeper without cutting them off, and hardly changes the brightest moments |
| Never below **Fade Minimum Pulse** | With 100 µs as the limit, the candle would hardly be visible on a dark display |
| Never brighter than normal | So it looks the same at every brightness, also without room for more light |
| The dots are candles of their own in the row | A steady dot between two flames gives it away |
| It goes on during the nixie effects and values | The light would jump each time |
| Steps of 10 ms, one random number each | The result doesn't depend on the main loop, and reading the random number generator more often than it allows means waiting |
| The main loop doesn't run faster for them | The default of 16 ms is enough for such slow changes, and they never end |
| The Geiger counter has the same chance in every step | So it has no memory, like the decay. A random wait between two limits looks regular. |

## Noise face

Every tube has its own `Animation` in `NoiseDigits`, so each digit plays its effect alone, and they can overlap. `Animation` of the clock only gets
the result, without an effect.

| Rule | Why |
|---|---|
| Each tube waits for a random time after its effect | With one change per second for all, the effect played on five or six tubes at once and skipped those that got the same digit again |
| Always another digit | A change to the same one looks like a gap |
| It waits while it isn't visible | All tubes would change at once afterwards |

## End of the countdown

| Rule | Why |
|---|---|
| The hundredths are not in `digits` of `FacePicture`, but in `hundredths` | `digits` has what the last two tubes show at the start of the second. It is the same in every second, so the digit effect only plays on the other tubes. The hundredths replace the last two at the end. |
| Before zero, the second that is shown is the one that is running out: 59.99 at 60 seconds | So it reaches 00.00 exactly at zero, and counting up goes on from there |
| The hundredths wait if the next second is late | The interval that sees the change comes every 20 ms |
| The main loop runs faster meanwhile, see `is_animating()` | With its normal 16 ms it would skip hundredths in a pattern that can be seen |
| `is_finale_()` holds back what the clock starts by itself, from a minute before zero to a minute after it | With "Show at Second" 45, a face would cover the last seconds of the year, and a hint of the state starts at second 53 |
| The target stays until `is_countdown_over()` | New Year would jump to the next year at zero |

## What only a clock can show

The tests run on the PC, and nobody has measured these effects on tubes:

- whether single digits are still readable when they are lit for 40 or 50 ms, in "Odometer", "Cathode order", "Decode" and "Rubber band"
- whether the order of the digits looks like a movement through the tube
- how strong the wave and the glints look, above all at a low brightness
- whether the slow candle convinces on the tubes, and how much draft suits it
- whether the pendulum looks soft: the dots get a new brightness every 20 ms

[candle]: https://www.nature.com/articles/s41598-020-78229-x
[theledroom]: https://theledroom.wordpress.com/2017/02/11/el_nixie-tube/
[swissnixie]: https://www.swissnixie.com/index.php?tubeID=IN16
[issues]: https://github.com/markusressel/esphome-pulsar-nixie/issues
