# Ambient effects

Now and then something happens to the light of the tubes: a wave, a sparkle, or a flicker. The digits stay the same, so you can always
read the time.

There is a switch for each of them on the device "NixiePixel Effects". The first three are on at first, and you can combine them as you like.
These show their effect as soon as you turn them on, so you see at once what it does.

| Switch | What it does | How often |
|---|---|---|
| **Ambient Wave** | A pulse runs over the tubes, from left to right or in another [direction](#ambient-wave). Each tube gets darker, then brighter, then normal. 1.7 seconds. | About every 30 seconds |
| **Ambient Glints** | A sparkle over 3 to 5 tubes: one after the other gets brighter and settles. About 3 seconds. | About every 30 seconds |
| **Ambient Glitch** | 2 or 3 tubes flicker like from a bad contact, staggered at random. 0.9 to 2.6 seconds. | About every 3 minutes |
| **Ambient Candle** | Every tube and dot burns like a candle, and drafts run over the row. See [Ambient Candle](#ambient-candle). | All the time, off at first |
| **Ambient Geiger** | Single tubes flash like the clicks of a Geiger counter. See [Ambient Geiger](#ambient-geiger). | All the time, 60 times per minute at random, off at first |

These are the lengths at the default speeds. The times and the tubes are random. **Ambient Wave Speed**, **Ambient Glints Speed** and **Ambient Glitch Speed** set how fast each of
them plays, see [Speed](#speed). How often each one comes is up to you, too: see [Interval](#interval).

The pictures are drawn by the code of the firmware, in real time. They show the effects much more often than the clock does.

## Ambient Wave

Each tube goes down to 40 % of its light and then up to 200 %, for 0.4 seconds in total. The next tube begins 0.12 seconds later.

**Ambient Wave Direction** sets where it runs: "Left to right", "Right to left", "From the center" or "To the center". The last two are
two waves at once, one on each side, with 0.2 seconds from tube to tube. A new direction plays the wave once, like a new [speed](#speed).

![A wave of darker and brighter light runs over the tubes](../images/ambient-wave.svg)

![Two waves run from the center to both sides](../images/ambient-wave-from-center.svg)

## Ambient Glints

Each tube goes up to twice as much light within 0.08 seconds and settles in 0.6 seconds. The next one begins 0.12 seconds after it, in no
order. Without room for more light, the tubes go down to 30 % instead.

![Some tubes get brighter one after the other, and settle](../images/ambient-glints.svg)

## Ambient Glitch

A tube goes on and off for 0.5 to 0.9 seconds. Another one begins 0.2 to 0.6 seconds after it, and sometimes a third one. So they often
overlap, and it is different every time. A tube shows the right digit or nothing, never a wrong digit.

![Some tubes flicker, one shortly after the other](../images/ambient-glitch.svg)

## Ambient Candle

The tubes and the dots are a row of eight candles in the same room. In still air a flame burns steadily, and its light only drifts slowly. When
a draft comes, each flame ducks, wavers for a few seconds, and rises again. Now and then a single one wavers alone. All of it is slow and
soft: a fast flicker looks like a bad contact in a nixie tube.

Every draft is different. It comes from one of these, each as often as the others:

- from the left or from the right: it gets to one flame after the other, in 0.6 to 1.8 seconds, and is a bit weaker at the end
- from the front: all flames duck at the same time
- at one place, in the middle or anywhere else: it spreads from there to both sides like a curtain, and gets weaker on its way

**Ambient Candle Intensity** is how far the light moves, 80 % by default. At 20 % it is easy to miss, at 100 % a draft nearly blows the flames
out, and at 0 % nothing moves.

**Ambient Candle Draft** is how often a draft comes: never at 0 %, about every 10 seconds at 25 % (the default), and about every 4 seconds at
100 %.

![A draft runs over the tubes and dots from the left, and a later one from the front makes all of them duck at the same time](../images/ambient-candle.svg)

The tubes are darker with it: on average they have about 70 % of their light at 50 % intensity, 60 % at 80 %, and about half of it at 100 %. On a very dark display
the flames move a bit less, because no digit gets less light than **Fade Minimum Pulse** allows. If the digits look uneven in a draft then, set
that to a longer pulse. For the look, switch the **Backlight** off or give it a steady, warm color.

## Ambient Geiger

A tube is brighter at once and settles in 0.35 seconds. Every moment has the same chance of a click, like in radioactive decay, so
there are sometimes three in a row and then nothing for long. The chance comes from the noise of the chip, see
[Where the random numbers come from](clock-faces.md#where-the-random-numbers-come-from). The clock doesn't measure any radiation.

**Ambient Geiger Rate** is how many clicks per minute there are on average, from 1 to 600. The default is 60, about one per second, so that you
see at once what it does. For a click now and then set it to 10 or 20. A tube needs room for the flash: above about
80 % of "Tubes" it gets darker instead.

**Ambient Geiger Intensity** is how bright the flashes are. At 100 %, the default, a tube gets up to twice as bright. Lower values tone
it down, and at 0 % you see nothing.

![Single tubes flash at random times](../images/ambient-geiger.svg)

## Speed

There is a speed for the wave, the glints and the glitch, from 25 to 200 %. At 50 % it takes twice as long as at 100 %. The defaults are 60 % for the wave, 35 % for
the glints and 80 % for the glitch. The times under each effect above, and the pictures, are those at 100 %. The speed doesn't change how
often it comes.

A new speed plays the effect once right away, even if its switch is off. So you can try out what you like. During one of the
[times when they wait](#when-they-play) you don't see it.

## Interval

**Ambient Wave Interval**, **Ambient Glints Interval** and **Ambient Glitch Interval** set how often each one comes, from every 20 seconds
to once an hour. It is an average: with 30 seconds, the next one comes after 15 to 45 seconds. The defaults are 30 seconds for the wave and
the glints, and 180 seconds for the glitch. A new interval doesn't play the effect.

After each effect there are at least 5 seconds of rest, whichever one comes next. An effect that is due meanwhile waits, and the one that
has waited the longest comes first. So with short intervals for all three they come a bit less often than you set, but none is left out.

The candle and the Geiger counter have their own settings instead, see above.

## Suggested settings

| | Setting | Why |
|---|---|---|
| "Tubes" | 70 % or less | A tube can only get brighter if there is room for it. At 70 % there is room for twice as much light. Above about 80 % the glints get darker instead of brighter, and at 100 % the wave only gets darker. |
| **Fade Minimum Pulse** | 30 µs, the default | It is also the limit for the dark part of the wave, and for glints that get darker. With 100 µs and a very dark display they can't get darker. The glitch always can. |
| A rare surprise | All intervals at 600 seconds or more | You see one of them every few minutes |
| A calm look | Only the wave | It is soft, and you know what comes |
| An old, tired look | Glints and glitch, with the wake animation "Flicker" | All of them look like old neon tubes |
| A sparkling look | Glints, with the wake and sleep animation "Glints" | The same flashes when the tubes go on and off |
| Candlelight | Only the candle, with a draft of 10 to 30 % and an intensity of 50 to 80 % | The other effects are too fast for a flame |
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

The candle goes on in all of them, except during a digit cleaning and **Calibration**: a flame that stops looks wrong. The Geiger counter waits
like the others, and also while one of them plays.

What would have come in such a time is left out, and the next one comes after a new random time. So nothing piles up: after a night
with dark tubes, or a restart, the first one comes after some seconds or minutes. If you turn a switch on or change a speed in such a
time, it doesn't show its effect at once either.

Only one of the wave, the glints and the glitch plays at a time, with a [rest](#interval) after it and after everything in the list above. What you want to see now, with a switch
or a new speed, comes without the rest. They have their own [speeds](#speed): **Effect Speed** and **Animation Speed** don't change them.

## Good to know

- The wave, the glints and the glitch hardly matter for the [wear](tube-lifetime.md): together they change it by less than 1 %. The candle
  makes it a bit less. The wear sensors count the light as it
  really is.
- The switches, speeds and intervals keep their state over restarts and updates.
- A tube flickers although **Ambient Glitch** and **Ambient Glints** are off? See
  [Troubleshooting](troubleshooting.md#a-tube-flickers-now-and-then).

Why the rules are like this: [Effects](../development/effects.md#ambient-effects).
