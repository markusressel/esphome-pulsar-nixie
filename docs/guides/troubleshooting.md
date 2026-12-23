# Troubleshooting

## The tubes stay dark

- Is the light "Tubes" on? It stays off after the first installation. "Tubes" also has to be on for a [text](show-text.md) and for "Calibration".
- The clock is dark while an update is written.
- The clock needs to know the time once: from Home Assistant, or from its clock chip. An empty battery (CR1220) loses it when unplugged.

## The time is wrong

Set both `timezone` entries in `nixiepixel.yaml` to your time zone, and update the clock. Home Assistant sets the clock whenever it is
connected.

For 12 instead of 24 hours use the setting **Hour Format**.

## The clock doesn't join the Wi-Fi

- The ESP32-C3 only knows 2.4 GHz.
- Check the name and password in `secrets.yaml`. Both are case-sensitive.
- A log with "Handshake Failed" can mean a weak signal. The transmit power is `output_power` in `nixiepixel.yaml`: with 8.5 dB our clock
  couldn't join, with 18 dB it does.

## The clock restarts now and then

It restarts by itself after 10 minutes without Wi-Fi, and after an hour without Home Assistant. It waits for the end of a timer, of the
cathode protection, and of a text or values with a duration. **Reset Reason** and **Wi-Fi Disconnects**
show what happened.

## Entities changed after an update

ESPHome identifies entities by their name. After a rename Home Assistant shows a new entity, and the old one as unavailable: delete that one.

## Something else

Look at the log with `esphome logs nixiepixel.yaml --device <IP address>`, and
[open an issue](https://github.com/markusressel/esphome-pulsar-nixie/issues). Remove your Wi-Fi name and addresses from the log first.
