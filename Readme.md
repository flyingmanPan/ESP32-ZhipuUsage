# ZhipuAPIUsage

[中文说明](Readme_zh.md)

ESP32 + ILI9341 TFT monitor for [Zhipu AI](https://open.bigmodel.cn) / [Z.ai](https://z.ai) API usage quotas. Displays token consumption, MCP call counts, per-model breakdown, and hourly token usage chart on a 240×320 screen, refreshing every minute.

## Hardware

> **Buy the hardware kit on Taobao:** [ESP32 + ILI9341 TFT Display Kit](https://item.taobao.com/item.htm?id=818821158003)

| Component | Pin |
|-----------|-----|
| ESP32 DevKit | — |
| ILI9341 240×320 TFT | SPI HSPI |
| Backlight | GPIO 21 (PWM) |

| SPI Bus | SCLK | MOSI | MISO | DC | CS |
|---------|------|------|------|----|----|
| Display (HSPI) | 14 | 13 | 12 | 2 | 15 |

## Screen Layout

```
+------------------------+
| Zhipu Monitor   LEVEL  |
|------------------------|
| -- Token (5h) -- % rsT |
| [====================>] |
|------------------------|
| -- MCP (1M) -- 0/1000  |
| [========>           ] |
|------------------------|
| -- Models (25h) -- Xcl |
| glm-4-plus       12.5M |
| glm-4-flash       3.2M |
| glm-4.7          1.4M  |
|------------------------|
| |||||||||  ||||||||||  |
| |||||||||| ||||||||||  |
| |||||||||||||||||||||  |
| |||||||||||||||||||||  |
| |||||||||||||||||||||  |
|------------------------|
| updated 14:32  14:32:55|
+------------------------+
```

## Dependencies

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) 1.2+
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) 7.x
- ESP32 Arduino Core 3.x (bundled WiFi, HTTPClient, NetworkClientSecure)

## Setup

1. Copy libraries to `~/Documents/Arduino/libraries/`.

2. Copy `secrets.h.example` to `secrets.h` and fill in your credentials:

```cpp
// ZhipuAPIUsage/secrets.h
const char ssid[] = "YOUR_WIFI_SSID";
const char pass[] = "YOUR_WIFI_PASSWORD";
const char authToken[] = "YOUR_API_TOKEN";
const char baseDomain[] = "https://open.bigmodel.cn";  // or https://api.z.ai
```

> `secrets.h` is git-ignored and will not be committed.

3. Arduino IDE settings:
   - Board: **ESP32 Dev Module**
   - Upload Speed: 921600
   - Flash Size: 4MB
   - Partition Scheme: **Default** (no special partition needed without LVGL)

4. Upload and open Serial Monitor at **115200 baud**.

## API Endpoints

| Endpoint | Data |
|----------|------|
| `/api/monitor/usage/quota/limit` | Token %, MCP calls, level, `nextResetTime` |
| `/api/monitor/usage/model-usage` | Per-model tokens, hourly `tokensUsage` array (25 slots) |

## Features

- **Token quota bar** — full-width progress bar with percentage and reset countdown (`nextResetTime`) on the header line
- **MCP usage bar** — monthly call count with current/total on the header line
- **Model list** — up to 3 models with token totals; total call count on the header line
- **Hourly chart** — 25-bar column chart of per-hour token usage, auto-scaled to fill remaining screen space
- **Anti-flicker** — static layout drawn once in `setup()`; data updates use partial redraw with `startWrite()`/`endWrite()` batching
- **Clock** — live HH:MM:SS in the bottom-right, updated every second without full redraw

## Troubleshooting

| Problem | Solution |
|---------|----------|
| Won't compile: `secrets.h: No such file` | Copy `secrets.h.example` to `secrets.h` and edit credentials |
| `http.begin() FAILED` | Check WiFi credentials and signal strength |
| `getLocalTime FAILED` | NTP not synced yet; wait a few seconds or check DNS |
| `JSON parse error` | API response format changed; check serial output for raw response |
| Screen blank | Verify SPI wiring and backlight pin (GPIO 21) |

## Notes

- NTP sync uses `ntp6.aliyun.com` / `pool.ntp.org`, timezone UTC+8.
- Auto-refresh interval: 60 seconds.
- Serial output includes heartbeat logs every 10s with heap and WiFi status.

## Acknowledgments

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) — display and graphics driver
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) — JSON parsing
- API endpoints sourced from [openusage](https://github.com/robinebers/openusage) documentation

## License

[MIT](LICENSE)
