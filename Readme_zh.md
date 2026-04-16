# ZhipuAPIUsage

[English](Readme.md)

用 ESP32 + 一块 ILI9341 小屏幕，实时监控[智谱 AI](https://open.bigmodel.cn) / [Z.ai](https://z.ai) 的 API 用量。Token 用了多少、MCP 调了几次、每个模型花了多少 token、每小时用量趋势图，一块小屏幕全搞定，每分钟自动刷新。

## 屏幕长什么样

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

- 顶栏：标题 + 账号等级
- Token 条：百分比 + 重置倒计时在同一行，下面是满宽进度条
- MCP 条：本月 MCP 调用量，用了多少/总共多少
- 模型列表：最多 3 个模型，右边显示各自的 token 消耗；调用总数在标题行右对齐
- 柱状图：25 个小时时段的 token 用量，自动缩放占满剩余空间
- 底栏：上次更新时间 + 实时时钟（每秒刷新，不闪）

## 需要什么硬件

> **淘宝硬件套装链接：** [ESP32 + ILI9341 TFT 屏幕套装](https://item.taobao.com/item.htm?id=818821158003)

- 一块 ESP32 开发板
- 一块 ILI9341 240×320 TFT 屏幕（SPI 接口）

接线：

| 功能 | 引脚 |
|------|------|
| SPI SCLK | GPIO 14 |
| SPI MOSI | GPIO 13 |
| SPI MISO | GPIO 12 |
| DC | GPIO 2 |
| CS | GPIO 15 |
| 背光 | GPIO 21 |

## 怎么用

### 1. 装库

把这两个库装到 Arduino IDE 里：

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) — 屏幕驱动
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) — 解析 API 返回的 JSON

直接丢到 `~/Documents/Arduino/libraries/` 就行。

### 2. 填你的信息

把 `secrets.h.example` 复制一份，改名叫 `secrets.h`，填上你的 WiFi 和 API 信息：

```cpp
const char ssid[] = "你家WiFi名";
const char pass[] = "你家WiFi密码";
const char authToken[] = "你的API Token";
const char baseDomain[] = "https://open.bigmodel.cn";  // 用 Z.ai 就改成 https://api.z.ai
```

放心，`secrets.h` 已经加到 `.gitignore` 里了，不会被提交上去。

### 3. 烧录

Arduino IDE 里选好设置：

- 开发板：**ESP32 Dev Module**
- 上传速度：921600
- Flash 大小：4MB
- 分区方案：**Default**（不需要 Huge APP，没用 LVGL）

烧录完打开串口监视器，波特率 **115200**。

## 它在后台干了什么

每 60 秒自动拉一次数据，调的是智谱内部用量查询接口（不是公开 API 文档里的，是网页端自己用的）：

| 接口 | 拿什么数据 |
|------|-----------|
| `/api/monitor/usage/quota/limit` | Token 百分比、MCP 用量、账号等级、重置倒计时 |
| `/api/monitor/usage/model-usage` | 每个模型的 token 消耗、25 小时的逐小时 token 用量 |

时间同步用的 `ntp6.aliyun.com`，时区 UTC+8。

串口每 10 秒打一次内存和 WiFi 状态，方便排查问题。

## 遇到问题

| 现象 | 怎么搞 |
|------|--------|
| 编译报错 `secrets.h: No such file` | 把 `secrets.h.example` 复制一份改名叫 `secrets.h`，填好信息 |
| `http.begin() FAILED` | WiFi 没连上，检查密码和信号 |
| `getLocalTime FAILED` | NTP 还没同步上，等几秒就好，或者看看 DNS 有没有问题 |
| `JSON parse error` | API 返回格式变了，看串口打出来的原始响应 |
| 屏幕不亮 | 检查接线，特别是背光引脚 GPIO 21 |
| 屏幕闪得厉害 | 正常现象已优化，静态布局只画一次，数据更新只刷变化的区域 |

## 鸣谢

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) — 屏幕驱动，很好用
- [ArduinoJson](https://github.com/bmeurer/ArduinoJson) — JSON 解析
- API 接口信息来自 [openusage](https://github.com/robinebers/openusage) 项目

## 开源协议

[MIT](LICENSE)，随便用。
