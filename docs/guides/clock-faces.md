# Clock faces

The clock can show more than the time:

- **Clock Face** on the device "NixiePixel" replaces the time.
- The switches on the device "NixiePixel Clock Faces", from **Show Countdown** to **Show Number**, show faces for a moment. They
  [take turns](#taking-turns), without an automation.

| Face | Shows | At 18:00:00 |
|---|---|---|
| Countdown | The time until New Year or your own date | `06.00.00` on 31 December |
| Percent of the day | How much of the day is over, with four decimals. The last digit changes about 12 times per second. | `75.00.00` |
| Seconds left today | Counts down from 86400 | `21600` |
| Unix time | The last six digits of the seconds since 1970 | |
| Binary | Hours, minutes and seconds in binary, for 2 seconds each | `010010` for the hours |
| Count up | The time since a date of your choice | `42.18.00` 42 days after a midnight |
| Noise | Six random digits, each tube changes on its own | |
| Number | A number that you or an automation sets | |

The settings of the faces are on the device "NixiePixel Clock Faces" as well. **Clock Face Dots** chooses the dots of all faces:

- "Automatic" (the default): each face has its own dots. They are steady where they separate numbers, tell the unit in "Binary", and are
  dark in the others. "Number" has a switch for each dot.
- Every other option is one of [**Dots Blink**](animations.md#time-and-dots), and works on all faces, independently of the dots of the time.
  "Pendulum" or "Blip" show the seconds passing on "Seconds left today", for example. With "Binary" you then no longer see which unit it is.

The zeros at the end of a countdown always blink together with their dots.

A [timer](timer.md) and a [text](show-text.md) go first.

## Taking turns

Switch on as many faces as you like. Each time that **Show Every** on "NixiePixel Values" says, the clock shows one of them, after the date and
the values of the sensor. The next time it is the next one, in the order of the table. With "1 minute" and three faces you see each of them
every 3 minutes.

**Clock Face Duration** is how long a face stays, from 2 to 60 seconds. The default of 6 seconds is enough for all three parts of "Binary".
Keep it well below **Show Every**: a face that is still there when the next one is due takes its turn away.

Some faces are left out: the one that you have chosen as the **Clock Face**, a countdown that is over, and a count up that hasn't
started.

## Countdown

**Countdown To** chooses between New Year, which starts again every year, and **Countdown Date**, a date and time of your choice.

| Time left | Tubes |
|---|---|
| Less than 100 hours | Hours, minutes, seconds |
| Less than 100 days | Days, hours, minutes |
| More | Days, without dots |

At the end zeros blink for a minute. After your own date the clock shows the time again.

## Count up

For everything you want to keep going, e.g. the days since your last cigarette. **Count Up Since** is the date and time it started. To start
again, set it to now.

It uses the same units as the countdown: hours, minutes and seconds in the first 100 hours, then days, hours and minutes, and from 100 days
on only the days. A day is 24 hours, so a new one starts at the time of day you chose, an hour later or earlier after a change to or from
summer time. While the date is in the future, the clock shows the time.

## Number

Shows the **Number** you set, from 0 to 999999. It stays after a restart. A new number comes with the **Digit Effect**, on the digits that change.

**Number Left Dot** and **Number Right Dot** light the dots before the last four and before the last two digits, if **Clock Face Dots** is
"Automatic". After a dot the number is filled up with zeros:

| Number | Dots | Tubes |
|---|---|---|
| 42 | Off | `42` |
| 2150 | Right | `21.50` |
| 5 | Right | `0.05` |
| 311226 | Both | `31.12.26` |

An automation can count something, e.g. the unread messages:

```yaml
triggers:
  - trigger: state
    entity_id: sensor.unread_messages
actions:
  - action: number.set_value
    target:
      entity_id: number.nixiepixel_clock_faces_number
    data:
      value: "{{ states('sensor.unread_messages') | int(0) }}"
```

The same number for weeks wears the tubes unevenly. Better let it [take turns](#taking-turns), or see [Digit cleaning](digit-cleaning.md). For something
that should only be there for a moment, use [`show_text`](show-text.md).

## Binary

The dots tell what the tubes show: only the left one for the hours, both for the minutes, only the right one for the seconds. The tubes
stand for 32, 16, 8, 4, 2 and 1.

As the permanent face, "Crossfade", "Fade", "Glow" or "Odometer" (which only blends 0 and 1) suit it better as the **Digit Effect**: the flips run
through 2 to 9, and "Cathode order" through 3, 7 and 9, which are no binary digits.

As the permanent face it only uses the digits 0 and 1, which wears the tubes unevenly. Better let it [take turns](#taking-turns), or see
[Digit cleaning](digit-cleaning.md).

## Noise

Every tube gets a new random digit at its own random times, 0.2 to 1.4 seconds after the last one has settled. So there is always something
moving, but never all of it together. Each change comes with the **Digit Effect**. The face uses all digits equally often, so it is the opposite of
"Binary" for the [wear](tube-lifetime.md).

![Random digits that change one by one](../images/clock-face-noise.svg)

For dice or lottery numbers use the action [`show_random`](show-values.md#random-numbers).

### Where the random numbers come from

From the hardware random number generator of the ESP32-C3. It collects the thermal noise of the chip and the jitter between its clocks.
[Espressif][rng] calls its numbers truly random while the Wi-Fi is on. Use them for games, not for passwords: they are shown on a clock.

[rng]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/random.html
