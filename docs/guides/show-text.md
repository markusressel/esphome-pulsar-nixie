# Show a text

The action `esphome.nixiepixel_show_text` uses the clock as a display:

```yaml
action: esphome.nixiepixel_show_text
data:
  message: "21.50"
  seconds: 10
```

## The message

Up to six digits, aligned to the right. A space is a dark tube. `:` or `.` lights a pair of dots, which the clock only has before the
last two and before the last four digits. An empty message brings the time back.

| Message | Tubes |
|---|---|
| `"42"` | The last two |
| `"42    "` | The first two (four spaces) |
| `"7:30"` | The last three, with dots |
| `"12.34.56"` | All, with both pairs of dots |
| `"1.5"` | Not possible, there are no dots before the last digit |

Always use quotes: without them, YAML turns `12:34` into another number. Home Assistant shows an error if the clock can't display
the message.

## How long

`seconds` can be up to 86400 (a day). `0` keeps the message until the next one or a restart.

## Good to know

- "Tubes" has to be on.
- A message appears with the nixie effect. A new one while another is shown uses the digit effect, on the digits that change.
- The pressure and the humidity wait meanwhile. The cathode protection goes first.
- The same message for many hours wears the tubes unevenly, see [Cathode protection](cathode-protection.md).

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

The date, as day and month:

```yaml
action: esphome.nixiepixel_show_text
data:
  message: "{{ now().strftime('%d.%m') }}"
  seconds: 5
```
