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
3. [x] Firmware: tubes (dimmable), dots, LEDs, sensor, real-time clock. The tube driver is also tested on the PC.
4. [x] First start on the clock (2026-12-23): tubes from 1 to 100 %, LEDs, sensor, clock chip, Home Assistant, update over Wi-Fi
5. [x] Cathode protection, hour beep, digit effects like the original, brightness per tube, animations for switching on and off
6. [ ] Test these on the clock

## Settings in Home Assistant

The entities are grouped into devices: "NixiePixel" (tubes, backlight, climate, system), "NixiePixel Effects", "NixiePixel
Brightness", "NixiePixel Cathode Protection" and "NixiePixel Wear".

- **Tubes**: on, off and brightness. A change of the brightness fades.
- **Wake Animation**, **Sleep Animation**: what the digits and dots do meanwhile. Each sleep animation is the wake animation backwards.
  With "flipping", each tube runs through 0-9 when it appears or before it goes dark.
- **Wake Fade**, **Sleep Fade**: whether the brightness fades meanwhile. Without a fade and an animation the tubes switch at once.
- **Digit Effect**, **Nixie Effect**, **Show Pressure**, **Show Humidity**, **Show Every**: like in the original firmware. The values appear
  for 2 s each, with the nixie effect, and the time comes back.
- **Hour Beep**: off by default. It also beeps at night, unless an automation switches it off.
- **Cathode Protection**: burns deposits off rarely used digits for the chosen time, with full brightness, also when "Tubes" is off.
  A single tube is lit without a pause, which is harder on it than normal operation: use it only for a digit that needs it.
- **Tube 1-6 Wear**, **Tube 1-6 Highest Digit Neglect**, **Most Neglected Digit**, **Cathode Protection Due** and its limit: an estimate of the wear and the
  cathode poisoning, see [docs/tube-wear.md](docs/tube-wear.md). There is also a sensor for each of the 60 digits.
  Home Assistant records the history of all of them.
- **Tube 1-6 Brightness**, **Dots Brightness**: to even out differences. Switch "Tubes" and **Calibration** on (an 8 on all tubes,
  steady dots), and make the brighter ones darker until all look the same. Below about 25 % of "Tubes", the shortest possible
  pulse limits the effect.

## Showing a text

The action `esphome.nixiepixel_show_text` uses the clock as a display:

```yaml
action: esphome.nixiepixel_show_text
data:
  message: "21.50"
  seconds: 10
```

- `message`: up to six digits, aligned to the right. A space is a dark tube, so `"42    "` is on the left. `:` or `.` lights a
  pair of dots. The clock only has them before the last two and before the last four digits. Always use quotes: without them,
  YAML turns `12:34` into another number.
- `seconds`: how long, up to 86400 (a day). `0` keeps it until the next text or a restart. An empty text brings the time back.
- Home Assistant shows an error if the clock can't display the text.
- It appears with the nixie effect. A new text while one is shown uses the digit effect, on the digits that change.
- "Tubes" has to be on. The pressure and the humidity wait meanwhile, the cathode protection goes first.
- The same text for many hours wears the tubes unevenly, see [docs/tube-wear.md](docs/tube-wear.md).

## Tests

`just test` runs the C++ tests (GoogleTest, also with sanitizers) and those of the scripts (pytest). It needs `cmake`, `ninja`,
`gtest` and `uv`, and fails under 100 % line and branch coverage of `effects.h`, `clock_display.h`, `text.h`, `tube_frame.h`, `tube_wear.h` and
`disassemble.py`. All decisions about what the clock shows belong into these headers. `nixie_tubes.cpp` and `nixiepixel.yaml` only
connect them to the hardware and Home Assistant.

## First start

The USB port is only reachable with the tubes removed. Unplug everything and let the capacitors discharge before you remove
or insert them. Without the tubes the high voltage is exposed: don't touch the board or the sockets while it has power.

Without the tubes, on USB only (normal supply unplugged):

1. `just backup`. It saves the running firmware (1.4.0) with its settings.
2. `just flash` (refuses to run without that backup). The log shows the IP address, and must show two I2C devices, `0x68`
   (clock) and `0x76` (sensor).
3. Add the clock to Home Assistant and check that it stays connected.
4. `just flash <IP address>` updates it over Wi-Fi. This must work before the tubes go back in: USB is not reachable then.
5. Leave the light "Tubes" off.

With the tubes, on the normal supply (USB unplugged):

6. Tubes and dots must stay dark after the start.
7. Backlight on: red must be red, otherwise change `channel_colors`.
8. Tubes on with 50 % brightness: exactly one digit per tube and the right time, otherwise unplug at once.
9. Tubes on with 100 %, then with 1 %: every digit must still light up evenly and without flicker.

Back to the original: `just restore` writes the backup of step 1 back, with version 1.4.0 and its settings. Only if that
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
