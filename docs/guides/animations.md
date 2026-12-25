# Animations and effects

All settings are on the device "NixiePixel Effects" in Home Assistant.

## Switching on and off

**Wake Animation** plays when "Tubes" is switched on, **Sleep Animation** when it is switched off. Each sleep animation is the wake
animation backwards.

**Wake Animation** also brings the time in after the start of the clock and after its other [states](status.md), without **Wake Fade** then.

Two kinds of fades can be switched on and off, and combined:

- **Wake Fade** and **Sleep Fade** fade the brightness of the whole display meanwhile, with every animation. Without them and
  without an animation the tubes switch at once.
- **Wake Digit Fade** and **Sleep Digit Fade** fade each digit and dot when it appears or disappears. In "Count up", "Flip in sequence"
  and "Slot machine" all of them do that together. "None" doesn't change with them.

Which of them suit which animation: [Suggested fades](#suggested-fades).

The pictures are drawn by the code of the firmware, in real time and with the fade of each digit. They show the wake animation, the time, and
the sleep animation.

### Roll

The tubes start from the left, roll through the digits and settle in the same order.

![Animation "Roll"](../images/animation-roll.svg)

### One by one

The tubes and dots appear from the left.

![Animation "One by one"](../images/animation-one-by-one.svg)

### From the center

The tubes appear in pairs from the center, with the dots as a step of their own. As a sleep animation it is called "To the center".

![Animation "From the center"](../images/animation-center.svg)

### Count up

Every tube counts from 0 to its digit. As a sleep animation it is called "Count down".

![Animation "Count up"](../images/animation-count.svg)

### Slide in

The digits come in from the right. As a sleep animation it is called "Slide out".

![Animation "Slide in"](../images/animation-slide.svg)

### Flip in sequence

All tubes light up, and then one after the other runs through 0-9.

![Animation "Flip in sequence"](../images/animation-flip-in-sequence.svg)

### One by one, flipping

Like "One by one", and each tube runs through 0-9 when it appears. The default for both.

![Animation "One by one, flipping"](../images/animation-one-by-one-flipping.svg)

### From the center, flipping

Like "From the center", and each pair runs through 0-9 when it appears. As a sleep animation it is called "To the center, flipping".

![Animation "From the center, flipping"](../images/animation-center-flipping.svg)

### Flicker

The tubes ignite in no particular order, and flicker until they are stable, like old neon tubes. It is different every
time: the order, how long each tube takes, and the flickering itself.

![Animation "Flicker"](../images/animation-flicker.svg)

### Slot machine

All tubes roll through the digits at once, fast at first. Each one slows down until you can read the single digits, and stops at its own.
The first tube stops after 1 second, the others follow from the left every 0.2 seconds. With 2 seconds it is the longest animation. As a
sleep animation the last tube starts to roll first, and all of them go dark together at full speed.

![Animation "Slot machine"](../images/animation-slot-machine.svg)

While it plays, the time changes without the digit effect and the nixie effect, so that each tube stops at the right digit. If the second
changes meanwhile, the last tube rolls one digit further.

### Suggested fades

All four fades are on by default, which is the softest look. **Wake Fade** then hides the start of most animations: it takes a second, and
in the first 0.4 seconds the tubes get less than a fifth of their light at 100 %. These settings show more of the animation. The ones for
"Flicker" as the wake animation are in use on the author's clock, the others are suggestions from the code of the firmware.

| Animation | Wake Fade | Wake Digit Fade | Why |
|---|---|---|---|
| None | On | No effect | It is the only fade there is |
| Roll | On or off | On | The digits roll longer than most of the fade takes. Off shows the start, too. |
| One by one, From the center, Slide in | Off | On | The first tubes would appear almost in the dark. Each digit still comes softly. |
| Count up, Flip in sequence | Off | On | All tubes light up together within 0.3 seconds, instead of being dark for the first digits |
| One by one, flipping; From the center, flipping | Off | On, or off for clearer flips | The digit fade takes as long as the flip of the tube, so the flip starts dark |
| Slot machine | Off | On | Wake Fade would hide the fast start, but every tube stops after its end. With it off, you see the whole animation. |
| Flicker | Off | Off | The first flashes have the full brightness. With the digit fade they start at 40 %, which is softer. |

The same goes for **Sleep Fade** and **Sleep Digit Fade**, only backwards: with Sleep Fade, the end of the animation is almost in the dark.

## While the clock runs

- **Digit Effect** plays every time the time changes, or its format, on the digits that change. "Flip all" runs through 0-9 on all
  of them at once, "Flip in sequence" (the default) on one after the other. It starts early, so that the new digits are there when
  the second changes and the dots light up. "Glow" is only available here: the new digit appears with the second, with twice as much
  light as the others, and settles. Above about 70 % of "Tubes" there is less and less room for that, and at 100 % the glow is not
  visible.
- **Nixie Effect** plays on the whole display, as often as **Show Every** says, and when you choose another clock face. It can also
  shift the digits out to the left or right. If the time or the clock face stays on the tubes, the digits go on changing with the
  digit effect meanwhile. "Crossfade" is then only visible when something else appears, like the date.

Digits are a bit darker while they flip.

Both can also fade, for 0.4 seconds:

- **Fade**: the old digit fades out, then the new one fades in.
- **Crossfade**: the old digit blends into the new one, and the tube keeps its brightness.

A tube can't get darker than with the shortest pulse that lights it. In a fade that is **Fade Minimum Pulse** (on the device "NixiePixel
Brightness"). With a very dark display the fades are therefore less visible.

At 100 % speed, the flips and shifts have the timings of the original firmware.

### Suggested settings

The default, "Flip in sequence" without a nixie effect, needs no other settings. For the other effects, these are suggestions from
the code of the firmware:

| Effect | Goes well with | Why |
|---|---|---|
| Digit Effect "Flip all" | **Time Format** "hh:mm", or a higher [Effect Speed](#speed) | With the seconds, the last digit flips every second |
| Digit Effect "Glow" | "Tubes" at 70 % or less | The new digit can then get about twice as much light |
| "Fade", "Crossfade" | **Fade Minimum Pulse** at 30 µs, the default | With a longer pulse, the fades are less visible in the dark. At 100 µs and a low brightness, "Crossfade" only switches. |
| Nixie Effect "Crossfade" | At least one value, like **Show Date** | While only the time is shown, there is nothing to blend into |

## Speed

- **Animation Speed**, from 25 to 200 %: the wake and sleep animations. At 50 % they take twice as long. **Wake Fade** keeps its own length:
  1 second, or the `transition` of the action `light.turn_on`. **Sleep Fade** is always as long as the animation.
- **Effect Speed**, from 50 to 200 %: the digit effect and the nixie effect. For the flips, 100 % means 10 ms for each digit "in sequence"
  and 50 ms with "Flip all". A slow digit effect on many digits may not end within the second. It then jumps to its end.

100 % is a good start for both. Suggestions for other values:

- To keep **Wake Fade** and still see more of the animation, set **Animation Speed** to 50 %. Most animations then go on for at least
  0.6 seconds after the fade. "From the center, flipping" is too short for that.
- "Slot machine" takes 2 seconds at 100 %. If that is too long for you, try 130 to 150 %. The faster it is, the less you see of the slowdown.
- With "Flip in sequence" as the digit effect, keep **Effect Speed** at 60 % or more: even six digits are then done within the second.
- With "Flip all" and the seconds on the tubes, try 200 %. The last digit flips for half of every second at 100 %, for a quarter at 200 %,
  and without a pause at 50 %.

## Time and dots

- **Time Format** (on the device "NixiePixel"): "hh:mm:ss", or "hh:mm" on the first four tubes. The last two tubes and the dot before
  them are dark then. The timer always has its seconds.
- **Dots Blink**: whether the dots light up every 2 seconds, every second, always or never.
- **Dots Blink Duration**: how long they stay lit from the change of the second, from 50 to 1000 ms. 1000 ms are the whole second, so
  with "Every second" they are always on. Choose 500 ms for an even blinking then. "Every 2 seconds" (the default) already blinks evenly
  with 1000 ms.

The timer, the date, the [clock faces](clock-faces.md) and a text have their own dots.

## Date, temperature, pressure and humidity

**Show Date** (as DD.MM.YY or MM.DD.YY), **Show Temperature** (in °C or °F), **Show Pressure** (in mbar, mmHg or inHg) and **Show Humidity** show the values for 2 seconds
each, in this order, as often as **Show Every** says. They come and go with the nixie effect. The dots are lit with the date, and dark with
the other values.

**Show Extra Face** adds one of the [clock faces](clock-faces.md) at the end, for 6 seconds.

The more you show, the longer **Show Every** should be. All four values and a face hide the time for about 17 seconds with a flip or shift
as the nixie effect. The default of 1 minute is fine for one or two values, 5 minutes are a better choice for all of them.

An automation can also show them [on cue](show-values.md).

The temperature is on the two tubes in the middle, the pressure and the humidity are on the right. A temperature below 0 is left out,
because the tubes have no minus sign.
