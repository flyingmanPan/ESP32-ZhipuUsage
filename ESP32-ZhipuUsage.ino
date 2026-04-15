#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

#include "secrets.h"

class LGFX : public lgfx::LGFX_Device
{
  lgfx::Panel_ILI9341 _panel_instance;
  lgfx::Bus_SPI _bus_instance;
  lgfx::Light_PWM _light_instance;

public:
  LGFX(void)
  {
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host = HSPI_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 55000000;
      cfg.freq_read = 20000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = 1;
      cfg.pin_sclk = 14;
      cfg.pin_mosi = 13;
      cfg.pin_miso = 12;
      cfg.pin_dc = 2;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs = 15;
      cfg.pin_rst = -1;
      cfg.pin_busy = -1;
      cfg.memory_width = 240;
      cfg.memory_height = 320;
      cfg.panel_width = 240;
      cfg.panel_height = 320;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits = 1;
      cfg.readable = true;
      cfg.invert = false;
      cfg.rgb_order = false;
      cfg.dlen_16bit = false;
      cfg.bus_shared = true;
      _panel_instance.config(cfg);
    }
    {
      auto cfg = _light_instance.config();
      cfg.pin_bl = 21;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      _light_instance.config(cfg);
      _panel_instance.setLight(&_light_instance);
    }
    setPanel(&_panel_instance);
  }
};

LGFX tft;

#define COLOR_BG       TFT_BLACK
#define COLOR_FG       TFT_WHITE
#define COLOR_DIM      0x8410
#define COLOR_ACCENT   0x04FF
#define COLOR_BAR_BG   0x2104
#define COLOR_BAR_FG   0x04FF
#define COLOR_WARN     0xFD20
#define COLOR_ERROR    0xF800

#define FONT_SM  2
#define FONT_MD  4

static int FH_MD;
static int FH_SM;

static int Y_HLINE1;
static int Y_TOKEN_HDR;
static int Y_TOKEN_BAR;
static int Y_HLINE2;
static int Y_MCP_HDR;
static int Y_MCP_BAR;
static int Y_HLINE3;
static int Y_MODEL_HDR;
static int Y_MODEL_LIST;
static int Y_MODEL_END;
static int Y_HLINE4;
static int Y_CHART;
static int Y_CHART_H;
static int Y_STATUS;

#define CHART_SLOTS 25
#define CHART_X     2
#define CHART_W     236
#define CHART_BAR_W 8
#define CHART_SLOT  9

static char g_level[16] = "";
static int  g_token_pct = -1;
static long long g_next_reset_ms = 0;
static char g_reset_buf[32] = "";
static int  g_mcp_pct = -1;
static char g_mcp_pct_text[32] = "";
static int  g_call_count = -1;
static char g_model_names[256] = "";
static char g_model_tokens[256] = "";
static char g_call_buf[32] = "";
static char g_time_buf[32] = "";
static char g_clock_buf[16] = "--:--:--";
static bool g_data_loaded = false;
static long long g_hourly_tokens[CHART_SLOTS];
static int g_hourly_count = 0;
static long long g_hourly_max = 0;

unsigned long lastRefresh = 0;
unsigned long lastHeartbeat = 0;
const unsigned long refreshInterval = 60000;

void calcLayout()
{
  tft.setTextFont(FONT_MD);
  FH_MD = tft.fontHeight();
  tft.setTextFont(FONT_SM);
  FH_SM = tft.fontHeight();

  int y = 2;
  y += FH_MD + 2;
  Y_HLINE1 = y;
  y += 3;

  Y_TOKEN_HDR = y;
  y += FH_SM + 1;
  Y_TOKEN_BAR = y;
  y += 14;
  Y_HLINE2 = y;
  y += 3;

  Y_MCP_HDR = y;
  y += FH_SM + 1;
  Y_MCP_BAR = y;
  y += 14;
  Y_HLINE3 = y;
  y += 3;

  Y_MODEL_HDR = y;
  y += FH_SM + 1;
  Y_MODEL_LIST = y;
  Y_MODEL_END = y + 3 * FH_SM;

  Y_HLINE4 = Y_MODEL_END + 2;
  Y_CHART = Y_HLINE4 + 2;
  Y_STATUS = 320 - FH_SM - 2;
  Y_CHART_H = Y_STATUS - 4 - Y_CHART;
}

