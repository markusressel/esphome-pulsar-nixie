# Entities

Home Assistant can't show descriptions next to entities, so they are here. The clock appears as seven devices, which group
the entities.

## NixiePixel

- **Tubes**: on, off and brightness. A change of the brightness fades.
- **Backlight**: the LEDs behind the tubes.
- **Temperature**, **Humidity**, **Pressure**: measured by the sensor in the clock.
- **Hour Format**: 24 h or 12 h. With 12 h, midnight and noon are 12.
- **Leading Zero**: whether the hours before 10 start with a 0. "Automatic" (the default) shows it with 24 h (09:05) and leaves it out with 12 h
  (9:05). "Show" and "Hide" are for both. Only the time changes, not the clock faces, the values or the timer.
- **Time Format**: with or without the seconds.
- **Main Clock Face**: what the clock shows instead of the time, see [Clock faces](../guides/clock-faces.md). Their settings are on
  [NixiePixel Clock Faces](#nixiepixel-clock-faces).
- **Hour Beep**: a beep at every full hour, off by default. It also beeps at night, unless an automation switches it off.
- **Hour Beep Duration**, **Hour Beep Pitch**, **Hour Beep Volume**: 50 ms, 1200 Hz and 25 % by default, a short and quiet tick.
  The original firmware beeps with 500 ms, 3000 Hz and 100 %. A new value plays the beep once, but only if **Hour Beep** is on. The alarm of
  the timer has its own settings.
- **Status Display**: whether the tubes show when the clock starts, waits for the Wi-Fi or waits for Home Assistant, see
  [States](../guides/status.md). On by default. Off, they show the time or stay dark.
- **Restart**: restarts the clock.
- **Status**: whether the clock is connected to Home Assistant.
- **Wi-Fi Signal**, **Wi-Fi Network**, **Wi-Fi BSSID** (which access point), **IP Address**: the current connection.
- **Wi-Fi Disconnects**: how often the Wi-Fi was lost since the last start.
- **Uptime**, **Reset Reason**: when or how long ago the clock started, and why.
- **Chip Temperature**, **Free Memory**, **Lowest Free Memory** (since the start), **Largest Free Memory Block**, **Loop Time**
  (the longest pass of the main loop), **Firmware**: to find problems of the firmware.

## NixiePixel Effects

- **Wake Animation**, **Sleep Animation**: what the digits and dots do when "Tubes" is switched on or off. Each sleep animation is the
  wake animation backwards. With "flipping", each tube runs through 0-9 when it appears or before it goes dark. With "Slot machine",
  all tubes roll fast, slow down and stop at their digit one after the other. With "Decode", random digits lock in one after the other. With "Cathode
  order", the light moves from the back of the tubes to their digit. With "Glints", the tubes flash in no order, and get bright together.
- **Wake Fade**, **Sleep Fade**: whether the brightness fades meanwhile. Without a fade and an animation the tubes switch at once.
- **Wake Digit Fade**, **Sleep Digit Fade**: whether each digit and dot fades when it appears or disappears in the animation.
  Which fades suit which animation: [Suggested fades](../guides/animations.md#suggested-fades).
- **Dots Blink**, **Dots Blink Duration**: when the dots light up while the time is shown, and for how long. "Pendulum" swings the light
  from one to the other, "Blip" lights up both for a moment.
- **Dots Fade In**, **Dots Fade Out**, **Dots Fade Length**: whether the blinking dots get bright and dark softly, and how long
  that takes compared to a new digit.
  See [Time and dots](../guides/animations.md#time-and-dots).
- **Animation Speed**: how fast the wake and sleep animations run.
- **Effect Speed**: how fast the digit effect and the nixie effect run.
- **Digit Effect**: how a digit changes to the next one, every time the time changes. "Flip in sequence" by default. All of them with
  pictures: [Digit effects](../guides/animations.md#digit-effects).
- **Nixie Effect**: an effect on the whole display, as often as **Show Every** says and when the clock face changes. All of them
  with pictures: [Nixie effects](../guides/animations.md#nixie-effects).
  What goes well with the effects: [Suggested settings](../guides/animations.md#suggested-settings).
- **Ambient Wave**, **Ambient Glints**, **Ambient Glitch**: now and then a wave runs over the tubes, some of them sparkle, or two or
  three flicker. Only the brightness changes, never the digits. On by default, see [Ambient effects](../guides/ambient-effects.md).
- **Ambient Wave Direction**: "Left to right" (the default), "Right to left", "From the center" or "To the center".
- **Ambient Wave Speed**, **Ambient Glints Speed**, **Ambient Glitch Speed**: how fast each of them plays. A new speed plays it once, even if
  its switch is off. 60, 35 and 80 % by default.
- **Ambient Wave Interval**, **Ambient Glints Interval**, **Ambient Glitch Interval**: how often each of them comes, on average. 30, 30 and
  180 seconds by default. There are always at least 5 seconds of rest between two of them.
- **Ambient Candle**: every tube burns like a candle. Off by default. **Ambient Candle Intensity**: how far the light moves, 80 % by default.
  **Ambient Candle Draft**: how often a draft disturbs the flames, 25 % by default. See [Ambient Candle](../guides/ambient-effects.md#ambient-candle).
- **Ambient Geiger**: single tubes flash at random like the clicks of a Geiger counter. Off by default. **Ambient Geiger Rate**: how many per
  minute on average, 60 by default. **Ambient Geiger Intensity**: how bright the flashes are, 100 % by default. See [Ambient Geiger](../guides/ambient-effects.md#ambient-geiger).

## NixiePixel Clock Faces

The [clock faces](../guides/clock-faces.md) that come now and then, and the settings of all faces. **Main Clock Face** on "NixiePixel" chooses the
one that is there all the time.

- **Show Countdown**, **Show Percent of the Day**, **Show Seconds Left Today**, **Show Unix Time**, **Show Binary**, **Show Count Up**,
  **Show Noise**, **Show Number**, **Show Date**, **Show Temperature**, **Show Pressure**, **Show Humidity**: the faces that
  [take turns](../guides/clock-faces.md#taking-turns). All off by default.
- **Show Every**: how often it is their turn. The **Nixie Effect** also plays then, with or without a face.
- **Show at Second**: in which second of the minute that is, 15 by default.
- **Faces per Turn**: how many of them come one after the other, 1 by default.
- **Countdown Duration**, **Percent of the Day Duration**, **Seconds Left Today Duration**, **Unix Time Duration**, **Binary Duration**,
  **Count Up Duration**, **Noise Duration**, **Number Duration**: how long each of them stays then, 6 seconds by default.
- **Date Duration**, **Temperature Duration**, **Pressure Duration**, **Humidity Duration**: the same, 2 seconds by default.
- **Date Format**, **Temperature Unit**, **Pressure Unit**: DD.MM.YY, °C and mbar by default.
- **Clock Face Dots**: when the dots light up on the faces. "Automatic" by default: each face has its own dots. The other options are those of
  **Dots Blink**.
- **Countdown To**, **Countdown Date**: New Year or your own date, for the face "Countdown". See [Countdown](../guides/clock-faces.md#countdown).
- **Countdown Hundredths**: from when on it shows hundredths of a second. "Last minute" by default. See
  [The last minute](../guides/clock-faces.md#the-last-minute).
- **Countdown End**: whether it counts up after zero and for how long, or blinking zeros. "Count up for 10 minutes" by default. See
  [After zero](../guides/clock-faces.md#after-zero).
- **Count Up Since**: when the face "Count up" started, e.g. your last cigarette.
- **Number**, **Number Left Dot**, **Number Right Dot**: what the face "Number" shows, from 0 to 999999, and its dots. See
  [Number](../guides/clock-faces.md#number).

## NixiePixel Timer

See [Timer](../guides/timer.md).

- **Timer**: starts and stops the countdown.
- **Timer Hours**, **Timer Minutes**, **Timer Seconds**: how long it runs when this switch starts it.
- **Timer Alarm**: whether the clock beeps for 5 seconds at the end.
- **Timer Alarm Pitch**, **Timer Alarm Volume**: 3000 Hz and 100 % by default. A new value plays a short beep, but only if **Timer Alarm** is on.
- **Timer End Duration**: how long the zeros stay at the end.
- **Timer Blink**: whether they blink.
- **Timer Finished**: an event for automations, when the timer has run out.

## NixiePixel Brightness

- **Tube 1-6 Brightness**, **Dots Brightness**: make single tubes or the dots darker, to even out differences.
- **Fade Minimum Pulse**: how dark a tube gets in a fade before it goes out, 30 µs by default. Shorter pulses look smoother. Make it
  longer if a digit lights up unevenly or flickers in a fade. It doesn't change the steady brightness. See
  [Smooth fades](../guides/brightness.md#smooth-fades).
- **Calibration**: shows an 8 on all tubes and steady dots, to compare them. "Tubes" has to be on. Make the brighter ones darker until
  all look the same. Below about 25 % of "Tubes", the shortest possible pulse limits the effect.

## NixiePixel Digit Cleaning

Deposits build up on digits that are rarely lit (cathode poisoning), and they get dark spots. Lighting such a digit burns them off.

- **Neglect Warning**: a digit has reached the threshold.
- **Neglect Warning Threshold**: from how many hours of neglect (see below) the warning comes. Keep it above the threshold of the
  automatic cleaning, see [Suggested settings](../guides/digit-cleaning.md#suggested-settings).
- **Most Neglected Digit**: the digit that needs it most, "None" below one hour.
- **Clean Digits Now**: lights the digits below with full brightness instead of showing the time, also when "Tubes" is off. It
  switches itself off when it is done, so it is normally off.
- **Cleaning Tube**, **Cleaning Digit**, **Cleaning Duration**: what it lights, and for how long. A single
  tube is lit without a pause, which is harder on it than normal operation: use it only for a digit that needs it.
- **Automatic Cleaning**: the clock cleans neglected digits by itself, one at a time for a minute, see
  [Digit cleaning](../guides/digit-cleaning.md#automatic-cleaning). Off by default. **Clean Digits Now** is on meanwhile.
- **Automatic Cleaning Threshold**: from how many hours of neglect on a digit is cleaned, 24 by default.
- **Cleaning Effect**: how many hours of neglect a minute of cleaning on a single tube takes away, 6 by default. A guess, see
  [Digit cleaning](../guides/digit-cleaning.md#the-numbers-behind-it).
- **Prevent Automatic Cleaning**: for automations, e.g. while somebody is in the room. On stops a running automatic cleaning and
  starts none. It switches itself off after 24 hours, and when the clock restarts.

## NixiePixel Wear

Estimates, see [Tube wear](../development/tube-wear.md).

- **Tubes Lit Time**: how long the tubes were on, whatever the brightness.
- **Tube 1-6 Wear**: how long each tube was lit, converted to full brightness.
- **Tube 1-6 Cleaning Wear**: how much of that came from the digit cleaning. Counted since the firmware has this sensor.
- **Tube 1-6 Digit 0-9 Wear**: how much of the wear each digit has. Counted since the firmware has this sensor.
- **Dot 1-2 Wear**: the same for the dots. They have no digits, so there is nothing to neglect.
- **Tube 1-6 Digit 0-9 Neglect**: how many hours the tube was lit without showing this digit. Each minute in which the digit is lit
  takes away one hour, with the default of **Cleaning Effect**.
- **Tube 1-6 Highest Digit Neglect**: the neglect of the worst digit of the tube.

## Actions

- **`esphome.nixiepixel_show_text`**: uses the clock as a display, see [Show a text](../guides/show-text.md).
- **`esphome.nixiepixel_show_value`**: shows the date, a value of the sensor or a clock face once, see
  [Show values on cue](../guides/show-values.md).
- **`esphome.nixiepixel_show_random`**: draws a random number, for dice or a lottery, see
  [Random numbers](../guides/show-values.md#random-numbers).
- **`esphome.nixiepixel_start_timer`**: starts the timer with a duration in seconds, see [Timer](../guides/timer.md).
- **`esphome.nixiepixel_start_digit_cleaning`**: cleans a digit, a tube or all of them, see
  [Digit cleaning](../guides/digit-cleaning.md#clean-the-digits-by-hand).
