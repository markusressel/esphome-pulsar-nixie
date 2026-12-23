# NixiePixel

Custom firmware for the PulsarNixieClock (six IN-16 tubes, board "IN-16x6 v1.0", original firmware `6c3sq-1.4.0`),
based on ESPHome. The original firmware loses the Wi-Fi after some hours to days and only comes back after a power cycle.

## Safety

- The tubes run on about 170 V. Unplug the clock and check that the capacitors are discharged before touching the board.
- USB from the PC probably also powers the high voltage. Unplug the normal supply first, and don't touch the board while
  it is connected.
- Don't flash the clock's own ESP32 without a verified backup.

## Status

1. [x] Backup of the original flash (`backups/2026-10-21_original`, firmware 1.2.0, and the update files of 1.4.0)
2. [x] Pin assignment, from the disassembly: [docs/original-firmware.md](docs/original-firmware.md)
3. [x] Firmware: tubes (dimmable), dots, LEDs, sensor, real-time clock. Compiles, the tube driver is tested on the PC.
4. [ ] First start on the clock
5. [ ] Cathode protection, buzzer, digit effects

## First start

The tubes are off after the first start. Go on only when a step looks right:

1. In the web interface of the original firmware, switch on "Tubes off at night" with a night that includes now, and wait
   until the tubes are dark. The bootloader stops the multiplexing, and the tubes keep what they show at that moment.
2. Unplug the normal supply and connect USB **without** holding BOOT. The clock starts: wait until it runs and the tubes are
   dark again. If it doesn't know the time or tubes stay lit, unplug it.
3. `just backup`. It saves the running firmware (1.4.0) with its settings. The clock restarts afterwards: wait until the
   tubes are dark again.
4. `just flash` (refuses to run without that backup). Tubes and dots must stay dark. The log shows the IP address.
5. The log must show two I2C devices, `0x68` (clock) and `0x76` (sensor).
6. Backlight on: red must be red, otherwise change `channel_colors`.
7. Tubes on with 50 % brightness: exactly one digit per tube, otherwise unplug at once. The time is one hour ahead (two in summer)
   until Home Assistant is connected, because the original firmware stored local time in the clock chip.
8. Tubes on with 100 %, then with 1 %: every digit must still light up evenly and without flicker.

Back to the original: `just restore` writes the backup of step 3 back, with version 1.4.0 and its settings. Only if that
backup is unusable: `just restore-1-2-0`, then update to 1.4.0 in its web interface.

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
| U5-U8 | Two 8 bit shift registers and the drivers for the digits | likely |

## Usage

```shell
just backup       # only reads
just secrets      # once: creates secrets.yaml
just test
just compile
```
