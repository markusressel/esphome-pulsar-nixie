# Use it in your own ESPHome configurations

You have a folder with the configurations of all your devices? Then the clock only needs a small file in it. The rest is a
[package](https://esphome.io/components/packages/) that ESPHome downloads from GitHub.

The first installation still goes over USB, with a backup of the original firmware: follow [Install](../getting-started/install.md).

```yaml
substitutions:
  # A release of esphome-pulsar-nixie. Change it to update.
  nixie_version: 1.0.0
  timezone: Europe/Berlin

esphome:
  name: nixiepixel
  friendly_name: NixiePixel

packages:
  clock:
    url: https://github.com/markusressel/esphome-pulsar-nixie
    ref: ${nixie_version}
    files: [packages/clock.yaml]

external_components:
  - source:
      type: git
      url: https://github.com/markusressel/esphome-pulsar-nixie
      ref: ${nixie_version}

logger:

api:
  encryption:
    key: !secret nixiepixel_api_key

ota:
  - platform: esphome
    # with the key of the API
    encryption:

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
```

- **Keep the name `nixiepixel` and the API key** if the clock runs this firmware already. With another name Home Assistant sees a
  new device, and with another key neither Home Assistant nor the update over Wi-Fi can connect.
- **To update**, set `nixie_version` to a newer [release](https://github.com/markusressel/esphome-pulsar-nixie/releases) and install it over Wi-Fi. A commit works, too. With `main`
  you get the newest state, which can change with every build.
- ESPHome says "Found and merged multiple configurations for ota". That is right: the package switches the tubes off during an update.
- **Your own `on_client_connected` (`api:`) and `on_disconnect` (`wifi:`) have to be lists of actions**, without `then:`. ESPHome joins lists, but
  with `then:` yours replace the ones of the package, without a warning. The clock then doesn't notice Home Assistant, and shows its
  [address](status.md#waiting-for-home-assistant) after every start.
- You can change what is in the package with
  [`!extend` and `!remove`](https://esphome.io/components/packages/#extend).
