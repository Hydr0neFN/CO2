[English](README.md) · **繁體中文**

# CO2 Desk Lamp + Air Monitor

一盞做在木頭底座裡的桌燈，順便顯示房間裡的 CO2 濃度。燈條是 152 顆暖白 NeoPixel，感測器是 SCD41（CO2）和 BME280，小 OLED 上保留最近五小時的 CO2 曲線。它完全不連 Wi-Fi，讀值透過 ESP-NOW 交給[廚房的雷達板](https://github.com/Hydr0neFN/Kitchen)，再由雷達板送進 Apple Home。

<img src="docs/img/lamp-electronics.jpg" width="360" alt="放在桌上的桌燈電路：黃色底板上的 ESP32 開發板和兩顆按鈕，用排線接到一片小螢幕">

*桌上的電路，燈本體不在畫面裡。照片中的彩色螢幕後來換掉了，韌體驅動的是 128×64 OLED。*

## 螢幕上有什麼

| 位置 | 內容 |
|---|---|
| 上方大字 | 時間。雷達板還沒傳來之前顯示 `--:--` |
| 中間左側 | CO2 濃度（ppm）加一個英文單字的評語，下一行是溫度、濕度 |
| 中間右側 | 與雷達板的連線：`NOW OK`、`NOW ...`（還沒收到過回音）、`NOW DEAD`（超過 3 分鐘沒消息）、`NOW ERR`（ESP-NOW 沒啟動） |
| 下方 | CO2 歷史：128 個點，每 140.6 秒一點，共 5 小時，縱軸依畫面內的資料自動縮放 |

桌燈和手機用同一組分級，叫法不同：

| CO2 (ppm) | OLED | Apple Home |
|---|---|---|
| 600 以下 | Fresh | 極佳 (Excellent) |
| 600 到 999 | Good | 良好 (Good) |
| 1000 到 1499 | Fair | 尚可 (Fair) |
| 1500 到 1999 | Poor | 不佳 (Inferior) |
| 2000 以上 | BAD! | 很差 (Poor) |

所以桌上寫「Poor」的時候，手機上是「Inferior」那一級。

## 全亮其實沒有全亮

按鈕 2 依序切換：關、100 %、50 %、15 %，色溫固定在暖白（370 mireds，約 2700 K）。韌體點燈前會先估電流，超過 5000 mA 就整體調暗。只有 100 % 這一段會超標，實際輸出約 83 %，因此「50 %」大約是最亮段的 60 %。

<img src="docs/img/strip-current.png" width="640" alt="估算的燈條電流：第 1 段要求 6056 mA、被壓到 4983 mA，第 2 段 3016 mA，第 3 段 894 mA">

*圖中數字是照韌體的公式算的（每通道 20 mA），沒有實測。*

從手機開燈時，會回到上一次使用的亮度段。

## 和雷達板怎麼溝通

```mermaid
sequenceDiagram
    participant L as 桌燈 (ESP32)
    participant R as 廚房雷達 (D1 Mini)
    participant H as Apple Home
    L->>R: CO2、溫濕度、燈的開關狀態（每 3 秒）
    R->>L: 時間（最多每分鐘一次）
    R->>H: 感測數值（最快每 30 秒）
    H->>R: 「CO2 Light」開關
    R->>L: 開燈／關燈
```

桌燈用廣播位址傳送，廣播收不到真正的 ACK，所以螢幕上的連線狀態看的是「有沒有東西傳回來」，不看送出成功與否。

ESP-NOW 固定用 **channel 6**。雷達板的頻道跟著它連的路由器走，所以路由器也要設在 6。

## 接線

| 訊號 | GPIO |
|---|---|
| NeoPixel 資料線 | 5 |
| I2C 第 0 組 SDA / SCL：OLED (0x3C)、BME280 (0x76) | 19 / 18 |
| I2C 第 1 組 SDA / SCL：SCD41 獨享 | 17 / 16 |
| 按鈕 1：螢幕開關 | 34 |
| 按鈕 2：切換亮度 | 35 |
| 板載 LED（讀到第一筆資料後關掉） | 2 |

主控是 ESP32 DoIT DevKit v1，時脈 80 MHz。兩顆按鈕走中斷、250 ms 去彈跳，螢幕每 500 ms 重畫一次。SCD41 超過 60 秒沒有資料，韌體會停掉量測再重新啟動。

## 編譯與燒錄

```bash
pio run -e esp32doit-devkit-v1 -t upload
pio device monitor -b 115200
```

Adafruit 和 SparkFun 的函式庫由 PlatformIO 自動下載，`platformio.ini` 把平台鎖在 pioarduino 55.03.37。沒有任何帳號密碼要填。

寫死的設定：ESP-NOW channel 6、時區 `CET-1CEST`。`lib_deps` 裡還留著 `HomeSpan`，但程式沒有用到。

這個 repo 已經封存。採用 MIT License，見 [LICENSE](LICENSE)。
