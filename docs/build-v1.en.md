# Build RePager v1 on a breadboard

[简体中文](build-v1.md) · [English home](../README.en.md) · [Mailbox setup](server.en.md)

The acceptance test is simple. Switch off the pager, send a note from your computer, then power it up. The amber LED should flash and the note should appear in the inbox. Start with the local checks below.

![The first working RePager, powered through the TTL USB port](repager-v1.jpg)

## Parts

| Qty | Part | Prototype details |
| --- | --- | --- |
| 1 | GOOUUU ESP32-S3-CAM V1.5 | CH340 TTL port, 8 MB flash profile, no PSRAM required |
| 1 | 2.25-inch SPI TFT | 76 × 284 pixels, ST7789 compatible, used in landscape |
| 1 | ST25DV dynamic NFC tag | I²C breakout with antenna. The pictured board says ST25DV16 but its chip reported ST25DV04K, 512 bytes |
| 1 | Quadrature rotary encoder | Channels A and B plus an independent normally open push switch |
| 1 each | Amber LED and 470 Ω resistor | Ordinary two-lead LED |
| 2 | 4.7 kΩ resistors | Omit if the breakout already has suitable I²C pull-ups |
| Assorted | Breadboard, jumpers, headers, fine wire | USB data cable and soldering tools for the switch leads |

## Wiring

Disconnect power before wiring or checking continuity. Use 3.3 V logic and a shared ground. Breadboard rails may be split in the middle and on opposite sides. Bridge positive rails together and ground rails together where needed. After powering up, check the DC voltage at the module’s own VIN and GND pads.

| Module | Pin | ESP32-S3 connection |
| --- | --- | --- |
| TFT | VCC, GND | 3V3, GND |
| TFT | SCL, SDA | GPIO38 (SPI clock), GPIO39 (MOSI) |
| TFT | RES, DC, CS | GPIO40, GPIO41, GPIO42 |
| TFT | BLK | Leave open on the pictured module. Only consider GPIO20 if the breakout accepts logic-level PWM |
| NFC | VIN, GND | 3V3, GND |
| NFC | SDA, SCL | GPIO1, GPIO2. Pull each line up to 3V3 through its own 4.7 kΩ resistor |
| NFC | GPO, VEH | Leave disconnected |
| Encoder board | VCC, GND | 3V3, GND |
| Encoder | A, B | GPIO14, GPIO21 |
| Encoder | C | Already grounded on this breakout. Leave its header pin unused. Check the datasheet for a bare encoder |
| Push switch | Two isolated contacts | GPIO47 and GND, active low |
| LED | Anode, cathode | GPIO19 through 470 Ω to anode, cathode to GND |

The TFT uses SPI even though its pins say SDA and SCL. The NFC board uses I²C. Leave the SD card unused because it shares GPIO38–40. GPIO19 and GPIO20 share native USB functions. Use the **TTL** port for power and flashing and leave OTG disconnected. With BLK open, the LCD setting adjusts the background color only. Do not power a bare backlight from a GPIO.

### Finding the push switch

The board in the photo exposes VCC, GND, A, C and B. C has continuity to ground even when released. With the board removed and unpowered, probe the two solder joints on the encoder body nearest the power header. Confirm that they are open when released, shorted when pressed and isolated from both supply pins. Solder one lead to GPIO47 and the other to ground. Do not use the power header as the switch. If your breakout has an SW output, check its voltage and pinout first.

## Flash and check locally

The prototype used Windows, VS Code, PlatformIO Core 6.2.0 and Arduino C++. Run from the repository root. If your server is ready, [configure its hostname](server.en.md#firmware-and-wi-fi) first to avoid flashing twice.

```sh
pio device list
pio run
pio run -t upload --upload-port COM4
pio device monitor -p COM4 -b 115200
```

Replace COM4 with your TTL serial port. Close the monitor before uploading or provisioning. On an unconfigured board, look for SETUP and an empty inbox. Hold the knob, turn to LED, press, turn to change brightness and press again to save. Hold to exit. Try the same steps on LCD.

Use NFC Tools on a phone to write one Text record such as “Home safe”. Move the phone away and hold the knob to reach the NFC page. Press to enable scrolling. V1 reads a single short UTF-8 NDEF Text record up to 64 code points. A blank tag may need Type 5 NDEF formatting with a compatible tool first. Formatting erases existing contents. Do not lock the tag. The firmware reads the tag locally and does not forward the text to the server.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Lit white screen | Check all five SPI wires and 3V3. The prototype uses 10 MHz, init(76,284), rotation 1 and invertDisplay(false). The library computes the landscape offset (18,82). |
| Washed-out colors | Look at the screen head-on and compare viewing angles before changing inversion. |
| Rotation works but presses do not | Verify that GPIO47 reaches the switch. Swap A and B with power off to reverse direction. For different detent counts, adjust both ticks calculations in main.cpp. |
| Phone sees NFC but the ESP32 does not | A phone can power the RF side passively. Check VIN at the board, shared ground, pull-ups and SDA/SCL order. The 7-bit addresses are 0x53 and 0x57. |
| Question marks | The font covers common Simplified Chinese and Latin characters. Four-byte characters render as question marks. |
