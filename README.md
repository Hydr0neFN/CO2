**English** · [繁體中文](README.zh-TW.md)

# CO2 Desk Lamp + Air Monitor

An ESP32 desk lamp built into a wooden base. It has a CO2 sensor, a
temperature/humidity sensor and an OLED for live air readings, and it works
over ESP-NOW with a kitchen radar hub.

<img width="1536" height="2048" alt="IMG_3062" src="removed-image" />
(The lamp is out of frame and the screen in pic is later replaced)

## At a glance

| | |
|---|---|
| Problem | A desk lamp that also shows the CO2 level of the room |
| What I built | Lamp with a **WS2812B NeoPixel strip**, a **Sensirion SCD41** CO2 sensor, a **Bosch BME280** for temperature/humidity, and a small **OLED** showing live readings and a rolling 5-hour CO2 graph |
| Result | 4 brightness stages, **152 LEDs**, draw limited by software to **5000 mA**; CO2 history of **128 samples** (~141 s/sample ≈ 5 h) |
| Stack | ESP32 DoIT DevKit v1 (CPU @ 80 MHz), Arduino + PlatformIO, ESP-NOW |
| Status | Working; repository archived. Local control through two buttons. |

## How it works

The lamp sends its sensor readings to the hub. The hub relays them into
HomeKit and sends back light on/off commands and the clock.

```
   Kitchen radar hub                  CO2 lamp (this repo)
  +-----------------------+          +------------------------+
  |  relays data to       |  ESP-NOW | SCD41  -> CO2          |
  |  HomeKit              | channel 6| BME280 -> temp / hum   |
  |  sends time + on/off  | -------> | OLED -> readings, 5 h  |
  +-----------------------+ <------- |        CO2 graph       |
                           CO2Packet | 2 buttons, NeoPixel    |
                           every 3 s | strip with 152 LEDs    |
                                     +------------------------+
```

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

The SCD41 sits on a **second I2C bus** (`Wire1`). The OLED and the BME280 share
`Wire0`.

## What I built

### Lamp

There are four brightness stages: `0` off, `1` 100 %, `2` 50 %, `3` 15 %.
Button 2 cycles the stages. The color is a fixed warm white
(370 mireds ≈ 2700 K), made with a mireds→Kelvin→RGB conversion. Total draw is
software-limited to **5000 mA** by scaling RGB down. When the lamp goes off,
the code remembers the last non-zero stage and restores it on.

### Sensors

The code reads CO2, temperature and humidity over I2C. If the SCD41 returns no
data for 60 s, the code stops it and restarts it. CO2 is mapped to a 5-level
air-quality scale.

### Display

The display refreshes every 500 ms. It shows the time, the CO2 status,
temperature/humidity, the ESP-NOW link status, and a circular **128-sample CO2
history** (~141 s/sample ≈ 5 h).

### ESP-NOW (channel 6)

The lamp broadcasts a `CO2Packet`
`{ int16 co2, float temp, float hum, uint8 lightOn }` every 3 s to
`FF:FF:FF:FF:FF:FF`. It receives a `TimePacket` (Unix UTC → local time,
hardcoded `CET-1CEST`) and a `LightCommand` (on/off) from the radar hub.

### Buttons

The buttons use GPIO interrupts with a 250 ms debounce.

## Pairing

This lamp talks to the **kitchen radar hub** (separate repo) over ESP-NOW. Both
must be on **channel 6** for peer discovery to work. The channel follows the
router the hub is joined to. The hub is what exposes this lamp's data and switch
to Apple HomeKit. The lamp itself has no Wi-Fi/HomeKit link; it is pure
ESP-NOW.

## Build / flash (PlatformIO)

```bash
pio run -e esp32doit-devkit-v1 -t upload
pio device monitor -b 115200
```

Libraries (auto-installed): Adafruit GFX, Adafruit SSD1306, Adafruit BME280,
SparkFun SCD4x, Adafruit NeoPixel.

## Limits and open items

- `HomeSpan` is listed in `lib_deps` but **not used**. HomeKit is handled by the
  radar hub, not this device. It can be removed from `platformio.ini`.
- Channel 6 and the `CET-1CEST` timezone are hardcoded.
- No Wi-Fi credentials in this project (ESP-NOW only), so nothing to scrub.

## License

MIT License. See [LICENSE](LICENSE).
