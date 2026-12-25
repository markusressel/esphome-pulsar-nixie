# Brightness

## All tubes

The light "Tubes" goes from 1 to 100 %. Dimming shortens the time a tube is lit, and the steps are spread so that they look even. The
dots follow the tubes.

Suggestions to start with:

| | "Tubes" | Why |
|---|---|---|
| By day | 70 % | The tubes are lit for about half the time of 100 %, which [spares them](tube-lifetime.md#brightness). "Glow" and the [ambient effects](ambient-effects.md) still have room for their extra light. |
| At night | 30 % | About a sixth of the light of 100 %. Fades are still visible, and the corrections below mostly still work. |

For the night, dim or switch off the tubes with an automation:

```yaml
triggers:
  - trigger: time
    at: "22:00:00"
actions:
  - action: light.turn_on
    target:
      entity_id: light.nixiepixel_tubes
    data:
      brightness_pct: 30
```

The entity ID may differ on your system.

## Even out the tubes

Old tubes are rarely equally bright. On the device "NixiePixel Brightness":

1. Switch "Tubes" on with 50 % or more, and **Calibration** on. All tubes show an 8, and the dots stay lit.
2. Make the brighter ones darker with **Tube 1-6 Brightness**, until all look the same. Leave the darkest one at
   100 %, or you lose brightness on all of them.
3. Set **Dots Brightness** to your taste.
4. Switch **Calibration** off.

Below about 25 % of "Tubes", the shortest possible pulse limits these corrections: at 25 %, a tube can't get darker than about
70 % of the others, at 50 % about a third.

## Smooth fades

**Fade Minimum Pulse** is how dark a tube gets in a fade before it goes out. Leave it at 30 µs, unless you see one of these:

- A digit lights up unevenly or flickers in a fade: raise it in steps of 5 µs.
- The fades end or start with a visible jump when the tubes are dimmed: try 20 or 25 µs, as long as all digits still light up evenly.
