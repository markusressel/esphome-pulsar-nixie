# Troubleshooting

## The tubes stay dark

- Is the light "Tubes" on? It has to be on for a [text](show-text.md) and for "Calibration".
- The clock is dark while an update is written.
- Is **Status Display** on? Off, the clock is dark while it doesn't know the time. It gets the time from Home Assistant, or from its clock
  chip. An empty battery (CR1220) loses it when unplugged.

## The tubes don't show the time

The clock shows its [state](status.md), as long as **Status Display** is on:

| On the tubes | Means | What to do |
|---|---|---|
| All tubes count from 0 to 9 together, once | The clock has just got power | Nothing. If this comes again and again, the power supply may be too weak or have a loose contact. |
| A digit wanders over the tubes, all the time | No Wi-Fi, and the time is not known. A wrong password looks the same. | [The clock doesn't join the Wi-Fi](#the-clock-doesnt-join-the-wi-fi). If this comes whenever the clock was unplugged, replace the battery (CR1220). |
| A digit wanders over the tubes, once a minute | The Wi-Fi has been gone for 5 minutes or longer | Is the access point on? The time is still right. |
| One to three digits on the right, and the dots take turns | The end of the IP address. The clock waits for Home Assistant. | [Add it to Home Assistant](../getting-started/install.md#add-it-to-home-assistant). If it is there already, look for an error of the ESPHome integration. |

If one digit stays dark or lights up unevenly while all tubes count, it may need a [cleaning](digit-cleaning.md#clean-the-digits-by-hand).

## A tube flickers now and then

Two or three tubes that flicker shortly after each other, or a sparkle over some of them, are an [effect](ambient-effects.md): **Ambient Glitch** and
**Ambient Glints**, on the device "NixiePixel Effects". Both are on by default. **Ambient Candle** and **Ambient Geiger** also change the light, if
you have switched them on. With
both off, a tube that flickers in a fade needs a longer [**Fade Minimum Pulse**](brightness.md#smooth-fades). If it also flickers with
a steady brightness, look for a loose tube: unplug the clock first.

## The time is wrong

Set `timezone` in `nixiepixel.yaml` to your time zone, and update the clock. Home Assistant sets the clock whenever it is
connected. A new clock can be wrong by some hours until it connects for the first time.

For 12 instead of 24 hours use the setting **Hour Format**.

## The clock doesn't join the Wi-Fi

A digit [wanders over the tubes](status.md#waiting-for-the-wi-fi): all the time without a known time, else only for 30 seconds after
the clock got power, and once a minute after 5 minutes.

- The ESP32-C3 only knows 2.4 GHz.
- Check the name and password in `secrets.yaml`. Both are case-sensitive.
- A log with "Handshake Failed" can mean a weak signal. The transmit power is `output_power` in `packages/clock.yaml`: with 8.5 dB our clock
  couldn't join, with 18 dB it does.

## The clock restarts now and then

It restarts by itself after 10 minutes without Wi-Fi, and after an hour without Home Assistant. It waits for the end of a timer, of a
digit cleaning by hand, and of a text or values with a duration, and for the end of a
[countdown](clock-faces.md#nothing-gets-in-the-way). **Reset Reason** and **Wi-Fi Disconnects**
show what happened.

## Entities changed after an update

ESPHome identifies entities by their name. After a rename Home Assistant shows a new entity, and the old one as unavailable: delete
that one.

## Something else

Look at the log with `esphome logs nixiepixel.yaml --device <IP address>`, and
[open an issue](https://github.com/markusressel/esphome-pulsar-nixie/issues). Remove your Wi-Fi name and addresses from the log first.
