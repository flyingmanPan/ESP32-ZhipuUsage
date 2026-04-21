# ZhipuAPIUsage

[中文说明](Readme_zh.md)

ESP32 + ILI9341 TFT monitor for [Zhipu AI](https://open.bigmodel.cn) / [Z.ai](https://z.ai) API usage quotas, vLLM inference metrics, and GitHub Copilot Pro usage. Three pages auto-switch every 30 seconds or toggle via the BOOT button.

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

## Pages

The display has three pages that auto-switch every 30 seconds. Press the BOOT button (GPIO 0) to switch immediately (also flips screen rotation).

### Page 0 — Zhipu Monitor

```
+------------------------+
| Zhipu Monitor   LEVEL  |
|------------------------|
| -- Token (5h) -- % rsT |
| [====================>] |
|------------------------|
| -- MCP (1M) -- 0/1000  |
|------------------------|
| -- Models (25h) -- Xcl |
| glm-4-plus       12.5M |
| glm-4-flash       3.2M |
| glm-4.7          1.4M  |
|------------------------|
| |||||||||  ||||||||||  |
| |||||||||||||||||||||  |
|------------------------|
| updated 14:32  14:32:55|
+------------------------+
```

- **Token quota bar** — percentage + reset countdown, full-width progress bar
- **MCP usage** — monthly call count (current/total)
- **Model list** — up to 3 models with token totals
- **Hourly chart** — 25-bar column chart of per-hour token usage
- Refreshes every 60 seconds

### Page 1 — vLLM Monitor

```
+------------------------+
| vLLM Monitor           |
|------------------------|
| Running    3           |
| Waiting    1           |
|------------------------|
| -- KV Cache --  45.2%  |
| 45.2%                  |
| [==========>         ] |
|------------------------|
| Prompt     12.5M       |
| Gen        3.2M        |
| Requests   1024        |
| Pfx Cache  87.3%       |
|------------------------|
| -- Latency (avg) --    |
| TTFT       0.23s       |
| ITL        12.3ms  81t/s|
| E2E        1.5s        |
| Prefill    0.15s       |
| Decode     1.2s        |
|------------------------|
| updated 14:32  14:32:55|
+------------------------+
```

- **Running / Waiting** — current request queue
- **KV Cache** — usage percentage with progress bar
- **Token stats** — prompt tokens, generation tokens, total requests, prefix cache hit rate
- **Latency** — TTFT, ITL (with tokens/s), E2E, prefill, decode averages
- Refreshes every 3 seconds when on this page
- Requires a [vLLM](https://github.com/vllm-project/vllm) server with `/metrics` endpoint (Prometheus format)

### Page 2 — Copilot Pro

```
+------------------------+
| Copilot Pro            |
|------------------------|
| Requests   234  $12.50 |
|------------------------|
| -- Models (this month) --|
| gpt-4o      120  $6.00 |
| claude-3.5   80  $4.50 |
| o1           34  $2.00 |
|------------------------|
| -- Monthly Trend --    |
| 2026-01  234  [=====> ]|
| 2025-12  189  [====  ]|
| 2025-11  156  [===   ]|
|------------------------+
| updated 14:32  14:32:55|
+------------------------+
```

- **Total requests** — count and gross amount ($)
- **Per-model breakdown** — up to 6 models with quantity and cost
- **Monthly trend** — up to 4 months with bar chart
- Refreshes every 60 seconds with Zhipu data
- Requires a GitHub Personal Access Token (PAT) with `billing` scope

## Dependencies

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) 1.2+
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) 7.x
- ESP32 Arduino Core 3.x (bundled WiFi, HTTPClient, NetworkClientSecure)

## Setup

1. Copy libraries to `~/Documents/Arduino/libraries/`.

2. Copy `secrets.h.example` to `secrets.h` and fill in your credentials:

