# How long the tubes last

Nixie tubes wear out while they are lit. How long yours last depends mostly on how many hours a day they are on, and how bright.

!!! note "This is an estimate"
    Nothing here is measured on the tubes. The lifetimes come from old catalogs and data sheets, which disagree. The sources are in
    [Tube wear](../development/tube-wear.md).

## Three figures for the lifetime

| Hours at full brightness | Where it comes from |
|---|---|
| 5,000 | The lowest catalog value for the IN-16, given as "at least" |
| 7,500 | Other catalogs for the IN-16, also "at least" |
| 30,000 | Data sheet of the ZM1080, a tube with a similar current, if the digits change regularly. Not a promise for the IN-16. |

The digits of a clock change all the time, so the real figure is probably well above the lowest one.

## Brightness

Dimming shortens the time a tube is lit and leaves the current as it is. We assume that the wear follows the lit time:

| "Tubes" | Lit time compared to 100 % |
|---|---|
| 100 % | 100 % |
| 90 % | 81 % |
| 80 % | 65 % |
| 73 % | 55 % |
| 60 % | 39 % |
| 50 % | 30 % |
| 25 % | 14 % |

A bit less brightness makes a big difference: at 73 % the tubes are lit for little more than half the time.

## An example: on with movement

The author's clock is in a room that is used for work and in the evening. A motion sensor switches the tubes on, and they go off one
minute after the last movement. Over 29 days, the history of that sensor gives these averages:

| | |
|---|---|
| Tubes on | 9.5 hours a day |
| of which dimmed to 50 % for the night | 3.5 hours a day |
| Switched on | 23 times a day |

This is how long the tubes would last with that use, including the cleaning below:

| Brightness by day | Tubes | Wear per day | 5,000 h | 7,500 h | 30,000 h |
|---|---|---|---|---|---|
| 100 % | 1 | 7.9 h | 1.7 years | 2.6 years | 10 years |
| 100 % | 3 and 5 | 7.5 h | 1.8 years | 2.7 years | 11 years |
| 100 % | 2, 4 and 6 | 7.0 h | 2.0 years | 2.9 years | 12 years |
| 73 % | 1 | 4.9 h | 2.8 years | 4.2 years | 17 years |
| 73 % | 3 and 5 | 4.6 h | 3.0 years | 4.4 years | 18 years |
| 73 % | 2, 4 and 6 | 4.3 h | 3.2 years | 4.8 years | 19 years |

For comparison: tubes that are always on at 100 % reach 5,000 hours after 7 months, and 30,000 hours after 3.4 years.

Not included: the hours before this firmware was installed, and the wear from switching the tubes on and off.

## Digits that are never lit

The time never shows 3 to 9 on tube 1, and 6 to 9 on tubes 3 and 5. Deposits build up on these digits, see
[Digit cleaning](digit-cleaning.md). The flipping effects light them too briefly to prevent it.

By the estimate of the clock (its default **Cleaning Effect**), one minute of cleaning a digit on a single tube makes up for 6 hours in which the tube was lit
without it. In the example above that is, per day:

| Brightness by day | Tube 1 | Tubes 3 and 5 |
|---|---|---|
| 100 % | 9 minutes | 5 minutes each |
| 73 % | 6 minutes | 3 minutes each |

The author's clock does this with its [automatic cleaning](digit-cleaning.md#automatic-cleaning) while the room is empty: one digit at
a time, for a minute, as soon as its neglect reaches 24 hours. The cleaning wears these tubes a bit more, which is included in the
table of the lifetimes. The sensors **Tube 1-6 Cleaning Wear** show how much it is on your clock.

## What helps

1. Switch the tubes off when nobody sees them, with a motion sensor for example.
2. Stay below 100 %, [70 % by day](brightness.md#all-tubes) for example. That is a setting of the light "Tubes", in your automation or by hand.
3. [Dim them for the night](brightness.md#all-tubes).
4. If you don't need the seconds, set **Time Format** to "hh:mm". Tubes 5 and 6 are dark then while the time is shown.
5. Clean the digits that are never shown, [automatically](digit-cleaning.md#automatic-cleaning) or
   [by hand](digit-cleaning.md#clean-the-digits-by-hand).

The sensors **Tube 1-6 Wear** show how many hours your tubes have collected since this firmware was installed, converted to full
brightness.

## Calculate it for your clock

1. Let the clock run for a few weeks.
2. Divide the increase of **Tube 1-6 Wear** by the number of days. That is the wear per day.
3. Years = hours of lifetime / wear per day / 365.
