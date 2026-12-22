# NixiePixel

Custom firmware for the PulsarNixieClock (six IN-16 tubes, board "IN-16x6 v1.0", original firmware `6c3sq-1.4.0`),
based on ESPHome. The original firmware loses the Wi-Fi after some hours to days and only comes back after a power cycle.

## Safety

- The tubes run on about 170 V. Unplug the clock and check that the capacitors are discharged before touching the board.
- USB from the PC probably also powers the high voltage. Unplug the normal supply first, and don't touch the board while
  it is connected.
- Don't flash the clock's own ESP32 without a verified backup.

## Status

1. [ ] Backup of the original flash (`just backup`)
2. [ ] Stage 1, network only (`nixiepixel.yaml`): does a bare SuperMini stay connected?
3. [ ] Pin assignment, from the backup and confirmed with a multimeter
4. [ ] Tube driver, first tested with the high voltage off
5. [ ] Clock features: time, dimming, LEDs, sensor, cathode protection

## Hardware

![Board](docs/photos/board-front.jpg)

| Part | What it is | Certainty |
|---|---|---|
| Top center | ESP32-C3 SuperMini | seen |
| U3, BT1 | DS3231SN real-time clock with a CR1220 | seen |
| Bottom center | BME280/BMP280 on I2C (the original firmware reports a BME280) | seen |
| Buzzer, Q15 | Hour beep | seen |
| Top right | Converter with trimmer, probably the high voltage | likely |
| Q1-Q6, Q9-Q14 | Six identical pairs, one high-side switch per tube | likely |
| Q7, Q8 | Separator dots | likely |
| U5-U8 | Digit drivers, maybe shift registers and ULN2003 | guess |

## Usage

```shell
just backup                               # only reads
cp secrets.example.yaml secrets.yaml      # and fill it in
just compile
```