```cpp
// ZhipuAPIUsage/secrets.h

// WiFi
const char ssid[] = "YOUR_WIFI_SSID";
const char pass[] = "YOUR_WIFI_PASSWORD";

// Zhipu AI / Z.ai
const char authToken[] = "YOUR_API_TOKEN";
const char baseDomain[] = "https://open.bigmodel.cn";  // or https://api.z.ai

// vLLM (leave as-is if you don't have a vLLM server)
const char vllmHost[] = "192.168.1.100";
const int  vllmPort   = 8000;

// GitHub Copilot Pro (leave as-is if you don't use Copilot)
const char ghToken[]    = "YOUR_GITHUB_PAT_TOKEN";
const char ghUsername[] = "YOUR_GITHUB_USERNAME";
```

> `secrets.h` is git-ignored and will not be committed.

3. Arduino IDE settings:
   - Board: **ESP32 Dev Module**
   - Upload Speed: 921600
   - Flash Size: 4MB
   - Partition Scheme: **Default** (no special partition needed without LVGL)

4. Upload and open Serial Monitor at **115200 baud**.

## API Endpoints

### Zhipu AI

| Endpoint | Data |
|----------|------|
| `/api/monitor/usage/quota/limit` | Token %, MCP calls, level, `nextResetTime` |
| `/api/monitor/usage/model-usage` | Per-model tokens, hourly `tokensUsage` array (25 slots) |

### vLLM (Prometheus `/metrics`)

| Metric | Data |
|--------|------|
| `num_requests_running` | Running requests |
| `num_requests_waiting` | Waiting requests |
| `kv_cache_usage_perc` | KV cache usage (0–1) |
| `prompt_tokens_total` | Total prompt tokens |
| `generation_tokens_total` | Total generation tokens |
| `request_success_total` | Completed requests (stop + length) |
| `prefix_cache_queries/hits_total` | Prefix cache hit rate |
| `time_to_first_token_seconds` | TTFT sum/count |
| `inter_token_latency_seconds` | ITL sum/count |
| `e2e_request_latency_seconds` | E2E latency sum/count |
| `request_prefill/decode_time_seconds` | Prefill/decode time sum/count |

### GitHub Billing API

| Endpoint | Data |
|----------|------|
| `/users/{username}/settings/billing/premium_request/usage` | Per-model premium requests |
| `/users/{username}/settings/billing/usage` | Monthly billing trend |

## Features

- **Anti-flicker** — static layout drawn once in `setup()`; data updates use partial redraw with `startWrite()`/`endWrite()` batching
- **Clock** — live HH:MM:SS in the bottom-right, updated every 500ms without full redraw
- **Page switching** — auto-switch every 30s, BOOT button for instant switch + rotation flip
- **Non-blocking fetch** — state-machine based fetch cycle, one request per phase with 6s timeout
- **HTTPS** — uses `setInsecure()` (no certificate verification); plain HTTP for vLLM metrics

## Troubleshooting

| Problem | Solution |
|---------|----------|
| Won't compile: `secrets.h: No such file` | Copy `secrets.h.example` to `secrets.h` and edit credentials |
| `http.begin() FAILED` | Check WiFi credentials and signal strength |
| `getLocalTime FAILED` | NTP not synced yet; wait a few seconds or check DNS |
| `JSON parse error` | API response format changed; check serial output for raw response |
| Screen blank | Verify SPI wiring and backlight pin (GPIO 21) |
| vLLM data shows `--` | Check `vllmHost`/`vllmPort` and that vLLM server is running with `/metrics` endpoint |
| Copilot data shows `--` | Check `ghToken` has billing read scope and `ghUsername` is correct |

## Notes

- NTP sync uses `ntp6.aliyun.com` / `pool.ntp.org`, timezone UTC+8.
- Serial output includes heartbeat logs every 10s with heap and WiFi status.

## Acknowledgments

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) — display and graphics driver
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) — JSON parsing
- API endpoints sourced from [openusage](https://github.com/robinebers/openusage) documentation

## License

[MIT](LICENSE)
