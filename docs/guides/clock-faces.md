# Clock faces

The clock can show more than the time:

- **Clock Face** on the device "NixiePixel" replaces the time.
- **Show Extra Face** on the device "NixiePixel Effects" shows a face for 6 seconds, as often as **Show Every** says, after the date and the
  values of the sensor.

| Face | Shows | At 18:00:00 |
|---|---|---|
| Countdown | The time until New Year or your own date | `06.00.00` on 31 December |
| Percent of the day | How much of the day is over, with four decimals. The last digit changes about 12 times per second. | `75.00.00` |
| Seconds left today | Counts down from 86400 | `21600` |
| Unix time | The last six digits of the seconds since 1970 | |
| Binary | Hours, minutes and seconds in binary, for 2 seconds each | `010010` for the hours |

A [timer](timer.md) and a [text](show-text.md) go first.

## Countdown

**Countdown To** chooses between New Year, which starts again every year, and **Countdown Date**, a date and time of your choice.

| Time left | Tubes |
|---|---|
| Less than 100 hours | Hours, minutes, seconds |
| Less than 100 days | Days, hours, minutes |
| More | Days, without dots |

At the end zeros blink for a minute. After your own date the clock shows the time again.

## Binary

The dots tell what the tubes show: only the left one for the hours, both for the minutes, only the right one for the seconds. The tubes
stand for 32, 16, 8, 4, 2 and 1.

As the permanent face it only uses the digits 0 and 1, which wears the tubes unevenly. Better show it as the extra face, or see
[Cathode protection](cathode-protection.md).
