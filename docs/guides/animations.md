# Animations and effects

All settings are on the device "NixiePixel Effects" in Home Assistant.

## Switching on and off

**Wake Animation** plays when "Tubes" is switched on, **Sleep Animation** when it is switched off. Each sleep animation is the wake
animation backwards. The dots appear together with the tubes next to them.

**Wake Fade** and **Sleep Fade** fade the brightness meanwhile, with every animation. Without a fade and an animation the tubes
switch at once.

The pictures are drawn by the code of the firmware, in real time and without a fade. They show the wake animation, the time, and
the sleep animation.

### Roll

The tubes start from the left, roll through the digits and settle in the same order.

![Animation "Roll"](../images/animation-roll.svg)

### One by one

The tubes appear from the left.

![Animation "One by one"](../images/animation-one-by-one.svg)

### From the center

The tubes appear in pairs from the center. As a sleep animation it is called "To the center".

![Animation "From the center"](../images/animation-center.svg)

### Count up

Every tube counts from 0 to its digit. As a sleep animation it is called "Count down".

![Animation "Count up"](../images/animation-count.svg)

### Slide in

The digits come in from the right. As a sleep animation it is called "Slide out".

![Animation "Slide in"](../images/animation-slide.svg)

### Flip in sequence

All tubes are lit, and one after the other runs through 0-9.

![Animation "Flip in sequence"](../images/animation-flip-in-sequence.svg)

### One by one, flipping

Like "One by one", and each tube runs through 0-9 when it appears. The default for both.

![Animation "One by one, flipping"](../images/animation-one-by-one-flipping.svg)

### From the center, flipping

Like "From the center", and each pair runs through 0-9 when it appears. As a sleep animation it is called "To the center, flipping".

![Animation "From the center, flipping"](../images/animation-center-flipping.svg)

## While the clock runs

- **Digit Effect** plays every time the time changes, on the digits that change. "Flip all" runs through 0-9 on all of them at once,
  "Flip in sequence" (the default) on one after the other.
- **Nixie Effect** plays on the whole display, as often as **Show Every** says. It can also shift the digits out to the left or right.

Both can also fade, for 0.4 seconds:

- **Fade**: the old digit fades out, then the new one fades in.
- **Crossfade**: the old digit blends into the new one, and the tube keeps its brightness.

With a very dark display the fades turn into a short step, because a tube can't get darker than its lowest brightness.

The flips and shifts have the timings of the original firmware.

## Date, temperature, pressure and humidity

**Show Date** (as DD.MM.YY or MM.DD.YY), **Show Temperature** (in °C or °F), **Show Pressure** (in mbar, mmHg or inHg) and **Show Humidity** show the values for 2 seconds
each, in this order, as often as **Show Every** says. They come and go with the nixie effect. The dots are lit with the date, and dark with
the other values.

The temperature is on the two tubes in the middle, the pressure and the humidity are on the right. A temperature below 0 is left out,
because the tubes have no minus sign.
