[English](README.md) · **繁體中文**

# CO2 檯燈 + 空氣監測儀

一台做在木製底座裡的 ESP32 檯燈。內建 CO2 感測器、溫濕度感測器，還有一塊小 OLED 顯示即時空氣數據；跟廚房的雷達集線器之間用 ESP-NOW 通訊。

<img width="1536" height="2048" alt="IMG_3062" src="removed-image" />
（燈具不在畫面中，照片裡的螢幕後來換掉了）

## 重點一覽

| | |
|---|---|
| 解決什麼問題 | 一盞檯燈，順便顯示房間的 CO2 濃度 |
| 做了什麼 | **WS2812B NeoPixel 燈條**燈具、**Sensirion SCD41** CO2 感測器、**Bosch BME280** 溫濕度感測器，加上一塊小型 **OLED**，顯示即時讀數與滾動式 5 小時 CO2 圖表 |
| 結果 | 4 段亮度、**152 LEDs**，軟體把總電流限制在 **5000 mA** 以內；CO2 歷史 **128 筆取樣**（~141 s/取樣 ≈ 5 小時） |
| 技術組合 | ESP32 DoIT DevKit v1 (CPU @ 80 MHz)、Arduino + PlatformIO、ESP-NOW |
| 狀態 | 運作正常；儲存庫已封存。可用兩顆按鈕本地控制。 |

## 運作方式

檯燈把感測器讀數送給集線器，集線器轉發到 HomeKit，再把開關燈指令和時間送回檯燈。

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

SCD41 接在**第二組 I2C 匯流排**（`Wire1`），OLED 和 BME280 共用 `Wire0`。

## 實作內容

### 檯燈

亮度分 4 段：`0` 關閉、`1` 100 %、`2` 50 %、`3` 15 %，按鈕 2 依序切換。
顏色固定為暖白光（370 mireds ≈ 2700 K），用 mireds→Kelvin→RGB 換算出來。
總電流消耗由軟體等比調降 RGB 壓在 **5000 mA** 以內。關燈時程式會記住最後一次非零的檔位，開燈時再還原。

### 感測器

CO2、溫度、濕度都走 I2C 讀取。SCD41 連續 60 秒沒有回資料時，程式會先停止它再重新啟動。CO2 讀數會對應到 5 級空氣品質指標。

### 顯示器

每 500 ms 更新一次，畫面上有時間、CO2 狀態、溫度／濕度、ESP-NOW 連線狀態，以及環形 **128 筆取樣的 CO2 歷史記錄**（~141 s/取樣 ≈ 5 小時）。

### ESP-NOW（頻道 6）

檯燈每 3 秒向 `FF:FF:FF:FF:FF:FF` 廣播一次 `CO2Packet`
`{ int16 co2, float temp, float hum, uint8 lightOn }`，並從雷達集線器接收 `TimePacket`（Unix UTC → 本地時間，時區寫死為 `CET-1CEST`）和 `LightCommand`（開／關）。

### 按鈕

GPIO 中斷加上 250 ms 防彈跳。

## 配對

檯燈跟**廚房雷達集線器**（另一個儲存庫）透過 ESP-NOW 通訊。兩邊都要在**頻道 6** 才找得到對方（peer discovery）；這個頻道跟著集線器連的路由器走。檯燈的數據和開關就是由這台集線器送進 Apple HomeKit 的。檯燈本身沒有 Wi-Fi/HomeKit 連線，只有 ESP-NOW。

## 建置／燒錄（PlatformIO）

```bash
pio run -e esp32doit-devkit-v1 -t upload
pio device monitor -b 115200
```

程式庫（會自動安裝）：Adafruit GFX、Adafruit SSD1306、Adafruit BME280、SparkFun SCD4x、Adafruit NeoPixel。

## 限制與待辦

- `HomeSpan` 列在 `lib_deps` 裡但**沒用到**。HomeKit 是雷達集線器處理的，跟這台裝置無關，之後可以從 `platformio.ini` 移除。
- 頻道 6 和 `CET-1CEST` 時區都是寫死的。
- 這個專案沒有任何 Wi-Fi 憑證（只用 ESP-NOW），沒有東西要清掉。

## 授權

MIT License，詳見 [LICENSE](LICENSE)。
