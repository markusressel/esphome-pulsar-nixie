# Install

Read [Before you start](before-you-start.md) first: your board has to be [supported](../hardware/index.md), and the clock has dangerous voltages inside.

## Prepare

```shell
git clone https://github.com/markusressel/esphome-pulsar-nixie
cd esphome-pulsar-nixie
just secrets      # creates secrets.yaml with a new API key
```

1. Enter the name and password of your Wi-Fi in `secrets.yaml`.
2. Not in the time zone of Berlin? Change `timezone` in `nixiepixel.yaml`.
3. `just compile` builds the firmware without touching the clock.

## Flash over USB

The USB port is only reachable with the tubes removed. Unplug everything, let the capacitors discharge, and take the tubes out.
Remember the place of each one. Then connect only USB, not the normal supply.
**USB powers the high voltage too:** don't touch the board or the empty sockets while it is connected.

1. **`just backup`** saves the original firmware with its settings to `backups/`. It only reads. Keep a second copy somewhere else.
2. **`just flash`** builds, tests and writes the new firmware. It refuses to run without a backup. If the clock isn't
   `/dev/ttyACM0`, pass the port: `just flash /dev/ttyACM1`.
3. The log has to show two I2C devices, `0x68` (clock chip) and `0x76` (climate sensor), and the IP address.
4. Home Assistant finds the clock by itself, under Settings > Devices & services. It asks for the encryption key: that is
   `api_encryption_key` in `secrets.yaml`.
5. **`just flash <IP address>`** updates it over Wi-Fi. Try this now: USB is not reachable once the tubes are back in.

!!! warning "The backup contains your Wi-Fi password"
    Don't share it.

## First start with the tubes

Unplug USB, wait for the capacitors, insert the tubes, and connect the normal supply.

1. The tubes light up by themselves, with 50 % unless you changed "Tubes" before. There has to be exactly one digit per tube, and the right
   time. **If not, unplug the clock at once.**
2. The backlight shows a rainbow. Set it to red: red has to be red.
3. Try 100 % and 1 %: every digit lights up evenly and without flicker.

## Update

```shell
git pull
just flash <IP address>
```

The settings and the wear of the tubes survive an update.

To keep the clock with the configurations of your other ESPHome devices, see [Use as a package](../guides/use-as-package.md).
