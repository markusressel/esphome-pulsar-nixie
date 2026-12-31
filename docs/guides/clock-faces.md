# Clock faces

The clock can show more than the time:

- **Main Clock Face** on the device "NixiePixel" replaces the time.
- The switches on the device "NixiePixel Clock Faces", like **Show Countdown** or **Show Temperature**, show faces for a moment. They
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
| Date | Today, as DD.MM.YY or MM.DD.YY | `31.12.26` |
| Temperature | From the sensor in the clock, in °C or °F, on the two tubes in the middle | `21` |
| Pressure | From the sensor, in mbar, mmHg or inHg | `1013` |
| Humidity | From the sensor, in % | `34` |

The settings of the faces are on the device "NixiePixel Clock Faces" as well. **Clock Face Dots** chooses the dots of all faces:

- "Automatic" (the default): each face has its own dots. They are steady where they separate numbers, tell the unit in "Binary", and are
  dark in the others. "Number" has a switch for each dot.
- Every other option is one of [**Dots Blink**](animations.md#time-and-dots), and works on all faces, independently of the dots of the time.
  "Pendulum" or "Blip" show the seconds passing on "Seconds left today", for example. With "Binary" you then no longer see which unit it is.

If zeros blink at the end of a countdown, they always do it together with their dots.

A [timer](timer.md) and a [text](show-text.md) go first.

## Taking turns

Switch on as many faces as you like. As often as **Show Every** says, the clock shows the next one of them, and then the time or your **Main Clock
Face** again. They come and go with the [nixie effect](animations.md#nixie-effects). The date and the values of the sensor are first, then
the others in the order of the table.

- **Show at Second** is the second of the minute in which a turn starts, 15 by default. With 10 and **Show Every** "5 minutes" it is 12:00:10,
  12:05:10 and so on. With "30 seconds" there is a second turn half a minute later, at 10 and 40. The nixie effect plays then too.
  Near 0, or near 30 with "30 seconds", a turn hides the change of the minute.
- **Faces per Turn** is how many of them come one after the other, 1 by default. No face comes twice in a turn, so with 12 you see all of
  them each time.
- Each face has its own duration, e.g. **Temperature Duration**, from 1 to 600 seconds. By default the date and the values of the sensor stay for
  2 seconds and all others for 6. That is enough for all three parts of "Binary".

| You want | Settings |
|---|---|
| The date, temperature, pressure and humidity in a row, for 2 seconds each | Switch on these four, **Faces per Turn** 4 |
| Another face every minute | **Show Every** "1 minute", **Faces per Turn** 1 |

Keep a turn well below **Show Every**: if it isn't over when the next one is due, that one is left out. Each change also takes as long as the
nixie effect, 0.6 seconds for a flip or shift.

Some faces are left out: the one that you have chosen as the **Main Clock Face**, a countdown that is over, a count up that hasn't started, and a
value that the sensor doesn't know.

An automation can also show them [on cue](show-values.md).

## Countdown

**Countdown To** chooses between New Year, which starts again every year, and **Countdown Date**, a date and time of your choice.

| Time left | Tubes |
|---|---|
| 60 seconds or less | Minutes, seconds, hundredths of a second (**Countdown Hundredths**) |
| Less than 100 hours | Hours, minutes, seconds |
| Less than 100 days | Days, hours, minutes |
| More | Days, without dots |

To see New Year on the clock, choose "Countdown" as the **Main Clock Face** before midnight, and leave "Tubes" on. As a face that only
[takes turns](#taking-turns), the countdown can miss the moment.

### The last minute

At 60 seconds the tubes change from `00.01.01` to `00.59.99`: the minutes, the seconds and the hundredths. The minutes and seconds keep the
**Digit Effect**. The two tubes with the hundredths have none, because they change too fast. The last tube is only a blur.

**Countdown Hundredths** chooses when they start: "Last minute" (the default), "Last 10 minutes", "Last hour" or "Off".

### After zero

**Countdown End** chooses what comes at zero:

| Countdown End | Tubes |
|---|---|
| Count up for 10 minutes (the default), for 1 minute or for 1 hour | Go on without a stop and show how long ago it was: `00.00.00`, `00.00.01` and so on |
| Blinking zeros | `00.00.00`, blinking for a minute |

Counting up starts with the hundredths, for as long as they were there before zero, and then shows hours, minutes and seconds. An example with the
defaults, at New Year:

| Time | Tubes |
|---|---|
| 23:58:59 | `00.01.01` |
| 23:59:00 | `00.59.99` |
| 23:59:59 | `00.00.99` |
| 00:00:00 | `00.00.00` |
| 00:00:30 | `00.30.00` |
| 00:01:00 | `00.01.00`, now hours, minutes and seconds |
| 00:10:00 | The countdown to the next New Year |

After your own date the clock shows the time again.

### Nothing gets in the way

From a minute before zero to a minute after it, the clock doesn't start anything by itself that would cover the countdown. This is only for the
**Main Clock Face**:

- No other face takes its turn, and a turn that is still running ends.
- The **Nixie Effect** doesn't play.
- The [automatic cleaning](digit-cleaning.md#automatic-cleaning) doesn't start, and stops if it is running.
- The [states](status.md) aren't shown, e.g. a lost Wi-Fi.
- The clock doesn't [restart by itself](troubleshooting.md#the-clock-restarts-now-and-then).

What you or an automation start still goes first: a text, a timer, values on cue, or a digit cleaning by hand. The
[ambient effects](ambient-effects.md) go on, because they only change the light. Your automations can also still switch the tubes off.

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

## Date and sensor

**Date Format**, **Temperature Unit** and **Pressure Unit** choose how they are shown, also [on cue](show-values.md). The dots are lit with the date,
and dark with the other values.

The temperature is on the two tubes in the middle, the pressure and the humidity are on the right. For a temperature below 0 the clock shows
the time, because the tubes have no minus sign.

As the **Main Clock Face** they stay all the time, and a new value comes with the **Digit Effect**. They change rarely, which wears the tubes
unevenly: see [Digit cleaning](digit-cleaning.md).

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
