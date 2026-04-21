# ZhipuAPIUsage

[English](Readme.md)

用 ESP32 + 一块 ILI9341 小屏幕，实时监控 [智谱 AI](https://open.bigmodel.cn) / [Z.ai](https://z.ai) 的 API 用量、vLLM 推理指标、GitHub Copilot Pro 用量。三页自动轮播（30秒），也可以按 BOOT 键手动切换。

## 硬件

> **淘宝硬件套装链接：** [ESP32 + ILI9341 TFT 屏幕套装](https://item.taobao.com/item.htm?id=818821158003)

| 功能 | 引脚 |
|------|------|
| SPI SCLK | GPIO 14 |
| SPI MOSI | GPIO 13 |
| SPI MISO | GPIO 12 |
| DC | GPIO 2 |
| CS | GPIO 15 |
| 背光 | GPIO 21 |

## 三个页面

屏幕有三个页面，每 30 秒自动切换。按 BOOT 键（GPIO 0）立即切换（同时翻转屏幕方向）。

### 页面 0 — 智谱用量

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

- **Token 配额** — 百分比 + 重置倒计时，满宽进度条
- **MCP 用量** — 本月调用次数（已用/总量）
- **模型列表** — 最多 3 个模型，右边显示 token 消耗
- **小时柱状图** — 25 个时段的 token 用量趋势
- 每 60 秒刷新

### 页面 1 — vLLM 监控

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

- **运行/等待** — 当前请求队列
- **KV Cache** — 使用率百分比 + 进度条
- **Token 统计** — prompt tokens、generation tokens、总请求数、前缀缓存命中率
- **延迟** — TTFT、ITL（带 tokens/s）、E2E、prefill、decode 平均值
- 在此页面时每 3 秒刷新
- 需要一个运行中的 [vLLM](https://github.com/vllm-project/vllm) 服务器，开启 `/metrics` 端点（Prometheus 格式）

### 页面 2 — Copilot Pro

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

- **总请求数** — 数量 + 费用（$）
- **模型明细** — 最多 6 个模型，显示数量和费用
- **月度趋势** — 最多 4 个月，带柱状图
- 跟智谱数据一起每 60 秒刷新
- 需要 GitHub Personal Access Token（PAT），带 billing 读权限

## 怎么用

### 1. 装库

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) — 屏幕驱动
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) — JSON 解析

丢到 `~/Documents/Arduino/libraries/` 就行。

### 2. 填你的信息

把 `secrets.h.example` 复制一份改名叫 `secrets.h`，填上你的信息：

```cpp
// WiFi
const char ssid[] = "你家WiFi名";
const char pass[] = "你家WiFi密码";

// 智谱 AI / Z.ai
const char authToken[] = "你的API Token";
const char baseDomain[] = "https://open.bigmodel.cn";  // 用 Z.ai 就改成 https://api.z.ai

// vLLM（没有 vLLM 服务器就不用改）
const char vllmHost[] = "192.168.1.100";
const int  vllmPort   = 8000;

// GitHub Copilot Pro（不用 Copilot 就不用改）
const char ghToken[]    = "你的GitHub PAT Token";
const char ghUsername[] = "你的GitHub用户名";
```

放心，`secrets.h` 已经加到 `.gitignore` 里了，不会被提交上去。

### 3. 烧录

- 开发板：**ESP32 Dev Module**
- 上传速度：921600
- Flash 大小：4MB
- 分区方案：**Default**

烧录完打开串口监视器，波特率 **115200**。

## API 接口

### 智谱 AI

| 接口 | 数据 |
|------|------|
| `/api/monitor/usage/quota/limit` | Token 百分比、MCP 用量、账号等级、重置倒计时 |
| `/api/monitor/usage/model-usage` | 每个模型的 token 消耗、25 小时逐小时用量 |

### vLLM（Prometheus `/metrics`）

| 指标 | 数据 |
|------|------|
| `num_requests_running` | 运行中请求数 |
| `num_requests_waiting` | 等待中请求数 |
| `kv_cache_usage_perc` | KV 缓存使用率（0–1） |
| `prompt_tokens_total` | 总 prompt tokens |
| `generation_tokens_total` | 总 generation tokens |
| `request_success_total` | 完成请求数（stop + length） |
| `prefix_cache_queries/hits_total` | 前缀缓存命中率 |
| `time_to_first_token_seconds` | TTFT sum/count |
| `inter_token_latency_seconds` | ITL sum/count |
| `e2e_request_latency_seconds` | E2E 延迟 sum/count |
| `request_prefill/decode_time_seconds` | prefill/decode 耗时 sum/count |

### GitHub Billing API

| 接口 | 数据 |
|------|------|
| `/users/{username}/settings/billing/premium_request/usage` | 每个模型的 premium 请求数 |
| `/users/{username}/settings/billing/usage` | 月度账单趋势 |

## 特性

- **防闪烁** — 静态布局只画一次，数据更新只刷变化的区域
- **实时时钟** — 右下角 HH:MM:SS，每 500ms 更新
- **页面切换** — 30 秒自动轮播，BOOT 键立即切换 + 翻转屏幕
- **非阻塞请求** — 状态机驱动，每次只发一个请求，6 秒超时
- **HTTPS** — 使用 `setInsecure()`（不验证证书）；vLLM 用 HTTP

## 遇到问题

| 现象 | 怎么搞 |
|------|--------|
| 编译报错 `secrets.h: No such file` | 把 `secrets.h.example` 复制一份改名叫 `secrets.h`，填好信息 |
| `http.begin() FAILED` | WiFi 没连上，检查密码和信号 |
| `getLocalTime FAILED` | NTP 还没同步上，等几秒就好 |
| `JSON parse error` | API 返回格式变了，看串口打出来的原始响应 |
| 屏幕不亮 | 检查接线，特别是背光引脚 GPIO 21 |
| vLLM 数据全是 `--` | 检查 `vllmHost`/`vllmPort`，确认 vLLM 服务器在跑且开了 `/metrics` |
| Copilot 数据全是 `--` | 检查 `ghToken` 有 billing 读权限，`ghUsername` 是否正确 |

## 鸣谢

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) — 屏幕驱动
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) — JSON 解析
- API 接口信息来自 [openusage](https://github.com/robinebers/openusage) 项目

## 开源协议

[MIT](LICENSE)，随便用。
