# RePager

[简体中文](README.md) · **English**

**A Wi-Fi pager built around an ESP32-S3.** Each message fits in 64 characters. When a note arrives, an amber LED flashes three times, then slowly pulses. Turn the knob to pick a message and press to read it.

![RePager v1 on a breadboard, displaying a message that arrived while the device was offline](docs/repager-v1.jpg)

*The first working prototype. The firmware now adds a clock, bold text and three lines of text in the reading view.*

[Build the first version](docs/build-v1.en.md) · [Host a mailbox](docs/server.en.md) · [MIT license](LICENSE)

## Why a pager?

I wanted a little device that gives waiting for a letter and opening it a place of their own. Your phone stays quiet. Switch the pager off and your messages wait on the server. Switch it on and they arrive over Wi-Fi.

## What works in v1

| Feature | Behavior |
| --- | --- |
| Delivery | Send from a computer over SSH. The pager polls over HTTPS about every 15 seconds when idle. It acknowledges delivery after saving the message locally. There is no read receipt. |
| Inbox | Holds 12 messages across reboots. The oldest read message is replaced first. If all 12 are unread, new mail waits on the server. |
| Controls | Turn to select, press to open, turn to scroll and press or hold to return. Hold for about 0.65 seconds in the inbox to open settings. |
| Display and alerts | Gray-green display, bold Chinese and Latin text, adjustable LED and display levels. Settings survive power loss. |
| NFC | Write a single UTF-8 NDEF text record with a phone and read it on the NFC page. A phone can also read the tag back. |
| Clock and weather | Network time in UTC+8. An optional server timer sends tomorrow’s forecast at 21:00 China time. |

This USB-powered breadboard prototype serves one device per mailbox. It requires your own server for remote delivery. V1 has no on-device reply editor, phone push notifications or NFC-to-cloud forwarding. The camera, SD card and battery management are unused. Weather messages and some example content are in Chinese.

## Get started

1. Follow the [wiring and local test guide](docs/build-v1.en.md). You can try the controls and NFC before setting up a server.
2. Build in a PlatformIO terminal. The first build downloads the dependencies.

```sh
git clone https://github.com/baigei0710/RePager.git
cd RePager
pio run
```

3. Follow the [mailbox guide](docs/server.en.md) to configure your domain, flash the device, provision Wi-Fi and send your first offline message.

## Source map

- [src/main.cpp](src/main.cpp) handles the screen, encoder, LED and NFC. [src/cloud.h](src/cloud.h) handles Wi-Fi, time, delivery and local storage.
- [server](server) contains the Python service, SQLite queue, Nginx snippet and optional forecast job.
- [tools](tools) contains serial provisioning and a Windows sender.

## License and credits

Original code and documentation are available under the [MIT license](LICENSE). Third-party components retain their own licenses. These include [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library), the [ST7789 driver](https://github.com/adafruit/Adafruit-ST7735-Library), [U8g2 for Adafruit GFX](https://github.com/olikraus/U8g2_for_Adafruit_GFX) and the WenQuanYi bitmap font. Check the font and library licenses before distributing firmware binaries. The bundled public trust anchor is [ISRG Root X1](https://letsencrypt.org/certificates/). Forecast data from [Open-Meteo](https://open-meteo.com/) is translated, rounded and abbreviated under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
