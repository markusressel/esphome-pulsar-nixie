# Animations and effects

All settings are on the device "NixiePixel Effects" in Home Assistant.

## Switching on and off

**Wake Animation** plays when "Tubes" is switched on, **Sleep Animation** when it is switched off. Each sleep animation is the wake
animation backwards.

Two kinds of fades can be switched on and off, and combined:

- **Wake Fade** and **Sleep Fade** fade the brightness of the whole display meanwhile, with every animation. Without them and
  without an animation the tubes switch at once.
- **Wake Digit Fade** and **Sleep Digit Fade** fade each digit and dot when it appears or disappears. In "Count up" and "Flip in sequence"
  all of them do that together. "None" doesn't change with them.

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

## Speed

- **Animation Speed**, from 25 to 200 %: the wake and sleep animations. At 50 % they take twice as long. **Wake Fade** keeps its own length.
- **Effect Speed**, from 50 to 200 %: the digit effect and the nixie effect. For the flips, 100 % means 10 ms for each digit "in sequence"
  and 50 ms with "Flip all". A slow digit effect on many digits may not end within the second. It then jumps to its end.

## Time and dots

- **Time Format** (on the device "NixiePixel"): "hh:mm:ss", or "hh:mm" on the first four tubes. The last two tubes and the dot before
  them are dark then. The timer always has its seconds.
- **Dots Blink**: whether the dots light up every 2 seconds, every second, always or never.
- **Dots Blink Duration**: how long they stay lit from the change of the second, from 50 to 1000 ms. 1000 ms are the whole second, so
  with "Every second" they are always on.

The timer, the date, the [clock faces](clock-faces.md) and a text have their own dots.

## Date, temperature, pressure and humidity

**Show Date** (as DD.MM.YY or MM.DD.YY), **Show Temperature** (in °C or °F), **Show Pressure** (in mbar, mmHg or inHg) and **Show Humidity** show the values for 2 seconds
each, in this order, as often as **Show Every** says. They come and go with the nixie effect. The dots are lit with the date, and dark with
the other values.

**Show Extra Face** adds one of the [clock faces](clock-faces.md) at the end, for 6 seconds.

An automation can also show them [on cue](show-values.md).

The temperature is on the two tubes in the middle, the pressure and the humidity are on the right. A temperature below 0 is left out,
because the tubes have no minus sign.
