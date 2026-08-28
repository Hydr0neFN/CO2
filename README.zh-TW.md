[English](README.md) · **繁體中文**

# CO2 檯燈 + 空氣監測儀
<img width="1536" height="2048" alt="IMG_3062" src="removed-image" />
（燈具不在畫面中，照片中的螢幕隨後已被更換）
打造於木製底座中的 ESP32 檯燈：採用 **WS2812B NeoPixel 燈條**作為光源、**Sensirion SCD41** CO2 感測器與 **Bosch BME280** 溫濕度感測器，以及一個可顯示即時讀數與滾動式 5 小時 CO2 圖表的小型 **OLED**。它透過 **ESP-NOW 與廚房的雷達集線器連線** — 集線器會將感測器數據轉發至 HomeKit，並回傳開關燈指令與時鐘。

> **狀態：運作中。** 透過兩個按鈕進行本地控制；遠端控制與 HomeKit
> 整合則是透過配對的雷達集線器達成（此裝置本身無
> Wi-Fi/HomeKit — 純粹使用 ESP-NOW）。

## 硬體

| 項目 | 詳細資訊 |
|------|--------|
| MCU | ESP32 DoIT DevKit v1 (CPU @ 80 MHz) |
| 燈光 | WS2812B NeoPixel strip, **152 LEDs** |
| CO2 | Sensirion SCD41 (I2C) |
| 溫度／濕度 | Bosch BME280 (I2C) |
| 顯示器 | SSD1306 128×64 OLED (I2C) |
| 輸入 | 2× 輕觸按鈕 |

### 腳位對應

| 訊號 | GPIO |
|--------|------|
| NeoPixel data | 5 |
| **Wire0** I2C SDA / SCL (OLED @0x3C, BME280 @0x76) | 19 / 18 |
| **Wire1** I2C SDA / SCL (SCD41 CO2) | 17 / 16 |
| 按鈕 1 — 螢幕開／關 | 34 |
| 按鈕 2 — 檯燈亮度循環切換 | 35 |
| 狀態 LED（首次感測器讀取後熄滅） | 2 |

> SCD41 連接於**第二組 I2C 匯流排**（`Wire1`）；OLED 與 BME280 共用
> `Wire0`。

## 運作原理

- **檯燈** — 4 段亮度：`0` 關閉、`1` 100 %、`2` 50 %、`3` 15 %。顏色
  透過 mireds→Kelvin→RGB 轉換固定為暖白光（370 mireds ≈ 2700 K）。
  總電流消耗透過軟體等比例調降 RGB 限制在 **5000 mA** 以內。
  關閉檯燈時會記住最後一次非零檔位，並在開啟時恢復。
- **感測器** — 透過 I2C 讀取 CO2／溫度／濕度；若 SCD41 連續 60 秒
  未回傳資料，會被停止並重新啟動。CO2 讀數會對應至 5 級空氣品質指標。
- **顯示器** — 每 500 ms 重新整理一次：時間、CO2 狀態、溫度／濕度、ESP-NOW
  連線狀態，以及環形 **128 筆取樣的 CO2 歷史記錄**（~141 s/取樣 ≈ 5 小時）。
- **ESP-NOW (channel 6)** — 每 3 秒向 `FF:FF:FF:FF:FF:FF` 廣播一次 `CO2Packet`
  `{ int16 co2, float temp, float hum, uint8 lightOn }`。從雷達集線器接收
  `TimePacket`（Unix UTC → 本地時間，寫死為 `CET-1CEST`）與 `LightCommand`（開／關）。
- **按鈕** — GPIO 中斷採用 250 ms 防彈跳。

## 配對

此檯燈透過 ESP-NOW 與**廚房雷達集線器**（獨立儲存庫）通訊。兩者皆必須處於**頻道 6**
才能進行節點探索（peer discovery）；該頻道取決於集線器所連線的路由器。
此檯燈的數據與開關正是透過該集線器發布並整合至 Apple HomeKit。

## 建置與燒錄 (PlatformIO)

```bash
pio run -e esp32doit-devkit-v1 -t upload
pio device monitor -b 115200
```

程式庫（自動安裝）：Adafruit GFX、Adafruit SSD1306、Adafruit BME280、
SparkFun SCD4x、Adafruit NeoPixel。

## 注意事項

- `HomeSpan` 列於 `lib_deps` 中但**未使用** — HomeKit 是由雷達集線器處理，
  而非此裝置。可以將其從 `platformio.ini` 中移除。
- 頻道 6 與 `CET-1CEST` 時區為寫死設定。
- 本專案無 Wi-Fi 憑證／連線資訊（僅使用 ESP-NOW），因此無需清除。

## 授權條款

未指定授權條款 — 個人／參考專案。
