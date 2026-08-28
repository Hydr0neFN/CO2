**English** · [繁體中文](README.zh-TW.md)

# CO2 Desk Lamp + Air Monitor
<img width="1536" height="2048" alt="IMG_3062" src="removed-image" />
(The lamp is out of frame and the screen in pic is later replaced)
An ESP32 desk lamp built into a wooden base: a **WS2812B NeoPixel strip** for
light, a **Sensirion SCD41** CO2 sensor and a **Bosch BME280** for
temperature/humidity, and a small **OLED** showing live readings and a rolling
5-hour CO2 graph. It links to the kitchen **radar hub over ESP-NOW** — the hub
relays its sensors into HomeKit and sends back light on/off commands and the
clock.

> **Status: working.** Local control via two buttons; remote control + HomeKit
> exposure happen through the paired radar hub (this device itself has no
> Wi-Fi/HomeKit — it's pure ESP-NOW).

## Hardware

| Item | Detail |
|------|--------|
| MCU | ESP32 DoIT DevKit v1 (CPU @ 80 MHz) |
| Light | WS2812B NeoPixel strip, **152 LEDs** |
| CO2 | Sensirion SCD41 (I2C) |
| Temp/Humidity | Bosch BME280 (I2C) |
| Display | SSD1306 128×64 OLED (I2C) |
| Input | 2× tactile buttons |

### Pin map

| Signal | GPIO |
|--------|------|
| NeoPixel data | 5 |
| **Wire0** I2C SDA / SCL (OLED @0x3C, BME280 @0x76) | 19 / 18 |
| **Wire1** I2C SDA / SCL (SCD41 CO2) | 17 / 16 |
| Button 1 — screen on/off | 34 |
| Button 2 — lamp brightness cycle | 35 |
| Status LED (off after first sensor read) | 2 |

> The SCD41 sits on a **second I2C bus** (`Wire1`); the OLED and BME280 share
> `Wire0`.

## How it works

- **Lamp** — 4 brightness stages: `0` off, `1` 100 %, `2` 50 %, `3` 15 %. Color
  is a fixed warm white (370 mireds ≈ 2700 K) via a mireds→Kelvin→RGB
  conversion. Total draw is software-limited to **5000 mA** by scaling RGB down.
  Turning the lamp off remembers the last non-zero stage and restores it on.
- **Sensors** — CO2/temp/humidity read over I2C; the SCD41 is stopped/restarted
  if it returns no data for 60 s. CO2 is mapped to a 5-level air-quality scale.
- **Display** — refreshes every 500 ms: time, CO2 status, temp/humidity, ESP-NOW
  link status, and a circular **128-sample CO2 history** (~141 s/sample ≈ 5 h).
- **ESP-NOW (channel 6)** — broadcasts a `CO2Packet`
  `{ int16 co2, float temp, float hum, uint8 lightOn }` every 3 s to
  `FF:FF:FF:FF:FF:FF`. Receives a `TimePacket` (Unix UTC → local time, hardcoded
  `CET-1CEST`) and a `LightCommand` (on/off) from the radar hub.
- **Buttons** — 250 ms debounce on GPIO interrupts.

## Pairing

This lamp talks to the **kitchen radar hub** (separate repo) over ESP-NOW. Both
must be on **channel 6** for peer discovery to work; the channel follows the
router the hub is joined to. The hub is what exposes this lamp's data and switch
to Apple HomeKit.

## Build & flash (PlatformIO)

```bash
pio run -e esp32doit-devkit-v1 -t upload
pio device monitor -b 115200
```

Libraries (auto-installed): Adafruit GFX, Adafruit SSD1306, Adafruit BME280,
SparkFun SCD4x, Adafruit NeoPixel.

## Notes

- `HomeSpan` is listed in `lib_deps` but **not used** — HomeKit is handled by the
  radar hub, not this device. It can be removed from `platformio.ini`.
- Channel 6 and the `CET-1CEST` timezone are hardcoded.
- No Wi-Fi credentials in this project (ESP-NOW only), so nothing to scrub.

## License

No license specified — personal/reference project.
