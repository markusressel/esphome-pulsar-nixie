# Install

Read [Before you start](before-you-start.md) first: your board has to be [supported](../hardware/index.md), and the clock has dangerous voltages inside.

## Prepare

```shell
git clone --branch 1.0.0 https://github.com/markusressel/esphome-pulsar-nixie
cd esphome-pulsar-nixie
just secrets      # creates secrets.yaml with a new API key
```

1. Enter the name and password of your Wi-Fi in `secrets.yaml`.
2. Not in the time zone of Berlin? Change `timezone` in `nixiepixel.yaml`.
3. `just compile` builds the firmware without touching the clock.

`1.0.0` is the [release][releases] that you install. Git says that you are in "detached HEAD" state, which is fine.

## Flash over USB

The USB port is only reachable with the tubes removed. Unplug everything, let the capacitors discharge, and take the tubes out.
Remember the place of each one. Then connect only USB, not the normal supply.
**USB powers the high voltage too:** don't touch the board or the empty sockets while it is connected.

1. **`just backup`** saves the original firmware with its settings to `backups/`. It only reads. Keep a second copy somewhere else.
2. **`just flash`** builds, tests and writes the new firmware. It refuses to run without a backup. If the clock isn't
   `/dev/ttyACM0`, pass the port: `just flash /dev/ttyACM1`.
3. The log has to show two I2C devices, `0x68` (clock chip) and `0x76` (climate sensor), and the IP address.
4. **`just flash <IP address>`** updates it over Wi-Fi. Try this now: USB is not reachable once the tubes are back in.

You can [add the clock to Home Assistant](#add-it-to-home-assistant) now, or later with the tubes: then you see its address on them.

!!! warning "The backup contains your Wi-Fi password"
    Don't share it.

## First start with the tubes

Unplug USB, wait for the capacitors, insert the tubes, and connect the normal supply.

1. The tubes light up by themselves, with 50 % unless you changed "Tubes" before. For one second all of them count from 0 to 9 together, and
   both dots are lit. There has to be exactly one digit per tube, the same on all of them. **If not, unplug the clock at once.** You can repeat it
   by unplugging the clock.
2. A single digit wanders over the tubes until the clock has joined the Wi-Fi, for 30 seconds at most if the clock already knows a time.
3. Then the time appears. **It is only right once Home Assistant has connected:** before that it may be wrong by the offset of your time
   zone, because the original firmware keeps the time differently in the clock chip.
4. If Home Assistant hasn't connected yet, the clock shows the end of its IP address, 30 seconds after it has joined the Wi-Fi. Without
   a known time it does so at once.
5. The backlight shows a rainbow. Set it to red: red has to be red.
6. Try 100 % and 1 %: every digit lights up evenly and without flicker.

What the tubes show in each state, and how to switch it off: [States](../guides/status.md).

## Add it to Home Assistant

1. Home Assistant finds the clock by itself, under Settings > Devices & services. More than one ESPHome device there? The number on
   the tubes is the end of the IP address of the clock: `42` for 192.168.1.42.
2. It asks for the encryption key: that is `api_encryption_key` in `secrets.yaml`.
3. The number disappears at once, and the clock gets the right time.

## Update

Look at the [releases][releases] for the newest version and what changed in it. Then, with its number:

```shell
git fetch --tags
git checkout <version>
just flash <IP address>
```

Your changes to `nixiepixel.yaml` stay. If Git refuses because the new version changed that file as well, note yours, run
`git checkout nixiepixel.yaml`, and enter them again after the update.

The settings and the wear of the tubes survive an update.

To keep the clock with the configurations of your other ESPHome devices, see [Use as a package](../guides/use-as-package.md).

[releases]: https://github.com/markusressel/esphome-pulsar-nixie/releases
