# Ambient effects

Now and then something happens to the light of the tubes: a wave, a glint, or a flicker. The digits stay the same, so you can always
read the time.

There is a switch for each of them on the device "NixiePixel Effects". All are off at first, and you can combine them as you like. A
switch shows its effect as soon as you turn it on, so you see at once what it does.

| Switch | What it does | How often |
|---|---|---|
| **Ambient Wave** | A pulse runs over the tubes from left to right. Each tube gets darker, then brighter, then normal. 1 second. | Every 20 to 40 seconds |
| **Ambient Glints** | One tube jumps to more or less light, like in a power spike or drop, and settles. 0.2 to 0.4 seconds. | Every 5 to 20 seconds |
| **Ambient Glitch** | One tube flickers like a bad contact. 0.4 to 0.7 seconds. | Every 1 to 5 minutes |

The times, the tubes and the kind of glint are random.

The pictures are drawn by the code of the firmware, in real time. They show the effects much more often than the clock does.

## Ambient Wave

Each tube goes down to 40 % of its light and then up to 200 %, for 0.4 seconds in total. The next tube begins 0.12 seconds later.

![A wave of darker and brighter light runs over the tubes](../images/ambient-wave.svg)

## Ambient Glints

One of the lit tubes jumps to twice as much light, or to 30 % of it.

![Single tubes get darker or brighter for a moment](../images/ambient-glints.svg)

## Ambient Glitch

One of the lit tubes goes on and off a few times. It shows the right digit or nothing, never a wrong digit.

![A single tube flickers](../images/ambient-glitch.svg)

## Suggested settings

| | Setting | Why |
|---|---|---|
| "Tubes" | 70 % or less | A tube can only get brighter if there is room for it. At 70 % there is room for twice as much light. Above about 80 % glints only get darker, and at 100 % the wave does, too. |
| **Fade Minimum Pulse** | 30 µs, the default | It is also the limit for the dark part of the wave and the glints. With 100 µs and a very dark display they can't get darker. The glitch always can. |
| A calm look | Only the wave | It is soft, and you know what comes |
| An old, tired look | Glints and glitch, with the wake animation "Flicker" | All of them look like old neon tubes |
| In a bedroom | All off | A tube that gets brighter in the dark is hard to ignore |

These are suggestions from the code of the firmware.

## When they play

They play over the time, the [clock faces](clock-faces.md), the values, a [text](show-text.md) and the [timer](timer.md). The digit
effect goes on meanwhile, and the dots stay as they are.

They wait while there is something else to see, and one that is running ends then:

- while the tubes are off, wake up or fall asleep, and while their brightness changes
- during a nixie effect
- while the zeros blink at the end of the timer or of a countdown
- during a [digit cleaning](digit-cleaning.md) and **Calibration**
- while the clock shows its [state](status.md)

What would have come in such a time is left out, and the next one comes after a new random time. So nothing piles up: after a night
with dark tubes, or a restart, the first one comes after some seconds or minutes. If you turn a switch on in such a time, it doesn't
show its effect at once either.

Only one plays at a time. **Effect Speed** and **Animation Speed** don't change them.

## Good to know

- They hardly matter for the [wear](tube-lifetime.md): together they change it by less than 1 %. The wear sensors count the light as it
  really is.
- The switches keep their state over restarts and updates.
- A tube flickers although **Ambient Glitch** and **Ambient Glints** are off? See
  [Troubleshooting](troubleshooting.md#a-tube-flickers-now-and-then).

Why the rules are like this: [Effects](../development/effects.md#ambient-effects).
