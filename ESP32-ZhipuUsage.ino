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
static int Y_TOKEN_PCT;
static int Y_TOKEN_BAR;
static int Y_HLINE2;
static int Y_MCP_HDR;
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

unsigned long lastHeartbeat = 0;

#define BOOT_PIN 0
static int g_rotation = 0;
static bool g_last_boot = HIGH;
static unsigned long g_boot_press_ms = 0;

static int g_page = 0;
static unsigned long g_page_switch_ms = 0;
#define PAGE_SWITCH_MS 30000
#define VLLM_REFRESH_MS 3000

static int   g_vllm_running = -1;
static int   g_vllm_waiting = -1;
static float g_vllm_kv_pct = -1;
static long long g_vllm_prompt_tokens = -1;
static long long g_vllm_gen_tokens = -1;
static int   g_vllm_requests = -1;
static float g_vllm_prefix_hit_rate = -1;
static char  g_vllm_model[32] = "";
static bool  g_vllm_loaded = false;
static char  g_vllm_time_buf[32] = "";

static float g_vllm_ttft_sum = -1;
static float g_vllm_ttft_count = -1;
static float g_vllm_itl_sum = -1;
static float g_vllm_itl_count = -1;
static float g_vllm_e2e_sum = -1;
static float g_vllm_e2e_count = -1;
static float g_vllm_prefill_sum = -1;
static float g_vllm_prefill_count = -1;
static float g_vllm_decode_sum = -1;
static float g_vllm_decode_count = -1;

#define GH_MAX_MODELS 6
#define GH_MAX_MONTHS 4

static float g_gh_total_requests = -1;
static float g_gh_total_gross = -1;
static char  g_gh_model_names[GH_MAX_MODELS][24];
static float g_gh_model_qty[GH_MAX_MODELS];
static float g_gh_model_gross[GH_MAX_MODELS];
static int   g_gh_model_count = 0;
static char  g_gh_months[GH_MAX_MONTHS][8];
static float g_gh_month_qty[GH_MAX_MONTHS];
static float g_gh_month_gross[GH_MAX_MONTHS];
static int   g_gh_month_count = 0;
static bool  g_gh_loaded = false;
static char  g_gh_time_buf[32] = "";

enum FetchPhase {
  PH_IDLE,
  PH_QUOTA,
  PH_MODEL,
  PH_VLLM_MAIN,
  PH_GH_PREM,
  PH_GH_BILL
};

static FetchPhase g_phase = PH_QUOTA;
static unsigned long g_phase_enter_ms = 0;
#define PHASE_TIMEOUT_MS 6000
#define CYCLE_INTERVAL_MS 60000
static unsigned long g_next_cycle_ms = 0;
static unsigned long g_vllm_fast_ms = 0;

static int GH_Y_HLINE1;
static int GH_Y_TOTAL;
static int GH_Y_HLINE2;
static int GH_Y_MODEL_HDR;
static int GH_Y_MODEL_LIST;
static int GH_Y_HLINE3;
static int GH_Y_TREND_HDR;
static int GH_Y_TREND_LIST;
static int GH_Y_STATUS;

static int VLLM_Y_HLINE1;
static int VLLM_Y_RUN;
static int VLLM_Y_WAIT;
static int VLLM_Y_HLINE2;
static int VLLM_Y_KV_HDR;
static int VLLM_Y_KV_PCT;
static int VLLM_Y_KV_BAR;
static int VLLM_Y_HLINE3;
static int VLLM_Y_TOKENS;
static int VLLM_Y_HLINE4;
static int VLLM_Y_LATENCY;
static int VLLM_Y_STATUS;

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
  Y_TOKEN_PCT = y;
  y += FH_SM + 1;
  Y_TOKEN_BAR = y;
  y += 14;
  Y_HLINE2 = y;
  y += 3;

  Y_MCP_HDR = y;
  y += FH_SM + 1;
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

void calcLayoutVllm()
{
  tft.setTextFont(FONT_MD);
  FH_MD = tft.fontHeight();
  tft.setTextFont(FONT_SM);
  FH_SM = tft.fontHeight();

  int y = 2;
  y += FH_MD + 2;
  VLLM_Y_HLINE1 = y;
  y += 3;

  VLLM_Y_RUN = y;
  y += FH_SM + 1;
  VLLM_Y_WAIT = y;
  y += FH_SM + 1;
  VLLM_Y_HLINE2 = y;
  y += 3;

  VLLM_Y_KV_HDR = y;
  y += FH_SM + 1;
  VLLM_Y_KV_PCT = y;
  y += FH_SM + 1;
  VLLM_Y_KV_BAR = y;
  y += 14;
  VLLM_Y_HLINE3 = y;
  y += 3;

  VLLM_Y_TOKENS = y;
  y += 4 * FH_SM + 2;
  VLLM_Y_HLINE4 = y;
  y += 3;

  VLLM_Y_LATENCY = y;
  VLLM_Y_STATUS = 320 - FH_SM - 2;
}

