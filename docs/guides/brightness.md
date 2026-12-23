# Brightness

## All tubes

The light "Tubes" goes from 1 to 100 %. Dimming shortens the time a tube is lit, and the steps are spread so that they look even. The
dots follow the tubes.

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

1. Switch "Tubes" and **Calibration** on. All tubes show an 8, and the dots stay lit.
2. Make the brighter ones darker with **Tube 1-6 Brightness**, until all look the same.
3. Set **Dots Brightness** to your taste.
4. Switch **Calibration** off.

Below about 25 % of "Tubes", the shortest possible pulse limits these corrections.
