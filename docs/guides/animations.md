# Animations and effects

The settings are on the device "NixiePixel Effects" in Home Assistant. **Show Every** and the [values](#date-temperature-pressure-and-humidity)
are on "NixiePixel Values".

| Setting | When it plays |
|---|---|
| [Wake Animation, Sleep Animation](#switching-on-and-off) | When "Tubes" is switched on or off |
| [Digit Effect](#digit-effects) | Every time the time changes, on the digits that change |
| [Nixie Effect](#nixie-effects) | On the whole display, as often as **Show Every** says |
| [Dots Blink](#time-and-dots) | All the time, with the seconds |
| [Ambient Wave, Glints and Glitch](ambient-effects.md) | Now and then, only on the brightness |

## Switching on and off

**Wake Animation** plays when "Tubes" is switched on, **Sleep Animation** when it is switched off. Each sleep animation is the wake
animation backwards.

**Wake Animation** also brings the time in after the start of the clock and after its other [states](status.md), without **Wake Fade** then.

Two kinds of fades can be switched on and off, and combined:

- **Wake Fade** and **Sleep Fade** fade the brightness of the whole display meanwhile, with every animation. Without them and
  without an animation the tubes switch at once.
- **Wake Digit Fade** and **Sleep Digit Fade** fade each digit and dot when it appears or disappears. In "Count up", "Flip in sequence", "Flip staggered",
  "Slot machine", "Decode" and "Cathode order" all of them do that together. "None" doesn't change with them.

Which of them suit which animation: [Suggested fades](#suggested-fades).

The pictures are drawn by the code of the firmware, in real time and with the fade of each digit. They show the wake animation, the
time, and the sleep animation.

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

### Flip staggered

Like "Flip in sequence", but each tube takes 0.2 seconds, and the next one starts 0.08 seconds after it. So two or three of them flip at once.

![Animation "Flip staggered"](../images/animation-flip-staggered.svg)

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
The first tube stops after 0.65 seconds, the others follow from the left every 0.16 seconds. It takes 1.45 seconds. As a
sleep animation the last tube starts to roll first, and all of them go dark together at full speed.

![Animation "Slot machine"](../images/animation-slot-machine.svg)

While it plays, the time changes without the digit effect and the nixie effect, so that each tube stops at the right digit. If the second
changes meanwhile, the last tube rolls one digit further.

### Decode

Every tube shows random digits, a new one every 0.05 seconds. Then the tubes lock in on their own digit, one after the other in a
random order: the first one after 0.3 seconds, the last one after 0.9 seconds. The order and the digits are different every time.

![Animation "Decode"](../images/animation-decode.svg)

### Cathode order

The ten digits of a nixie tube are stacked behind each other. In this animation, the light moves through the depth of the tube: every
tube starts at the back with the 1 and goes to the front, until it reaches its digit. Each step takes 0.1 seconds, the whole animation
1 second. As a sleep animation the light goes to the back.

![Animation "Cathode order"](../images/animation-cathode-order.svg)

We use the order 6 5 2 4 8 0 3 7 9 1 from the front to the back. It is likely, but [not
proven](../development/effects.md#the-order-of-the-digits-in-the-tube).

As with "Slot machine", the time changes without the digit effect and the nixie effect meanwhile.

### Glints

The tubes and dots flash one after the other in no particular order, every 0.12 seconds, and sink to a dim glow. Then all of them get
bright together. It takes 2 seconds, and the order is different every time. As a sleep animation all of them get dim together, then each
one flashes a last time and goes dark.

![Animation "Glints"](../images/animation-glints.svg)

It fits the ambient effect [Glints](ambient-effects.md), which has the same kind of flashes while the time is shown. **Ambient Glints Speed** is only for
that one, the animation runs with **Animation Speed**.

### Suggested fades

All four fades are on by default, which is the softest look. **Wake Fade** then hides the start of most animations: it takes a second, and
in the first 0.4 seconds the tubes get less than a fifth of their light at 100 %. These settings show more of the animation. The ones for
"Flicker" as the wake animation are in use on the author's clock, the others are suggestions from the code of the firmware.

| Animation | Wake Fade | Wake Digit Fade | Why |
|---|---|---|---|
| None | On | No effect | It is the only fade there is |
| Roll | On or off | On | The digits roll longer than most of the fade takes. Off shows the start, too. |
| One by one, From the center, Slide in | Off | On | The first tubes would appear almost in the dark. Each digit still comes softly. |
| Count up, Flip in sequence, Flip staggered | Off | On | All tubes light up together within 0.3 seconds, instead of being dark for the first digits |
| One by one, flipping; From the center, flipping | Off | On, or off for clearer flips | The digit fade takes as long as the flip of the tube, so the flip starts dark |
| Slot machine | Off | On | Wake Fade would hide the fast start, and the first three tubes stop before it ends. With it off, you see the whole animation. |
| Decode | Off | On | Wake Fade would hide the random digits: the last tube locks in before it ends |
| Cathode order | Off | On, or off to see the 1 at the back | All tubes start with the same digits, and a fade over the whole second would hide them |
| Flicker | Off | Off | The first flashes have the full brightness. With the digit fade they start at 40 %, which is softer. |
| Glints | Off | On, or off for harder flashes | Wake Fade would hide the flashes: the last one starts before it ends. The digit fade only makes their start softer. |

The same goes for **Sleep Fade** and **Sleep Digit Fade**, only backwards: with Sleep Fade, the end of the animation is almost in the dark.

## While the clock runs

The pictures show effects at 100 % [speed](#speed), in real time.

### Digit effects

**Digit Effect** plays every time the time changes, or its format, on the digits that change. It starts early, so that the new digits
are there when the second changes and the dots light up. The pictures go from 9:59:57 to 10:00:01.

**Flip all** runs through 0-9 on all of them at once, for 0.5 seconds. The digits are a bit darker while they flip.

![Digit effect "Flip all"](../images/digit-effect-flip-all.svg)

**Flip in sequence**, the default, runs through 0-9 on one after the other, for 0.1 seconds each.

![Digit effect "Flip in sequence"](../images/digit-effect-flip-in-sequence.svg)

**Flip staggered** does the same, but the digits overlap: each one takes 0.2 seconds, and the next one starts 0.08 seconds after it. In most
seconds only one digit changes, so there it looks like a slower "Flip in sequence". You see the overlap from two digits on.

![Digit effect "Flip staggered"](../images/digit-effect-flip-staggered.svg)

**Fade**: the old digit fades out, then the new one fades in. It takes 0.4 seconds.

![Digit effect "Fade"](../images/digit-effect-fade.svg)

**Crossfade**: the old digit blends into the new one within 0.4 seconds, and the tube keeps its brightness.

![Digit effect "Crossfade"](../images/digit-effect-crossfade.svg)

**Glow**: the new digit appears with the second, with twice as much light as the others, and settles within 0.4 seconds. Above about 70
% of "Tubes" there is less and less room for that, and at 100 % the glow is not visible.

![Digit effect "Glow"](../images/digit-effect-glow.svg)

**Cathode order**: the light moves through the [depth of the tube](#cathode-order), from the old digit to the new one, and lights every
digit that lies between them for 0.05 seconds. How long it takes depends on the digits, 0.45 seconds at most. 5 and 6 are neighbours:
there is nothing between them, so the digit just switches. The same goes for 9 to 1. All tubes get to their new digit together. On a
tube that was dark the light comes from the back, and on one that gets dark it goes there.

![Digit effect "Cathode order"](../images/digit-effect-cathode-order.svg)

**Odometer**: like the counter of an old car. When a digit carries, from 9 to 0 or from 5 to 0, it spins once through all digits within
0.4 seconds. If several digits carry, the right one starts, and the others follow 0.04 seconds later each. All other digits blend like
with "Crossfade". So you see the spin of one digit every ten seconds, of two at the full minute, and of all six at midnight. With a
countdown or the timer, the digits spin the other way.

![Digit effect "Odometer"](../images/digit-effect-odometer.svg)

### Nixie effects

**Nixie Effect** plays on the whole display, as often as **Show Every** says, when values come and go, and when you choose another
clock face. If the time or the clock face stays on the tubes, the digits go on changing with the digit effect meanwhile.

**Shift left** and **Shift right** shift the digits out and in again, with one dark tube in between. They take 0.6 seconds.

![Nixie effect "Shift left"](../images/nixie-effect-shift-left.svg)

![Nixie effect "Shift right"](../images/nixie-effect-shift-right.svg)

**Flip all**, **Flip in sequence** and **Flip staggered** do the same as the digit effects, on every tube. They take 0.5, 0.6 and 0.6 seconds.

![Nixie effect "Flip all"](../images/nixie-effect-flip-all.svg)

![Nixie effect "Flip in sequence"](../images/nixie-effect-flip-in-sequence.svg)

![Nixie effect "Flip staggered"](../images/nixie-effect-flip-staggered.svg)

**Fade**: all digits fade out and in again, for 0.4 seconds.

![Nixie effect "Fade"](../images/nixie-effect-fade.svg)

**Crossfade** is only visible when something else appears, like the date in this picture.

![Nixie effect "Crossfade"](../images/nixie-effect-crossfade.svg)

**Decode**: every tube shows random digits, and they lock in one after the other in a random order, like in the [animation](#decode).
It takes 0.9 seconds. Tubes that are dark before and after it stay dark.

![Nixie effect "Decode"](../images/nixie-effect-decode.svg)

**Rubber band**: the digits leave to the right, the right one first, and the gaps between them get longer. After a moment in which all
tubes are dark they come in from the left and close up again. It takes 0.84 seconds.

![Nixie effect "Rubber band"](../images/nixie-effect-rubber-band.svg)

### Fades in the dark

A tube can't get darker than with the shortest pulse that lights it. In a fade that is **Fade Minimum Pulse** (on the device "NixiePixel
Brightness"). With a very dark display the fades are therefore less visible.

At 100 % speed, the flips and shifts have the timings of the original firmware, except "Flip staggered", which it doesn't have.

### Suggested settings

The default, "Flip in sequence" without a nixie effect, needs no other settings. For the other effects, these are suggestions from
the code of the firmware:

| Effect | Goes well with | Why |
|---|---|---|
| Digit Effect "Flip all" | **Time Format** "hh:mm", or a higher [Effect Speed](#speed) | With the seconds, the last digit flips every second |
| Digit Effect "Glow" | "Tubes" at 70 % or less | The new digit can then get about twice as much light |
| Digit Effect "Cathode order" | **Dots Blink** "Pendulum", or "hh:mm" for a rare effect | The last digit moves almost every second. With "hh:mm" it is a surprise once a minute. |
| Digit Effect "Odometer" | **Effect Speed** at 60 % or more | At midnight all six digits spin, which is then done within the second |
| "Fade", "Crossfade", "Odometer" | **Fade Minimum Pulse** at 30 µs, the default | With a longer pulse, the fades are less visible in the dark. At 100 µs and a low brightness, "Crossfade" only switches. |
| Nixie Effect "Crossfade" | At least one value, like **Show Date** | While only the time is shown, there is nothing to blend into |
| Nixie Effect "Decode" | Wake Animation "Decode", or values like **Show Date** | The time disappears for a second. With a value it has a reason. |
| Nixie Effect "Rubber band" | **Show Every** 1 minute or longer | It moves the most of all effects |

## Speed

- **Animation Speed**, from 25 to 200 %: the wake and sleep animations. At 50 % they take twice as long. **Wake Fade** keeps its own length:
  1 second, or the `transition` of the action `light.turn_on`. **Sleep Fade** is always as long as the animation.
- **Effect Speed**, from 50 to 200 %: the digit effect and the nixie effect. For the flips, 100 % means 10 ms for each digit "in sequence",
  20 ms "staggered" and 50 ms with "Flip all". A slow digit effect on many digits may not end within the second. It then jumps to its end.
  The slowest speed for "Odometer" is an example: at 50 % it doesn't fit when four or more digits carry, like at a full hour.

100 % is a good start for both. Suggestions for other values:

- To keep **Wake Fade** and still see more of the animation, set **Animation Speed** to 50 %. Most animations then go on for at least
  0.6 seconds after the fade. "From the center, flipping" is too short for that.
- For more suspense with "Slot machine", try 75 %: it then takes 2 seconds, and you see more of the slowdown.
- With "Flip in sequence" or "Flip staggered" as the digit effect, keep **Effect Speed** at 60 % or more: even six digits are then done within the second.
- With "Flip all" and the seconds on the tubes, try 200 %. The last digit flips for half of every second at 100 %, for a quarter at 200 %,
  and without a pause at 50 %.

## Time and dots

- **Time Format** (on the device "NixiePixel"): `hh:mm:ss`, or `hh:mm` on the first four tubes. The last two tubes and the dot before
  them are dark then. The timer always has its seconds.
- **Leading Zero** (on the device "NixiePixel"): whether it is 09:05 or 9:05. Without the zero the first tube is dark until 10. By default that is
  so with 12 hours, and not with 24.
- **Dots Blink**: whether the dots light up every 2 seconds, every second, always or never. "Pendulum" swings the light between the two
  dots: the left one is lit in the even seconds, the right one in the odd ones. It goes on during the wake and
  sleep animations. With "hh:mm" the right dot stays dark, so the left one lights up every 2 seconds.
  "Blip" lights up both dots for 0.1 seconds, exactly when the second changes.
- **Dots Blink Duration**: how long they stay lit from the change of the second, from 50 to 1000 ms. 1000 ms are the whole second, so
  with "Every second" they are always on. Choose 500 ms for an even blinking then. "Every 2 seconds" (the default) already blinks evenly
  with 1000 ms. "Pendulum" swings without a gap with 1000 ms. With less, both dots are dark for a moment between two swings.
  "Blip" doesn't use it.
- **Dots Fade In**, **Dots Fade Out**: whether blinking dots get bright and dark softly, also with "Pendulum": with both
  off, the light jumps between the dots. Both are on by default. Like the digit effects, a fade starts early and ends when the dots would switch
  without it: the fade in with the second, the fade out with the end of **Dots Blink Duration**. So the dots and the digits finish together.
  "Blip" only has the fade out, and only after its flash, so that it stays exact.
- **Dots Fade Length**: how long each of these fades takes, from 25 to 200 % of the time in which the **Digit Effect** brings in a new
  digit. With 100 %, the default, the dots light up together with the new digit, also with another **Effect Speed**. A fade is shorter if
  the dots aren't lit or dark for that long, and the other one then too. For long fades, choose a longer **Dots Blink Duration**.

| Digit Effect | A fade at 100 % |
|---|---|
| Flip in sequence | 0.1 seconds, like one digit. If more digits change, they start before the dots. |
| Flip staggered | 0.2 seconds, like one digit |
| Flip all | 0.5 seconds |
| Fade, Crossfade, Odometer | 0.2 seconds: the second half, in which the new digit is brighter than the old one |
| Cathode order | 0.15 seconds, about the average of the last digit |
| None, Glow | 0.1 seconds at every **Effect Speed**: the digits change at once |

Divide the other ones by the **Effect Speed**: at 50 % they take twice as long.

![Dots "Pendulum" with both fades](../images/dots-pendulum.svg)

The timer, the date and a text have their own dots. The [clock faces](clock-faces.md) too, unless you choose a mode with **Clock Face Dots**.
**Dots Blink Duration** and the fades above then apply to them as well.

## Date, temperature, pressure and humidity

**Show Date** (as DD.MM.YY or MM.DD.YY), **Show Temperature** (in °C or °F), **Show Pressure** (in mbar, mmHg or inHg) and **Show
Humidity** show the values for 2 seconds each, in this order, as often as **Show Every** says. They come and go with the nixie effect.
The dots are lit with the date, and dark with the other values.

The [clock faces](clock-faces.md#taking-turns) that you switch on come at the end, one of them each time, for 6 seconds or your **Clock Face
Duration**.

The more you show, the longer **Show Every** should be. All four values and a face hide the time for about 17 seconds with a flip or
shift as the nixie effect, and for about 19 seconds with "Decode" or "Rubber band". The default of 1 minute is fine for one or two
values, 5 minutes are a better choice for all of them.

An automation can also show them [on cue](show-values.md).

The temperature is on the two tubes in the middle, the pressure and the humidity are on the right. A temperature below 0 is left out,
because the tubes have no minus sign.