void calcLayoutGh()
{
  tft.setTextFont(FONT_MD);
  FH_MD = tft.fontHeight();
  tft.setTextFont(FONT_SM);
  FH_SM = tft.fontHeight();

  int y = 2;
  y += FH_MD + 2;
  GH_Y_HLINE1 = y;
  y += 3;

  GH_Y_TOTAL = y;
  y += FH_SM + 1;
  GH_Y_HLINE2 = y;
  y += 3;

  GH_Y_MODEL_HDR = y;
  y += FH_SM + 1;
  GH_Y_MODEL_LIST = y;
  y += GH_MAX_MODELS * FH_SM;
  GH_Y_HLINE3 = y;
  y += 3;

  GH_Y_TREND_HDR = y;
  y += FH_SM + 1;
  GH_Y_TREND_LIST = y;
  y += GH_MAX_MONTHS * FH_SM + 6;
  GH_Y_STATUS = 320 - FH_SM - 2;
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

void drawLayoutVllm()
{
  tft.fillScreen(COLOR_BG);
  tft.startWrite();

  drawText(2, 2, "vLLM Monitor", FONT_MD);
  tft.drawFastHLine(0, VLLM_Y_HLINE1, 240, COLOR_DIM);
  tft.drawFastHLine(0, VLLM_Y_HLINE2, 240, COLOR_DIM);
  drawText(2, VLLM_Y_KV_HDR, "-- KV Cache --", FONT_SM, COLOR_DIM);
  tft.drawFastHLine(0, VLLM_Y_HLINE3, 240, COLOR_DIM);
  tft.drawFastHLine(0, VLLM_Y_HLINE4, 240, COLOR_DIM);
  drawText(2, VLLM_Y_LATENCY, "-- Latency (avg) --", FONT_SM, COLOR_DIM);
  tft.drawFastHLine(0, VLLM_Y_STATUS - 4, 240, COLOR_DIM);

  tft.endWrite();
}

void drawLayoutGh()
{
  tft.fillScreen(COLOR_BG);
  tft.startWrite();

  drawText(2, 2, "Copilot Pro", FONT_MD);
  tft.drawFastHLine(0, GH_Y_HLINE1, 240, COLOR_DIM);
  tft.drawFastHLine(0, GH_Y_HLINE2, 240, COLOR_DIM);
  drawText(2, GH_Y_MODEL_HDR, "-- Models (this month) --", FONT_SM, COLOR_DIM);
  tft.drawFastHLine(0, GH_Y_HLINE3, 240, COLOR_DIM);
  drawText(2, GH_Y_TREND_HDR, "-- Monthly Trend --", FONT_SM, COLOR_DIM);
  tft.drawFastHLine(0, GH_Y_STATUS - 4, 240, COLOR_DIM);

  tft.endWrite();
}

void updateDataGh()
{
  tft.startWrite();

  tft.fillRect(2, GH_Y_TOTAL, 236, FH_SM, COLOR_BG);
  if (g_gh_total_requests >= 0)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "Requests   %.0f", g_gh_total_requests);
    drawText(2, GH_Y_TOTAL, buf, FONT_SM, COLOR_ACCENT);
    if (g_gh_total_gross >= 0)
    {
      char buf2[16];
      snprintf(buf2, sizeof(buf2), "$%.2f", g_gh_total_gross);
      drawTextRight(238, GH_Y_TOTAL, buf2, FONT_SM, COLOR_DIM);
    }
  }
  else
  {
    drawText(2, GH_Y_TOTAL, "Requests   --", FONT_SM, COLOR_DIM);
  }

  tft.fillRect(2, GH_Y_MODEL_LIST, 236, GH_MAX_MODELS * FH_SM, COLOR_BG);
  if (g_gh_model_count > 0)
  {
    for (int i = 0; i < g_gh_model_count; i++)
    {
      int y = GH_Y_MODEL_LIST + i * FH_SM;
      drawText(2, y, g_gh_model_names[i], FONT_SM, COLOR_FG);
      char buf[32];
      snprintf(buf, sizeof(buf), "%.0f  $%.2f", g_gh_model_qty[i], g_gh_model_gross[i]);
      drawTextRight(238, y, buf, FONT_SM, COLOR_DIM);
    }
  }
  else if (g_gh_loaded)
  {
    drawText(2, GH_Y_MODEL_LIST, "  No model data", FONT_SM, COLOR_DIM);
  }

  tft.fillRect(2, GH_Y_TREND_LIST, 236, GH_MAX_MONTHS * FH_SM + 6, COLOR_BG);
  if (g_gh_month_count > 0)
  {
    float max_qty = 0;
    for (int i = 0; i < g_gh_month_count; i++)
      if (g_gh_month_qty[i] > max_qty) max_qty = g_gh_month_qty[i];

    for (int i = 0; i < g_gh_month_count; i++)
    {
      int y = GH_Y_TREND_LIST + i * FH_SM;
      drawText(2, y, g_gh_months[i], FONT_SM, COLOR_FG);

      char qty_buf[16];
      snprintf(qty_buf, sizeof(qty_buf), "%.0f", g_gh_month_qty[i]);
      drawTextRight(238, y, qty_buf, FONT_SM, COLOR_ACCENT);

      if (max_qty > 0)
      {
        int barX = 60;
        int barMaxW = 120;
        int barW = (int)(barMaxW * g_gh_month_qty[i] / max_qty);
        if (barW > 0)
        {
          tft.fillRect(barX, y + 2, barW, FH_SM - 4, COLOR_BAR_FG);
        }
      }
    }
  }
  else if (g_gh_loaded)
  {
    drawText(2, GH_Y_TREND_LIST, "  No trend data", FONT_SM, COLOR_DIM);
  }

  drawText(2, GH_Y_STATUS, g_gh_time_buf, FONT_SM, COLOR_DIM);
  drawTextRight(238, GH_Y_STATUS, g_clock_buf, FONT_SM, COLOR_DIM);

  tft.endWrite();
}

