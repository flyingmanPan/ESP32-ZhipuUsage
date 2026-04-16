# AGENTS.md

## Project

Single-file Arduino sketch (`ESP32-ZhipuUsage.ino`) for ESP32 + ILI9341 240x320 TFT that displays Zhipu AI / Z.ai API usage (tokens, MCP calls, per-model breakdown, hourly chart). Refreshes every 60s.

## Build / Edit Cycle

- No CLI build, lint, test, or typecheck — compiled and uploaded via **Arduino IDE**.
- Arduino IDE settings: board = **ESP32 Dev Module**, upload speed 921600, flash 4MB, partition scheme **Default**.
- Do not run `lint`, `typecheck`, or `test` commands; none exist.

## Before Compiling

`secrets.h` must exist (git-ignored). Copy from `secrets.h.example` and fill in WiFi SSID/password, Zhipu API token, and `baseDomain`.

## Dependencies (manual install to `~/Documents/Arduino/libraries/`)

- **LovyanGFX** 1.2+
- **ArduinoJson** 7.x
- ESP32 Arduino Core 3.x (bundled WiFi, HTTPClient, NetworkClientSecure)

## Architecture Notes

- Entire app lives in `ESP32-ZhipuUsage.ino` — display class, network fetch, layout, and loop.
- API endpoints (`/api/monitor/usage/quota/limit`, `/api/monitor/usage/model-usage`) are internal Zhipu dashboard endpoints, not from public API docs.
- `baseDomain` supports both `https://open.bigmodel.cn` and `https://api.z.ai`.
- HTTPS uses `setInsecure()` — no certificate verification.
- NTP hardcoded to UTC+8 (`configTime(8*3600, 0, ...)`).
- Display rotation is 2 (portrait 240x320).
- Anti-flicker: static layout drawn once in `setup()`; data updates use `startWrite()`/`endWrite()` batching.

## Style

- C-style Arduino C++; no classes except the LGFX display wrapper.
- Global state variables prefixed with `g_`.
- Screen coordinates computed dynamically in `calcLayout()` based on font heights.
