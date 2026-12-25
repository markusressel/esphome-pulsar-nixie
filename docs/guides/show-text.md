# Show a text

The action `esphome.nixiepixel_show_text` uses the clock as a display:

```yaml
action: esphome.nixiepixel_show_text
data:
  message: "21.50"
  seconds: 10
```

## The message

Up to six digits, aligned to the right. A space is a dark tube. `:` or `.` lights a dot, which the clock only has before the
last two and before the last four digits. An empty message brings the time back.

| Message | Tubes |
|---|---|
| `"42"` | The last two |
| `"42    "` | The first two (four spaces) |
| `"7:30"` | The last three, with a dot |
| `"12.34.56"` | All, with both dots |
| `"1.5"` | Not possible, there is no dot before the last digit |

Always use quotes: without them, YAML turns `12:34` into another number. Home Assistant shows an error if the clock can't display
the message.

## Leet speak

Mostly a fun gimmick: letters that look like a digit work too, so `"LEET"` shows 1337.

| Digit | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|---|
| Letters | O | I, L | Z | E | A | S | G | T | B | g, Q |

Capital and small letters are the same, except for G and g. A message with any other letter is refused, so many words don't work:
`"BEST"` does, `"HELLO"` doesn't. Don't expect your guests to read it.

## How long

`seconds` can be up to 86400 (a day). `0` keeps the message until the next one or a restart.

Use at least 3 seconds: the [nixie effect](animations.md#while-the-clock-runs) that brings the message is part of them. It takes up to 0.6
seconds, or 1.2 seconds with **Effect Speed** at 50 %.

## Good to know

- "Tubes" has to be on.
- A message appears with the nixie effect. A new one while another is shown uses the digit effect, on the digits that change.
- The date, the temperature, the pressure and the humidity wait meanwhile, and a running [timer](timer.md) goes on in the background. The digit cleaning goes first.
- The same message for many hours wears the tubes unevenly, see [Digit cleaning](digit-cleaning.md).

## Examples

The outdoor temperature every 10 minutes, with two decimals:

```yaml
triggers:
  - trigger: time_pattern
    minutes: "/10"
actions:
  - action: esphome.nixiepixel_show_text
    data:
      message: "{{ '%.2f' | format(states('sensor.outdoor_temperature') | float) }}"
      seconds: 5
```

The tubes can't show a minus sign, so this one returns an error below 0 °C.