void updateDataVllm()
{
  tft.startWrite();

  tft.fillRect(2, VLLM_Y_RUN, 236, FH_SM, COLOR_BG);
  if (g_vllm_running >= 0)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "Running    %d", g_vllm_running);
    uint16_t c = (g_vllm_running > 0) ? COLOR_ACCENT : COLOR_FG;
    drawText(2, VLLM_Y_RUN, buf, FONT_SM, c);
  }
  else
    drawText(2, VLLM_Y_RUN, "Running    --", FONT_SM, COLOR_DIM);

  tft.fillRect(2, VLLM_Y_WAIT, 236, FH_SM, COLOR_BG);
  if (g_vllm_waiting >= 0)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "Waiting    %d", g_vllm_waiting);
    uint16_t c = (g_vllm_waiting > 0) ? COLOR_WARN : COLOR_FG;
    drawText(2, VLLM_Y_WAIT, buf, FONT_SM, c);
  }
  else
    drawText(2, VLLM_Y_WAIT, "Waiting    --", FONT_SM, COLOR_DIM);

  tft.fillRect(2, VLLM_Y_KV_HDR, 236, FH_SM, COLOR_BG);
  drawText(2, VLLM_Y_KV_HDR, "-- KV Cache --", FONT_SM, COLOR_DIM);
  if (g_vllm_kv_pct >= 0)
  {
    char buf[16];
    snprintf(buf, sizeof(buf), "%.1f%%", g_vllm_kv_pct);
    drawTextRight(238, VLLM_Y_KV_HDR, buf, FONT_SM, getBarColor((int)g_vllm_kv_pct));
  }

  tft.fillRect(2, VLLM_Y_KV_PCT, 236, FH_SM, COLOR_BG);
  if (g_vllm_kv_pct >= 0)
  {
    char buf[16];
    snprintf(buf, sizeof(buf), "%.1f%%", g_vllm_kv_pct);
    uint16_t bc = getBarColor((int)g_vllm_kv_pct);
    drawText(2, VLLM_Y_KV_PCT, buf, FONT_SM, bc);
  }

  if (g_vllm_kv_pct >= 0)
  {
    uint16_t bc = getBarColor((int)g_vllm_kv_pct);
    tft.fillRect(2, VLLM_Y_KV_BAR, 236, 12, COLOR_BAR_BG);
    int fillW = (int)((long)236 * (int)g_vllm_kv_pct / 100);
    if (fillW > 0)
      tft.fillRect(2, VLLM_Y_KV_BAR, fillW, 12, bc);
    tft.drawRect(2, VLLM_Y_KV_BAR, 236, 12, COLOR_DIM);
  }

  int tokY = VLLM_Y_TOKENS;
  tft.fillRect(2, tokY, 236, 5 * FH_SM, COLOR_BG);

  if (g_vllm_prompt_tokens >= 0)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "Prompt     %s", formatTokens(g_vllm_prompt_tokens).c_str());
    drawText(2, tokY, buf, FONT_SM, COLOR_FG);
  }
  else
    drawText(2, tokY, "Prompt     --", FONT_SM, COLOR_DIM);
  tokY += FH_SM;

  if (g_vllm_gen_tokens >= 0)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "Gen        %s", formatTokens(g_vllm_gen_tokens).c_str());
    drawText(2, tokY, buf, FONT_SM, COLOR_FG);
  }
  else
    drawText(2, tokY, "Gen        --", FONT_SM, COLOR_DIM);
  tokY += FH_SM;

  if (g_vllm_requests >= 0)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "Requests   %d", g_vllm_requests);
    drawText(2, tokY, buf, FONT_SM, COLOR_FG);
  }
  else
    drawText(2, tokY, "Requests   --", FONT_SM, COLOR_DIM);
  tokY += FH_SM;

  if (g_vllm_prefix_hit_rate >= 0)
  {
    char buf[32];
    snprintf(buf, sizeof(buf), "Pfx Cache  %.1f%%", g_vllm_prefix_hit_rate);
    drawText(2, tokY, buf, FONT_SM, COLOR_ACCENT);
  }
  else
    drawText(2, tokY, "Pfx Cache  --", FONT_SM, COLOR_DIM);
  tokY += FH_SM;

  tft.fillRect(2, VLLM_Y_LATENCY, 236, VLLM_Y_STATUS - 4 - VLLM_Y_LATENCY, COLOR_BG);
  drawText(2, VLLM_Y_LATENCY, "-- Latency (avg) --", FONT_SM, COLOR_DIM);

  int latY = VLLM_Y_LATENCY + FH_SM + 1;

  if (g_vllm_ttft_sum >= 0 && g_vllm_ttft_count > 0)
  {
    char buf[32];
    float avg = g_vllm_ttft_sum / g_vllm_ttft_count;
    if (avg < 1.0f)
      snprintf(buf, sizeof(buf), "TTFT       %.0fms", avg * 1000.0f);
    else
      snprintf(buf, sizeof(buf), "TTFT       %.2fs", avg);
    drawText(2, latY, buf, FONT_SM, COLOR_FG);
  }
  else
    drawText(2, latY, "TTFT       --", FONT_SM, COLOR_DIM);
  latY += FH_SM;

  if (g_vllm_itl_sum >= 0 && g_vllm_itl_count > 0)
  {
    char buf[32];
    float avg = g_vllm_itl_sum / g_vllm_itl_count;
    if (avg < 1.0f)
      snprintf(buf, sizeof(buf), "ITL        %.1fms", avg * 1000.0f);
    else
      snprintf(buf, sizeof(buf), "ITL        %.2fs", avg);
    float tps = (avg > 0) ? 1.0f / avg : 0;
    char buf2[16];
    snprintf(buf2, sizeof(buf2), "%.0ft/s", tps);
    drawText(2, latY, buf, FONT_SM, COLOR_FG);
    drawTextRight(238, latY, buf2, FONT_SM, COLOR_ACCENT);
  }
  else
    drawText(2, latY, "ITL        --", FONT_SM, COLOR_DIM);
  latY += FH_SM;

  if (g_vllm_e2e_sum >= 0 && g_vllm_e2e_count > 0)
  {
    char buf[32];
    float avg = g_vllm_e2e_sum / g_vllm_e2e_count;
    if (avg < 1.0f)
      snprintf(buf, sizeof(buf), "E2E        %.0fms", avg * 1000.0f);
    else
      snprintf(buf, sizeof(buf), "E2E        %.1fs", avg);
    drawText(2, latY, buf, FONT_SM, COLOR_FG);
  }
  else
    drawText(2, latY, "E2E        --", FONT_SM, COLOR_DIM);
  latY += FH_SM;

  if (g_vllm_prefill_sum >= 0 && g_vllm_prefill_count > 0)
  {
    char buf[32];
    float avg = g_vllm_prefill_sum / g_vllm_prefill_count;
    if (avg < 1.0f)
      snprintf(buf, sizeof(buf), "Prefill    %.0fms", avg * 1000.0f);
    else
      snprintf(buf, sizeof(buf), "Prefill    %.2fs", avg);
    drawText(2, latY, buf, FONT_SM, COLOR_FG);
  }
  else
    drawText(2, latY, "Prefill    --", FONT_SM, COLOR_DIM);
  latY += FH_SM;

  if (g_vllm_decode_sum >= 0 && g_vllm_decode_count > 0)
  {
    char buf[32];
    float avg = g_vllm_decode_sum / g_vllm_decode_count;
    if (avg < 1.0f)
      snprintf(buf, sizeof(buf), "Decode     %.0fms", avg * 1000.0f);
    else
      snprintf(buf, sizeof(buf), "Decode     %.1fs", avg);
    drawText(2, latY, buf, FONT_SM, COLOR_FG);
  }
  else
    drawText(2, latY, "Decode     --", FONT_SM, COLOR_DIM);

  drawText(2, VLLM_Y_STATUS, g_vllm_time_buf, FONT_SM, COLOR_DIM);
  drawTextRight(238, VLLM_Y_STATUS, g_clock_buf, FONT_SM, COLOR_DIM);

  tft.endWrite();
}

