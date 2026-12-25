# Timer

The clock counts down instead of showing the time, and beeps at the end.

## In Home Assistant

On the device "NixiePixel Timer":

1. Set **Timer Hours**, **Timer Minutes** and **Timer Seconds**.
2. Switch **Timer** on. Switching it off stops the timer, or silences the alarm.

At the end the tubes show blinking zeros, and then the time comes back:

- **Timer End Duration**: how long the zeros stay, 30 seconds by default.
- **Timer Blink**: whether they blink.
- **Timer Alarm**: whether the clock beeps for the first 5 seconds.
- **Timer Alarm Pitch** and **Timer Alarm Volume**: how it sounds. A new value plays a short beep, so you can try it out, but only if
  **Timer Alarm** is on. The hour beep has its own settings.

The defaults suit most uses. 100 % is the volume of the original firmware, the loudest one. The buzzer may be quieter at other pitches than
3000 Hz, so try the alarm before you rely on it.

Without the alarm, keep **Timer Blink** on and set a longer **Timer End Duration**, e.g. 120 seconds, so that you notice the end. While "Tubes" is off nobody sees the zeros: leave the alarm on, or use the event below.

## In automations

The action `esphome.nixiepixel_start_timer` starts it with any duration, up to 359999 seconds (99:59:59):

```yaml
action: esphome.nixiepixel_start_timer
data:
  seconds: 600
```

A running timer starts again with the new duration.

The event **Timer Finished** tells when it has run out, but not when somebody stopped it:

```yaml
triggers:
  - trigger: state
    entity_id: event.nixiepixel_timer_timer_finished
    not_from: unavailable
    not_to: unavailable
actions:
  - action: notify.notify
    data:
      message: "The timer has run out."
```

The entity ID may differ on your system.

## Good to know

- The timer also runs and beeps while "Tubes" is off.
- A [text](show-text.md) shows up in between, and the timer goes on in the background. The date, the temperature, the pressure and the humidity wait.
- Starting the timer replaces a text.
- A restart of the clock ends the timer. The clock doesn't restart by itself while it runs.
