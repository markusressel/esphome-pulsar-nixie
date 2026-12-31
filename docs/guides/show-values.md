# Show values on cue

The action `esphome.nixiepixel_show_value` shows the date, a value of the sensor or a [clock face](clock-faces.md) once, when an automation
wants it. Afterwards the time comes back by itself.

```yaml
action: esphome.nixiepixel_show_value
data:
  values: "temperature, humidity"
  seconds: 5
```

| Name | Shows |
|---|---|
| `date` | The date |
| `temperature`, `pressure`, `humidity` | The values of the sensor in the clock |
| `countdown`, `percent`, `seconds_left`, `unix_time`, `binary`, `count_up`, `noise`, `number` | A clock face |

- `values` takes up to ten names, separated by commas. They come one after the other.
- `seconds` is how long each of them stays, from 1 to 86400.
- An empty `values` brings the time back at once.

## On cue or on a schedule

The settings **Show Date**, **Show Temperature**, **Show Pressure**, **Show Humidity** and the switches of the clock faces are for the
[schedule](animations.md#date-temperature-pressure-and-humidity). The action also works while they are "Off", so set them to "Off" if the values
should only come on cue.

These settings also choose the format. While they are "Off", the action uses DD.MM.YY, °C and mbar.

## Good to know

- "Tubes" has to be on.
- The values come and go with the nixie effect.
- The last action wins: values replace a [text](show-text.md), and a text replaces values. A running [timer](timer.md) goes on in the background.
- Home Assistant shows an error, and nothing changes, if a name is wrong or the clock can't show one of the values, e.g. a temperature
  below 0, a countdown that is over or a count up that hasn't started.
- For anything else, e.g. the outdoor temperature, use [`show_text`](show-text.md).

## Random numbers

The action `esphome.nixiepixel_show_random` draws a number and shows it. The digits roll first and lock in one after the other. A die:

```yaml
action: esphome.nixiepixel_show_random
data:
  min: 1
  max: 6
  seconds: 10
response_variable: die
```

- `min` and `max` can be 0 to 999999, and both can come up. All numbers are equally likely.
- `seconds` is how long it stays after the digits have locked in, up to 86400. With 0 it stays until the next text, like
  [a text](show-text.md#how-long).
- The answer has the number, here as `die.number`. `response_variable` is optional.

It is [real noise](clock-faces.md#where-the-random-numbers-come-from), not a formula.

## Example

The temperature and the humidity when someone enters the room:

```yaml
triggers:
  - trigger: state
    entity_id: binary_sensor.room_presence
    to: "on"
actions:
  - action: esphome.nixiepixel_show_value
    data:
      values: "temperature, humidity"
      seconds: 3
```