void drawText(int x, int y, const char *text, int fontId = FONT_SM, uint16_t color = COLOR_FG)
{
  tft.setTextFont(fontId);
  tft.setTextColor(color, COLOR_BG);
  tft.setTextDatum(top_left);
  tft.drawString(text, x, y);
}

void drawTextRight(int x, int y, const char *text, int fontId = FONT_SM, uint16_t color = COLOR_FG)
{
  tft.setTextFont(fontId);
  tft.setTextColor(color, COLOR_BG);
  tft.setTextDatum(top_right);
  tft.drawString(text, x, y);
}

uint16_t getBarColor(int pct)
{
  if (pct > 80) return COLOR_ERROR;
  if (pct > 50) return COLOR_WARN;
  return COLOR_BAR_FG;
}

void updateResetBuf()
{
  if (g_next_reset_ms <= 0)
  {
    g_reset_buf[0] = '\0';
    return;
  }
  struct timeval tv;
  gettimeofday(&tv, NULL);
  long long now_ms = (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
  long long diff = (g_next_reset_ms - now_ms) / 1000;
  if (diff <= 0)
  {
    snprintf(g_reset_buf, sizeof(g_reset_buf), "reset 0m");
    return;
  }
  int h = (int)(diff / 3600);
  int m = (int)((diff % 3600) / 60);
  if (h > 0)
    snprintf(g_reset_buf, sizeof(g_reset_buf), "reset %dh%dm", h, m);
  else
    snprintf(g_reset_buf, sizeof(g_reset_buf), "reset %dm", m);
}

void drawLayout()
{
  tft.fillScreen(COLOR_BG);
  tft.startWrite();

  drawText(2, 2, "Zhipu Monitor", FONT_MD);
  tft.drawFastHLine(0, Y_HLINE1, 240, COLOR_DIM);
  drawText(2, Y_TOKEN_HDR, "-- Token (5h) --", FONT_SM, COLOR_DIM);
  tft.drawFastHLine(0, Y_HLINE2, 240, COLOR_DIM);
  drawText(2, Y_MCP_HDR, "-- MCP (1 Month) --", FONT_SM, COLOR_DIM);
  tft.drawFastHLine(0, Y_HLINE3, 240, COLOR_DIM);
  drawText(2, Y_MODEL_HDR, "-- Models (25h) --", FONT_SM, COLOR_DIM);
  tft.drawFastHLine(0, Y_HLINE4, 240, COLOR_DIM);
  tft.drawFastHLine(0, Y_STATUS - 4, 240, COLOR_DIM);

  tft.endWrite();
}

void updateData()
{
  tft.startWrite();

  drawTextRight(238, 4, g_level, FONT_SM, COLOR_WARN);

  updateResetBuf();
  tft.setTextFont(FONT_SM);
  tft.setTextColor(COLOR_BG, COLOR_BG);
  tft.setTextDatum(top_right);
  tft.drawString("                              ", 238, Y_TOKEN_HDR);

  if (g_reset_buf[0])
    drawTextRight(238, Y_TOKEN_HDR, g_reset_buf, FONT_SM, COLOR_WARN);

  if (g_token_pct >= 0)
  {
    char pct_buf[16];
    snprintf(pct_buf, sizeof(pct_buf), "%d%%", g_token_pct);
    uint16_t bc = getBarColor(g_token_pct);
    tft.setTextFont(FONT_SM);
    tft.setTextColor(bc, COLOR_BG);
    tft.setTextDatum(top_right);
    int rw = 0;
    if (g_reset_buf[0])
      rw = tft.textWidth(g_reset_buf) + 6;
    tft.drawString(pct_buf, 238 - rw, Y_TOKEN_HDR);
  }

  if (g_token_pct >= 0)
  {
    uint16_t bc = getBarColor(g_token_pct);
    tft.fillRect(2, Y_TOKEN_BAR, 236, 12, COLOR_BAR_BG);
    int fillW = (int)((long)236 * g_token_pct / 100);
    if (fillW > 0)
      tft.fillRect(2, Y_TOKEN_BAR, fillW, 12, bc);
    tft.drawRect(2, Y_TOKEN_BAR, 236, 12, COLOR_DIM);
  }

  tft.setTextFont(FONT_SM);
  tft.setTextColor(COLOR_BG, COLOR_BG);
  tft.setTextDatum(top_right);
  tft.drawString("                 ", 238, Y_MCP_HDR);
  drawTextRight(238, Y_MCP_HDR, g_mcp_pct_text, FONT_SM, COLOR_DIM);

  if (g_mcp_pct >= 0)
  {
    uint16_t bc = getBarColor(g_mcp_pct);
    tft.fillRect(2, Y_MCP_BAR, 236, 10, COLOR_BAR_BG);
    int fillW = (int)((long)236 * g_mcp_pct / 100);
    if (fillW > 0)
      tft.fillRect(2, Y_MCP_BAR, fillW, 10, bc);
    tft.drawRect(2, Y_MCP_BAR, 236, 10, COLOR_DIM);
  }

  tft.fillRect(2, Y_MODEL_LIST, 236, Y_MODEL_END - Y_MODEL_LIST, COLOR_BG);

  tft.setTextFont(FONT_SM);
  tft.setTextColor(COLOR_BG, COLOR_BG);
  tft.setTextDatum(top_right);
  tft.drawString("              ", 238, Y_MODEL_HDR);
  if (g_call_buf[0])
    drawTextRight(238, Y_MODEL_HDR, g_call_buf, FONT_SM, COLOR_ACCENT);

  if (strlen(g_model_names) > 0)
  {
    char nameLine[64];
    char tokLine[32];
    const char *np = g_model_names;
    const char *tp = g_model_tokens;
    int y = Y_MODEL_LIST;
    int modelLines = 0;
    while ((*np || *tp) && modelLines < 3 && y < Y_MODEL_END)
    {
      int ni = 0;
      while (*np && *np != '\n' && ni < 63) nameLine[ni++] = *np++;
      nameLine[ni] = '\0';
      if (*np == '\n') np++;

      int ti = 0;
      while (*tp && *tp != '\n' && ti < 31) tokLine[ti++] = *tp++;
      tokLine[ti] = '\0';
      if (*tp == '\n') tp++;

      if (nameLine[0] || tokLine[0])
      {
        drawText(2, y, nameLine, FONT_SM, COLOR_FG);
        drawTextRight(238, y, tokLine, FONT_SM, COLOR_DIM);
        y += FH_SM;
        modelLines++;
      }
    }
  }
  else if (g_data_loaded)
  {
    drawText(2, Y_MODEL_LIST, "  No model data", FONT_SM, COLOR_DIM);
  }

  tft.fillRect(CHART_X, Y_CHART, CHART_W, Y_CHART_H, COLOR_BG);
  if (g_hourly_count > 0 && g_hourly_max > 0)
  {
    for (int i = 0; i < g_hourly_count; i++)
    {
      int bh = (int)((long long)Y_CHART_H * g_hourly_tokens[i] / g_hourly_max);
      if (bh < 1) bh = (g_hourly_tokens[i] > 0) ? 1 : 0;
      if (bh > 0)
      {
        int bx = CHART_X + i * CHART_SLOT;
        tft.fillRect(bx, Y_CHART + Y_CHART_H - bh, CHART_BAR_W, bh, COLOR_ACCENT);
      }
    }
    tft.drawRect(CHART_X - 1, Y_CHART - 1, CHART_W + 2, Y_CHART_H + 2, COLOR_DIM);
  }

  drawText(2, Y_STATUS, g_time_buf, FONT_SM, COLOR_DIM);
  drawTextRight(238, Y_STATUS, g_clock_buf, FONT_SM, COLOR_DIM);

  tft.endWrite();
}

String formatTokens(long long val)
{
  if (val >= 1000000000)
    return String(val / 1000000000.0, 1) + "B";
  if (val >= 1000000)
    return String(val / 1000000.0, 1) + "M";
  if (val >= 1000)
    return String(val / 1000.0, 1) + "K";
  return String(val);
}

String urlencode(String str)
{
  String encoded = "";
  char c;
  for (unsigned int i = 0; i < str.length(); i++)
  {
    c = str.charAt(i);
    if (c == ' ')
      encoded += "%20";
    else if (c == ':')
      encoded += "%3A";
    else
      encoded += c;
  }
  return encoded;
}

bool fetch_quota_limit()
{
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  String url = String(baseDomain) + "/api/monitor/usage/quota/limit";
  Serial.printf("[quota] URL: %s\n", url.c_str());

  if (!http.begin(client, url))
  {
    Serial.println("[quota] http.begin() FAILED");
    return false;
  }
  http.addHeader("Authorization", authToken);
  http.addHeader("Accept-Language", "en-US,en");
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(10000);

  int code = http.GET();
  Serial.printf("[quota] HTTP code: %d\n", code);
  if (code != 200)
  {
    if (code < 0)
      Serial.printf("[quota] error: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();
  Serial.printf("[quota] body: %.200s\n", payload.c_str());

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err)
  {
    Serial.printf("[quota] JSON error: %s\n", err.c_str());
    return false;
  }

  JsonObject data = doc["data"];
  JsonArray limits = data["limits"];

  for (JsonObject lim : limits)
  {
    const char *type = lim["type"];
    int pct = lim["percentage"];

    if (strcmp(type, "TOKENS_LIMIT") == 0)
    {
      g_token_pct = pct;
      if (lim.containsKey("nextResetTime"))
        g_next_reset_ms = lim["nextResetTime"].as<long long>();
      else
        g_next_reset_ms = 0;
    }

    if (strcmp(type, "TIME_LIMIT") == 0)
    {
      g_mcp_pct = pct;
      int usage = lim["usage"];
      int current = lim["currentValue"];
      snprintf(g_mcp_pct_text, sizeof(g_mcp_pct_text), "%d/%d (%d%%)", current, usage, pct);
    }
  }

  if (data.containsKey("level"))
  {
    String lvl = data["level"].as<String>();
    lvl.toUpperCase();
    snprintf(g_level, sizeof(g_level), "%s", lvl.c_str());
  }

  Serial.println("[quota] OK");
  return true;
}

bool fetch_model_usage()
{
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo))
  {
    Serial.println("[model] getLocalTime FAILED");
    return false;
  }

  time_t now_t;
  time(&now_t);
  struct tm start_tm = *localtime(&now_t);
  start_tm.tm_mday -= 1;
  start_tm.tm_min = 0;
  start_tm.tm_sec = 0;
  mktime(&start_tm);

  struct tm end_tm = *localtime(&now_t);
  end_tm.tm_min = 59;
  end_tm.tm_sec = 59;
  mktime(&end_tm);

  char startStr[32], endStr[32];
  strftime(startStr, sizeof(startStr), "%Y-%m-%d %H:%M:%S", &start_tm);
  strftime(endStr, sizeof(endStr), "%Y-%m-%d %H:%M:%S", &end_tm);

  String url = String(baseDomain) + "/api/monitor/usage/model-usage" +
               "?startTime=" + urlencode(startStr) +
               "&endTime=" + urlencode(endStr);

  if (!http.begin(client, url))
  {
    Serial.println("[model] http.begin() FAILED");
    return false;
  }
  http.addHeader("Authorization", authToken);
  http.addHeader("Accept-Language", "en-US,en");
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(10000);

  int code = http.GET();
  Serial.printf("[model] HTTP code: %d\n", code);
  if (code != 200)
  {
    if (code < 0)
      Serial.printf("[model] error: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err)
  {
    Serial.printf("[model] JSON error: %s\n", err.c_str());
    return false;
  }

  JsonObject data = doc["data"];
  JsonObject total = data["totalUsage"];

  g_call_count = total["totalModelCallCount"];
  if (g_call_count >= 0)
    snprintf(g_call_buf, sizeof(g_call_buf), "%d calls", g_call_count);
  else
    g_call_buf[0] = '\0';

  g_model_names[0] = '\0';
  g_model_tokens[0] = '\0';
  JsonArray models = total["modelSummaryList"];
  int np = 0, tp = 0;
  for (JsonObject m : models)
  {
    const char *name = m["modelName"];
    long long tok = m["totalTokens"].as<long long>();
    np += snprintf(g_model_names + np, sizeof(g_model_names) - np, "%s\n", name);
    tp += snprintf(g_model_tokens + tp, sizeof(g_model_tokens) - tp, "%s\n", formatTokens(tok).c_str());
  }

  g_hourly_count = 0;
  g_hourly_max = 0;
  if (data.containsKey("tokensUsage"))
  {
    JsonArray tu = data["tokensUsage"];
    int cnt = tu.size();
    if (cnt > CHART_SLOTS) cnt = CHART_SLOTS;
    g_hourly_count = cnt;
    for (int i = 0; i < cnt; i++)
    {
      g_hourly_tokens[i] = tu[i].as<long long>();
      if (g_hourly_tokens[i] > g_hourly_max)
        g_hourly_max = g_hourly_tokens[i];
    }
  }

  Serial.println("[model] OK");
  return true;
}

void fetch_all()
{
  Serial.println("==== fetch_all START ====");

  bool ok1 = fetch_quota_limit();
  Serial.printf("  quota => %s\n", ok1 ? "OK" : "FAIL");

  bool ok2 = fetch_model_usage();
  Serial.printf("  model => %s\n", ok2 ? "OK" : "FAIL");

  if (ok1 || ok2)
  {
    g_data_loaded = true;
    struct tm ti;
    if (getLocalTime(&ti))
      snprintf(g_time_buf, sizeof(g_time_buf), "updated %02d:%02d", ti.tm_hour, ti.tm_min);
    else
      snprintf(g_time_buf, sizeof(g_time_buf), "updated");
  }
  else
  {
    snprintf(g_time_buf, sizeof(g_time_buf), "fetch failed");
  }

  updateData();
  Serial.println("==== fetch_all END ====");
}

void connect_wifi()
{
  Serial.printf("Connecting to %s ", ssid);
  WiFi.begin(ssid, pass);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40)
  {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED)
    Serial.printf("IP: %s\n", WiFi.localIP().toString().c_str());
  else
    Serial.println("WiFi CONNECT FAILED");
}

void setup()
{
  Serial.begin(115200);
  delay(500);
  Serial.println("\n====== ZhipuAPIUsage TUI START ======");
  Serial.printf("SDK: %s  Free heap: %u\n", ESP.getSdkVersion(), ESP.getFreeHeap());

  tft.begin();
  tft.setRotation(2);
  tft.setBrightness(255);
  Serial.println("TFT init done");

  calcLayout();
  drawLayout();

  connect_wifi();

  Serial.println("Syncing NTP...");
  configTime(8 * 3600, 0, "ntp6.aliyun.com", "pool.ntp.org");
  delay(2000);
  struct tm test_tm;
  if (getLocalTime(&test_tm))
    Serial.printf("NTP OK: %04d-%02d-%02d %02d:%02d:%02d\n",
                  test_tm.tm_year + 1900, test_tm.tm_mon + 1, test_tm.tm_mday,
                  test_tm.tm_hour, test_tm.tm_min, test_tm.tm_sec);
  else
    Serial.println("NTP FAIL");

  Serial.printf("Free heap before fetch: %u\n", ESP.getFreeHeap());
  fetch_all();
  Serial.printf("Free heap after fetch: %u\n", ESP.getFreeHeap());
}

void updateClock()
{
  struct tm ti;
  if (getLocalTime(&ti))
    snprintf(g_clock_buf, sizeof(g_clock_buf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
}

void loop()
{
  updateClock();

  if (millis() - lastHeartbeat > 10000)
  {
    lastHeartbeat = millis();
    Serial.printf("[loop] heap=%u wifi=%d\n", ESP.getFreeHeap(), WiFi.status());
  }

  if (WiFi.status() == WL_CONNECTED && millis() - lastRefresh > refreshInterval)
  {
    lastRefresh = millis();
    fetch_all();
  }

  tft.startWrite();
  drawTextRight(238, Y_STATUS, g_clock_buf, FONT_SM, COLOR_DIM);
  tft.endWrite();

  delay(1000);
}
