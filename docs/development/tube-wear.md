# Tube wear and cathode poisoning

The clock can't measure the state of its tubes. [`tube_wear.h`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/components/nixie_tubes/tube_wear.h) estimates it from what they showed.

## What is known (researched 2026-12-23)

| Statement | Source |
|---|---|
| IN-16: at least 5000 h or 7500 h, the sources disagree | Russian catalogs, e.g. [elekont][elekont], [soviet-tubes][soviet-tubes] |
| IN-16: pulses longer than 70 µs, 6-12 mA peak, 0.2-1 mA average | [tec.org.ru][tec] |
| ZM1080 (similar current): more than 5000 h with one digit lit all the time, more than 30000 h when the digit changes at least every 100 h | [Mullard data sheet, 1968][mullard] |
| ZM1040 (larger): 100000 h when the digit changes at least every 1000 h | [Philips data sheet, 1970][philips] |
| After 11 months with the same digits all the time, 3 of 15 tubes had slightly degraded. 12 h at nominal current repaired one of them. | [neonixie-l][neonixie], one user |
| "Just a few minutes per day is enough to keep the tubes healthy" | [Dalibor Farny][farny], a maker of new tubes |

No source has a figure for the poisoning of the IN-16, or says whether it contains the mercury that slows it down.

## Model

- **Wear**: hours a tube was lit, converted to full brightness. Dimming shortens the pulses and leaves the current as it is, so the
  wear should follow the lit time. A single tube that is being cleaned isn't multiplexed and counts six times.
- **Cleaning wear**: the part of the wear that came from the digit cleaning. It is only there to compare: the wear and the neglect
  include the cleaning already.
- **Wear of the digits**: the same per digit, as each one is a cathode of its own. It shows how unevenly they are used.
- **Wear of the dots**: the same, from their brightness. Nobody has checked what kind of lamp they are, so we have no lifetime to
  compare it with.
- **Neglect** of a digit: grows by one hour per hour (at full brightness) in which other digits of the same tube are lit. One minute
  in which the digit itself is lit takes away one hour. This factor of 60 is **our guess**: the example above gives about 700, and
  equal use of all digits like in the data sheets gives 9. **Cleaning Effect** changes it: 6 h per minute on a single tube, which
  is lit six times as long, are the factor 60. Its range from 1 to 70 h is the factor from 10 to 700.
- **Neglect Warning Threshold**: 100 h by default. Mullard's 100 h are about how long one digit may stay lit. If the digits take turns, each one waits
  up to 900 h, so 100 h is cautious.

All start at 0, the hours with the original firmware are missing. If a digit has dark spots although it is under the threshold,
lower the threshold. The counters are saved every 15 minutes and before a restart.

[elekont]: https://www.elekont.ru/catalog/indikatory/in-16.html
[soviet-tubes]: https://soviet-tubes.com/product/in-16-nixie-tube/
[tec]: https://tec.org.ru/board/ehlekrovakuumnye_pribory/indiuvtornye_pribory/in_16/185-1-0-3794
[mullard]: https://g6yb.com/g3ynh/digrdout/nixie_data.html
[philips]: https://frank.pocnet.net/sheets/013/z/ZM1040_7b_1979-05.pdf
[neonixie]: https://groups.google.com/g/neonixie-l/c/bbJ6V5HBA5g
[farny]: https://docs.daliborfarny.com/zen-nixie-clock/1/en/topic/nixie-tube-health
