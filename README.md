**English** · [繁體中文](README.zh-TW.md)

# CO2 Desk Lamp + Air Monitor

A desk lamp built into a wooden base that also shows how much CO2 is in the room. It has 152 warm-white NeoPixels, an SCD41 CO2 sensor, a BME280, and a small OLED that keeps the last five hours of CO2. It never joins the Wi-Fi: a [kitchen radar board](https://github.com/Hydr0neFN/Kitchen) passes its readings to Apple Home over ESP-NOW.

<img src="docs/img/lamp-electronics.jpg" width="360" alt="The lamp electronics on a bench: an ESP32 dev board on a yellow carrier with two push buttons, wired by ribbon cable to a small screen">

*The electronics on the bench, lamp out of frame. The colour screen in this photo was replaced later; the firmware drives a 128×64 OLED.*

## What the screen says

| Where | What |
|---|---|
| Top, large | Time. `--:--` until the radar board has sent it |
| Middle left | CO2 in ppm and a one-word verdict, then temperature and humidity |
| Middle right | Link to the radar board: `NOW OK`, `NOW ...` (nothing heard yet), `NOW DEAD` (silent for 3 minutes), `NOW ERR` (ESP-NOW did not start) |
| Bottom | CO2 history: 128 points, one every 140.6 s, 5 hours in total, scaled to what is in the window |

Lamp and phone use the same CO2 steps under different names:

| CO2 (ppm) | OLED | Apple Home |
|---|---|---|
| under 600 | Fresh | Excellent |
| 600 to 999 | Good | Good |
| 1000 to 1499 | Fair | Fair |
| 1500 to 1999 | Poor | Inferior |
| 2000 and up | BAD! | Poor |

So "Poor" on the desk is "Inferior" on the phone.

## Full brightness is slightly less than full

Button 2 cycles off, 100 %, 50 %, 15 %, all at one warm white (370 mireds, about 2700 K). Before it lights the strip, the firmware estimates the current and scales anything over 5000 mA down. The 100 % stage trips that limit and comes out at about 83 %, so "50 %" is really about 60 % of the top stage.

<img src="docs/img/strip-current.png" width="640" alt="Estimated strip current: stage 1 asks for 6056 mA and is cut to 4983 mA, stage 2 draws 3016 mA, stage 3 draws 894 mA">

*The chart is calculated with the firmware's own formula (20 mA per channel), not measured.*

Turning the lamp on from the phone brings back the last stage that was not off.

## The link to the radar board

```mermaid
sequenceDiagram
    participant L as Lamp (ESP32)
    participant R as Kitchen radar (D1 Mini)
    participant H as Apple Home
    L->>R: CO2, temperature, humidity, lamp on/off (every 3 s)
    R->>L: time (at most once a minute)
    R->>H: sensor values (at most every 30 s)
    H->>R: "CO2 Light" switch
    R->>L: light on/off
```

The lamp sends to the broadcast address, which gets no real acknowledgement. That is why the screen reports the link from what comes back, and not from whether sending worked.

ESP-NOW runs on **channel 6**, fixed in the firmware. The radar board sits on whatever channel its router uses, so the router has to be on 6 too.

## Wiring

| Signal | GPIO |
|---|---|
| NeoPixel data | 5 |
| I2C bus 0, SDA / SCL: OLED (0x3C) and BME280 (0x76) | 19 / 18 |
| I2C bus 1, SDA / SCL: SCD41 alone | 17 / 16 |
| Button 1, screen on/off | 34 |
| Button 2, lamp stage | 35 |
| On-board LED (switched off after the first reading) | 2 |

The board is an ESP32 DoIT DevKit v1 clocked at 80 MHz. The buttons are interrupts with a 250 ms debounce, and the screen redraws every 500 ms. If the SCD41 goes quiet for 60 s, the firmware stops and restarts its measurement.

## Build and flash

```bash
pio run -e esp32doit-devkit-v1 -t upload
pio device monitor -b 115200
```

PlatformIO fetches the Adafruit and SparkFun libraries. The platform is pinned to pioarduino 55.03.37 in `platformio.ini`. There are no credentials to fill in.

Hard-coded: ESP-NOW channel 6 and the `CET-1CEST` time zone. `HomeSpan` is still listed in `lib_deps` but nothing uses it.

The repo is archived. MIT License, see [LICENSE](LICENSE).
