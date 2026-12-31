# States: start, Wi-Fi, Home Assistant

The clock shows on its tubes when it starts, waits for the Wi-Fi, or waits for Home Assistant. **Once it has been set up, a known time
goes first:** short interruptions of the Wi-Fi don't show at all. The time goes on without a network, from the clock chip.

The pictures are drawn by the code of the firmware, in real time.

## The states

### Start

![All six tubes count from 0 to 9 together, then the time appears tube by tube](../images/state-boot.svg)

All tubes run through 0 to 9 together, with both dots, for one second. Every digit of every tube lights up once, so it is also a test of
the tubes. Then the time comes in with the **Wake Animation**.

Only when the clock gets power. When it restarts by itself, after an update or with the button **Restart**, a known time is there at once.

### Waiting for the Wi-Fi

![One lit digit wanders over the tubes and back, and counts up with each pass](../images/state-connecting.svg)

A single digit wanders over the tubes and back. With each pass it is the next one. The dots are dark.

| | When |
|---|---|
| The time is known | After the clock got power, until the first Wi-Fi connection, for 30 seconds at most |
| The time is not known | Whenever there is no Wi-Fi, without a limit: there is nothing else to show |

It always ends at the end of a pass. If the Wi-Fi is there within the first second, it doesn't come at all.

### The Wi-Fi is gone

A digit wanders there and back once, for 2.4 seconds, at second 53 of every minute. The time is there in between. It comes when the
Wi-Fi has been gone for 5 minutes, or didn't come for 5 minutes after the start. After 10 minutes without Wi-Fi the clock
[restarts](troubleshooting.md#the-clock-restarts-now-and-then), which starts these times anew.

### Waiting for Home Assistant

![The number 42 slides in on the last two tubes, and the dots light up alternately](../images/state-pending.svg)

The end of the IP address on the last tubes: `42` for 192.168.1.42. The two dots take turns. It means: the Wi-Fi works, now
[add the clock to Home Assistant](../getting-started/install.md#add-it-to-home-assistant).

| | When |
|---|---|
| The time is known | Only if Home Assistant has never been connected to this clock, and only after the clock got power. It comes after 30 seconds of Wi-Fi and stays for 10 minutes, then for 5 seconds at second 53 of every minute, until an hour after the start. |
| The time is not known | Whenever there is Wi-Fi, also if the clock has been set up: the time comes from Home Assistant. If the Wi-Fi goes, the address stays for 10 seconds more. |

It ends at once when Home Assistant connects or the time is there. You use the clock without Home Assistant? Then switch
**Status Display** off, or wait: after an hour it is gone until the clock loses power.

## What goes first

Nothing that you start is hidden. These are always visible, and the state comes back after them if it still applies:

- a [text](show-text.md) and [values on cue](show-values.md)
- a [timer](timer.md), also its zeros at the end
- the [digit cleaning](digit-cleaning.md), by hand and automatic
- **Calibration**

The clock also shows no state around the end of a [countdown](clock-faces.md#nothing-gets-in-the-way) that is the **Main Clock Face**: from a minute before
zero to a minute after it.

A state hides the time and the [clock faces](clock-faces.md), also those that take turns. They go on underneath. What only comes for a
moment at second 53 is left out if anything but the time or a clock face is on the tubes. That can happen every minute: if a turn
of the [clock faces](clock-faces.md#taking-turns) is still running then. With the default **Show at Second** of 15 it has 38 seconds, or 8 with **Show Every** "30 seconds",
because the second turn starts at 45.

While "Tubes" is off, no state is shown. Switched on during a state, the tubes show it at once, without the wake animation.

## Switch it off

**Status Display**, on the device "NixiePixel", is on by default. Off, the clock never shows a state: it shows the time, or it is dark
while it doesn't know the time. The clock keeps this setting over restarts and updates. The times above are fixed.

## What it can't tell

- A **wrong Wi-Fi password** looks like waiting for the Wi-Fi. If it doesn't end, see
  [Troubleshooting](troubleshooting.md#the-clock-doesnt-join-the-wi-fi).
- It doesn't tell that **Home Assistant is gone** after it has been connected once, as long as the time is known.
- After you **remove the clock from Home Assistant**, the address doesn't come back: the clock remembers that it has been set up.
- It has **no address to show** in a network with only IPv6. Without a time the digit goes on wandering then.
- On a new clock the time may be **wrong by some hours** until Home Assistant connects, see
  [Install](../getting-started/install.md#first-start-with-the-tubes).

Why the rules are like this: [Display of the state](../development/status-display.md).
