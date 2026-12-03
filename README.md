# ArtNet DMX Node

ESP32-based Art-Net / DMX node.

## Features

- Art-Net to DMX, DMX to Art-Net, or bidirectional operation.
- Configurable Art-Net universes and DMX signal-loss behavior.
- Wi-Fi client connection with an automatic configuration access point if the network is unavailable.
- Browser status and settings pages, captive portal, and firmware updates.
- Settings saved across reboots.

## LEDs

| LED | Function |
| --- | --- |
| Art-Net → DMX | Fast blink for valid Art-Net; slow blink for packet errors; off when idle or unused. |
| DMX input | Fast blink for valid DMX; slow blink for errors; off when idle or unused. |
| Wi-Fi | Solid when connected; slow blink in access-point mode; fast blink while connecting. |
| Direction | Slow blink for Art-Net → DMX; fast blink for DMX → Art-Net; solid for bidirectional mode. |

## Buttons

- **BOOT (GPIO 0):** Hold for 5 seconds to erase settings and restart.
- **AP (GPIO 23):** Press to open the configuration access point.