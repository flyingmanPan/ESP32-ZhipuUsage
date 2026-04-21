# AGENTS.md

## Project

Single-file Arduino sketch (`ESP32-ZhipuUsage.ino`) for ESP32 + ILI9341 240x320 TFT that displays Zhipu AI / Z.ai API usage (tokens, MCP calls, per-model breakdown, hourly chart), vLLM inference metrics (running/waiting requests, KV cache usage, token counts, prefix cache hit rate), and GitHub Copilot Pro usage (per-model premium requests, monthly billing trend). Zhipu/Copilot refresh every 60s; vLLM refreshes every 3s. Three pages auto-switch every 30s or via BOOT button.

## Build / Edit Cycle

- No CLI build, lint, test, or typecheck — compiled and uploaded via **Arduino IDE**.
- Arduino IDE settings: board = **ESP32 Dev Module**, upload speed 921600, flash 4MB, partition scheme **Default**.
- Do not run `lint`, `typecheck`, or `test` commands; none exist.

## Before Compiling

`secrets.h` must exist (git-ignored). Copy from `secrets.h.example` and fill in WiFi SSID/password, Zhipu API token, `baseDomain`, `vllmHost`/`vllmPort`, and `ghToken`/`ghUsername`.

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
- Three pages: Page 0 = Zhipu usage, Page 1 = vLLM metrics, Page 2 = Copilot Pro. Auto-switch every 30s (`PAGE_SWITCH_MS`), BOOT button toggles immediately (also flips rotation).
- vLLM metrics fetched via plain HTTP from `http://{vllmHost}:{vllmPort}/metrics` (Prometheus text format). Parsed line-by-line using `WiFiClient` streaming — no ArduinoJson, no full-body load. Refreshes every 3s (`VLLM_REFRESH_MS`) when on Page 1.
- vLLM metrics extracted: `num_requests_running`, `num_requests_waiting`, `kv_cache_usage_perc`, `prompt_tokens_total`, `generation_tokens_total`, `request_success_total` (stop+length), `prefix_cache_queries/hits_total`.
- Copilot Pro data fetched from two GitHub Billing API endpoints via HTTPS (`api.github.com`): `/users/{username}/settings/billing/premium_request/usage` (per-model breakdown) and `/users/{username}/settings/billing/usage` (monthly trend). Uses `ghToken` (GitHub PAT) and `ghUsername`. Refreshes every 60s with Zhipu data.
- Layout computed separately per page: `calcLayout()` / `calcLayoutVllm()` / `calcLayoutGh()`, `drawLayout()` / `drawLayoutVllm()` / `drawLayoutGh()`, `updateData()` / `updateDataVllm()` / `updateDataGh()`.

## Style

- C-style Arduino C++; no classes except the LGFX display wrapper.
- Global state variables prefixed with `g_`.
- Screen coordinates computed dynamically in `calcLayout()` based on font heights.