void updateData()
{
  tft.startWrite();

  drawTextRight(238, 4, g_level, FONT_SM, COLOR_WARN);

  updateResetBuf();
  tft.fillRect(2, Y_TOKEN_PCT, 236, FH_SM, COLOR_BG);

  if (g_token_pct >= 0)
  {
    char pct_buf[16];
    snprintf(pct_buf, sizeof(pct_buf), "%d%%", g_token_pct);
    uint16_t bc = getBarColor(g_token_pct);
    drawText(2, Y_TOKEN_PCT, pct_buf, FONT_SM, bc);
  }

  if (g_reset_buf[0])
    drawTextRight(238, Y_TOKEN_PCT, g_reset_buf, FONT_SM, COLOR_WARN);

  if (g_token_pct >= 0)
  {
    uint16_t bc = getBarColor(g_token_pct);
    tft.fillRect(2, Y_TOKEN_BAR, 236, 12, COLOR_BAR_BG);
    int fillW = (int)((long)236 * g_token_pct / 100);
    if (fillW > 0)
      tft.fillRect(2, Y_TOKEN_BAR, fillW, 12, bc);
    tft.drawRect(2, Y_TOKEN_BAR, 236, 12, COLOR_DIM);
  }

  tft.fillRect(2, Y_MCP_HDR, 236, FH_SM, COLOR_BG);
  drawText(2, Y_MCP_HDR, "-- MCP (1 Month) --", FONT_SM, COLOR_DIM);
  if (g_mcp_pct_text[0])
    drawTextRight(238, Y_MCP_HDR, g_mcp_pct_text, FONT_SM, COLOR_DIM);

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
  http.setTimeout(5000);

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
      snprintf(g_mcp_pct_text, sizeof(g_mcp_pct_text), "%d/%d", current, usage);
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
  http.setTimeout(5000);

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

float parsePromValue(const char *line)
{
  const char *brace = strchr(line, '}');
  if (!brace) return 0;
  const char *sp = brace + 1;
  while (*sp == ' ' || *sp == '\t') sp++;
  return atof(sp);
}

bool extractModelName(const char *line, const char *after)
{
  const char *p = strstr(line, after);
  if (!p) return false;
  p += strlen(after);
  const char *end = strchr(p, '"');
  if (!end) return false;
  int len = (int)(end - p);
  if (len <= 0) return false;

  const char *slash = strchr(p, '/');
  if (slash && slash < end)
  {
    p = slash + 1;
    len = (int)(end - p);
  }
  if (len > 31) len = 31;
  memcpy(g_vllm_model, p, len);
  g_vllm_model[len] = '\0';
  return true;
}

bool fetch_vllm_metrics()
{
  WiFiClient client;
  HTTPClient http;

  String url = String("http://") + vllmHost + ":" + String(vllmPort) + "/metrics";
  Serial.printf("[vllm] URL: %s\n", url.c_str());

  if (!http.begin(client, url))
  {
    Serial.println("[vllm] http.begin() FAILED");
    return false;
  }
  http.setTimeout(5000);

  int code = http.GET();
  Serial.printf("[vllm] HTTP code: %d\n", code);
  if (code != 200)
  {
    if (code < 0)
      Serial.printf("[vllm] error: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }

  WiFiClient *stream = http.getStreamPtr();
  if (!stream)
  {
    http.end();
    return false;
  }

  float prefix_queries = 0, prefix_hits = 0;
  float req_stop = 0, req_length = 0;
  bool model_extracted = (g_vllm_model[0] != '\0');

  while (stream->available() || http.connected())
  {
    String line = stream->readStringUntil('\n');
    if (!line) break;
    line.trim();
    if (line.length() == 0 || line[0] == '#') continue;

    if (!model_extracted && strstr(line.c_str(), "vllm:num_requests_running{"))
    {
      extractModelName(line.c_str(), "model_name=\"");
      model_extracted = true;
    }

    if (strstr(line.c_str(), "vllm:num_requests_running{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_running = (int)parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:num_requests_waiting{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_waiting = (int)parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:kv_cache_usage_perc{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_kv_pct = parsePromValue(line.c_str()) * 100.0f;
    }
    else if (strstr(line.c_str(), "vllm:prompt_tokens_total{") && !strstr(line.c_str(), "by_source") && !strstr(line.c_str(), "cached") && !strstr(line.c_str(), "recomputed") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_prompt_tokens = (long long)parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:generation_tokens_total{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_gen_tokens = (long long)parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:request_success_total{") && !strstr(line.c_str(), "_created"))
    {
      if (strstr(line.c_str(), "finished_reason=\"stop\""))
        req_stop = parsePromValue(line.c_str());
      else if (strstr(line.c_str(), "finished_reason=\"length\""))
        req_length = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:prefix_cache_queries_total{") && !strstr(line.c_str(), "external") && !strstr(line.c_str(), "_created"))
    {
      prefix_queries = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:prefix_cache_hits_total{") && !strstr(line.c_str(), "external") && !strstr(line.c_str(), "_created"))
    {
      prefix_hits = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:time_to_first_token_seconds_sum{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_ttft_sum = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:time_to_first_token_seconds_count{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_ttft_count = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:inter_token_latency_seconds_sum{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_itl_sum = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:inter_token_latency_seconds_count{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_itl_count = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:e2e_request_latency_seconds_sum{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_e2e_sum = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:e2e_request_latency_seconds_count{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_e2e_count = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:request_prefill_time_seconds_sum{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_prefill_sum = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:request_prefill_time_seconds_count{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_prefill_count = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:request_decode_time_seconds_sum{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_decode_sum = parsePromValue(line.c_str());
    }
    else if (strstr(line.c_str(), "vllm:request_decode_time_seconds_count{") && !strstr(line.c_str(), "_created"))
    {
      g_vllm_decode_count = parsePromValue(line.c_str());
    }
  }

  g_vllm_requests = (int)(req_stop + req_length);
  if (prefix_queries > 0)
    g_vllm_prefix_hit_rate = (prefix_hits / prefix_queries) * 100.0f;
  else
    g_vllm_prefix_hit_rate = -1;

  http.end();
  Serial.println("[vllm] OK");
  return true;
}

bool fetch_gh_premium()
{
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;

  String url = "https://api.github.com/users/" + String(ghUsername) +
               "/settings/billing/premium_request/usage";
  Serial.printf("[gh] URL: %s\n", url.c_str());

  if (!http.begin(client, url))
  {
    Serial.println("[gh] http.begin() FAILED");
    return false;
  }
  http.addHeader("Authorization", String("Bearer ") + String(ghToken));
  http.addHeader("X-GitHub-Api-Version", "2026-03-10");
  http.addHeader("Accept", "application/vnd.github+json");
  http.setTimeout(5000);

  int code = http.GET();
  Serial.printf("[gh] HTTP code: %d\n", code);
  if (code != 200)
  {
    if (code < 0)
      Serial.printf("[gh] error: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();
  Serial.printf("[gh] body len: %d\n", payload.length());

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err)
  {
    Serial.printf("[gh] JSON error: %s\n", err.c_str());
    return false;
  }

  g_gh_total_requests = 0;
  g_gh_total_gross = 0;
  g_gh_model_count = 0;

  JsonArray items = doc["usageItems"];
  for (JsonObject item : items)
  {
    float qty = item["grossQuantity"].as<float>();
    float gross = item["grossAmount"].as<float>();
    g_gh_total_requests += qty;
    g_gh_total_gross += gross;

    if (qty > 0 && g_gh_model_count < GH_MAX_MODELS)
    {
      String model = item["model"].as<String>();
      if (model.length() > 23) model = model.substring(0, 23);
      snprintf(g_gh_model_names[g_gh_model_count], 24, "%s", model.c_str());
      g_gh_model_qty[g_gh_model_count] = qty;
      g_gh_model_gross[g_gh_model_count] = gross;
      g_gh_model_count++;
    }
  }

  Serial.printf("[gh] total: %.0f reqs, $%.2f, %d models\n", g_gh_total_requests, g_gh_total_gross, g_gh_model_count);
  return true;
}

bool fetch_gh_billing()
{
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;

  struct tm ti;
  if (!getLocalTime(&ti))
  {
    Serial.println("[gh_bill] getLocalTime FAILED");
    return false;
  }
  int year = ti.tm_year + 1900;

  String url = "https://api.github.com/users/" + String(ghUsername) +
               "/settings/billing/usage?year=" + String(year);
  Serial.printf("[gh_bill] URL: %s\n", url.c_str());

  if (!http.begin(client, url))
  {
    Serial.println("[gh_bill] http.begin() FAILED");
    return false;
  }
  http.addHeader("Authorization", String("Bearer ") + String(ghToken));
  http.addHeader("X-GitHub-Api-Version", "2026-03-10");
  http.addHeader("Accept", "application/vnd.github+json");
  http.setTimeout(5000);

  int code = http.GET();
  Serial.printf("[gh_bill] HTTP code: %d\n", code);
  if (code != 200)
  {
    if (code < 0)
      Serial.printf("[gh_bill] error: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();
  Serial.printf("[gh_bill] body len: %d\n", payload.length());

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err)
  {
    Serial.printf("[gh_bill] JSON error: %s\n", err.c_str());
    return false;
  }

  g_gh_month_count = 0;

  float monthMap[12][2] = {};
  bool monthHasData[12] = {};

  JsonArray items = doc["usageItems"];
  for (JsonObject item : items)
  {
    String product = item["product"].as<String>();
    if (product != "copilot") continue;

    String dateStr = item["date"].as<String>();
    int monthIdx = -1;
    if (dateStr.length() >= 7)
      monthIdx = atoi(dateStr.substring(5, 7).c_str()) - 1;

    if (monthIdx < 0 || monthIdx > 11) continue;

    float qty = item["quantity"].as<float>();
    float gross = item["grossAmount"].as<float>();
    monthMap[monthIdx][0] += qty;
    monthMap[monthIdx][1] += gross;
    monthHasData[monthIdx] = true;
  }

  for (int m = 0; m < 12; m++)
  {
    if (!monthHasData[m] || g_gh_month_count >= GH_MAX_MONTHS) continue;
    snprintf(g_gh_months[g_gh_month_count], 8, "%d-%02d", year, m + 1);
    g_gh_month_qty[g_gh_month_count] = monthMap[m][0];
    g_gh_month_gross[g_gh_month_count] = monthMap[m][1];
    g_gh_month_count++;
  }

  Serial.printf("[gh_bill] %d months\n", g_gh_month_count);
  return true;
}

void nextPhase()
{
  switch (g_phase)
  {
  case PH_QUOTA:
    g_phase = PH_MODEL;
    g_phase_enter_ms = millis();
    break;
  case PH_MODEL:
    g_phase = PH_VLLM_MAIN;
    g_phase_enter_ms = millis();
    break;
  case PH_VLLM_MAIN:
    g_phase = PH_GH_PREM;
    g_phase_enter_ms = millis();
    break;
  case PH_GH_PREM:
    g_phase = PH_GH_BILL;
    g_phase_enter_ms = millis();
    break;
  case PH_GH_BILL:
    g_phase = PH_IDLE;
    g_next_cycle_ms = millis() + CYCLE_INTERVAL_MS;
    Serial.println("==== fetch cycle END ====");
    break;
  default:
    g_phase = PH_IDLE;
    break;
  }
}

void fetchTick()
{
  if (g_phase == PH_IDLE)
    return;

  if (millis() - g_phase_enter_ms > PHASE_TIMEOUT_MS)
  {
    Serial.printf("[fetch] phase %d TIMEOUT\n", g_phase);
    nextPhase();
    return;
  }

  switch (g_phase)
  {
  case PH_QUOTA:
  {
    bool ok = fetch_quota_limit();
    Serial.printf("  quota => %s\n", ok ? "OK" : "FAIL");
    if (ok)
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
    if (g_page == 0)
      updateData();
    nextPhase();
    break;
  }
  case PH_MODEL:
  {
    bool ok = fetch_model_usage();
    Serial.printf("  model => %s\n", ok ? "OK" : "FAIL");
    if (ok)
    {
      g_data_loaded = true;
      struct tm ti;
      if (getLocalTime(&ti))
        snprintf(g_time_buf, sizeof(g_time_buf), "updated %02d:%02d", ti.tm_hour, ti.tm_min);
    }
    if (g_page == 0)
      updateData();
    nextPhase();
    break;
  }
  case PH_VLLM_MAIN:
  {
    bool ok = fetch_vllm_metrics();
    Serial.printf("  vllm_main => %s\n", ok ? "OK" : "FAIL");
    if (ok)
    {
      g_vllm_loaded = true;
      struct tm ti;
      if (getLocalTime(&ti))
        snprintf(g_vllm_time_buf, sizeof(g_vllm_time_buf), "updated %02d:%02d", ti.tm_hour, ti.tm_min);
      else
        snprintf(g_vllm_time_buf, sizeof(g_vllm_time_buf), "updated");
    }
    else
    {
      snprintf(g_vllm_time_buf, sizeof(g_vllm_time_buf), "fetch failed");
    }
    if (g_page == 1)
      updateDataVllm();
    nextPhase();
    break;
  }
  case PH_GH_PREM:
  {
    bool ok = fetch_gh_premium();
    Serial.printf("  gh_premium => %s\n", ok ? "OK" : "FAIL");
    if (ok)
    {
      g_gh_loaded = true;
      struct tm ti;
      if (getLocalTime(&ti))
        snprintf(g_gh_time_buf, sizeof(g_gh_time_buf), "updated %02d:%02d", ti.tm_hour, ti.tm_min);
      else
        snprintf(g_gh_time_buf, sizeof(g_gh_time_buf), "updated");
    }
    if (g_page == 2)
      updateDataGh();
    nextPhase();
    break;
  }
  case PH_GH_BILL:
  {
    bool ok = fetch_gh_billing();
    Serial.printf("  gh_billing => %s\n", ok ? "OK" : "FAIL");
    if (ok)
    {
      g_gh_loaded = true;
      struct tm ti;
      if (getLocalTime(&ti))
        snprintf(g_gh_time_buf, sizeof(g_gh_time_buf), "updated %02d:%02d", ti.tm_hour, ti.tm_min);
    }
    else if (!g_gh_loaded)
    {
      snprintf(g_gh_time_buf, sizeof(g_gh_time_buf), "fetch failed");
    }
    if (g_page == 2)
      updateDataGh();
    nextPhase();
    break;
  }
  default:
    g_phase = PH_IDLE;
    break;
  }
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
  tft.setRotation(0);
  tft.setBrightness(255);
  Serial.println("TFT init done");

  calcLayout();
  calcLayoutVllm();
  calcLayoutGh();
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

  pinMode(BOOT_PIN, INPUT_PULLUP);
  g_page_switch_ms = millis();

  Serial.printf("Free heap before fetch: %u\n", ESP.getFreeHeap());
  g_phase = PH_QUOTA;
  g_phase_enter_ms = millis();
  Serial.printf("Free heap after init: %u\n", ESP.getFreeHeap());
}

void updateClock()
{
  struct tm ti;
  if (getLocalTime(&ti))
    snprintf(g_clock_buf, sizeof(g_clock_buf), "%02d:%02d:%02d", ti.tm_hour, ti.tm_min, ti.tm_sec);
}

void switchPage()
{
  if (g_page == 0)
  {
    drawLayout();
    updateData();
  }
  else if (g_page == 1)
  {
    drawLayoutVllm();
    updateDataVllm();
  }
  else
  {
    drawLayoutGh();
    updateDataGh();
  }
}

void loop()
{
  updateClock();

  if (millis() - lastHeartbeat > 10000)
  {
    lastHeartbeat = millis();
    Serial.printf("[loop] heap=%u wifi=%d page=%d phase=%d\n", ESP.getFreeHeap(), WiFi.status(), g_page, g_phase);
  }

  if (g_phase == PH_IDLE && WiFi.status() == WL_CONNECTED && millis() >= g_next_cycle_ms)
  {
    Serial.println("==== fetch cycle START ====");
    g_phase = PH_QUOTA;
    g_phase_enter_ms = millis();
  }

  fetchTick();

  if (g_page == 1 && g_vllm_loaded && g_phase == PH_IDLE &&
      millis() - g_vllm_fast_ms >= VLLM_REFRESH_MS)
  {
    g_vllm_fast_ms = millis();
    if (fetch_vllm_metrics())
    {
      struct tm vti;
      if (getLocalTime(&vti))
        snprintf(g_vllm_time_buf, sizeof(g_vllm_time_buf), "updated %02d:%02d", vti.tm_hour, vti.tm_min);
      updateDataVllm();
    }
  }

  if (millis() - g_page_switch_ms > PAGE_SWITCH_MS)
  {
    g_page = (g_page + 1) % 3;
    g_page_switch_ms = millis();
    switchPage();
  }

  bool bootNow = digitalRead(BOOT_PIN);
  if (bootNow == LOW && g_last_boot == HIGH && millis() - g_boot_press_ms > 300)
  {
    g_boot_press_ms = millis();
    g_page = (g_page + 1) % 3;
    g_page_switch_ms = millis();
    if (g_rotation == 2)
      g_rotation = 0;
    else
      g_rotation = 2;
    tft.setRotation(g_rotation);
    calcLayout();
    calcLayoutVllm();
    calcLayoutGh();
    switchPage();
  }
  g_last_boot = bootNow;

  {
    static unsigned long s_clock_disp_ms = 0;
    if (millis() - s_clock_disp_ms >= 500)
    {
      s_clock_disp_ms = millis();
      tft.startWrite();
      if (g_page == 0)
        drawTextRight(238, Y_STATUS, g_clock_buf, FONT_SM, COLOR_DIM);
      else if (g_page == 1)
        drawTextRight(238, VLLM_Y_STATUS, g_clock_buf, FONT_SM, COLOR_DIM);
      else
        drawTextRight(238, GH_Y_STATUS, g_clock_buf, FONT_SM, COLOR_DIM);
      tft.endWrite();
    }
  }

  delay(100);
}
