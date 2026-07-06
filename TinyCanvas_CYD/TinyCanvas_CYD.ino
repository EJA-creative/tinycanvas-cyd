// CYD Drawing Pad with Google Drive upload
// Board: ESP32-2432S028R / CYD 2.8, ILI9341 + XPT2046

#include <Arduino.h>
#include <HTTPClient.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <XPT2046_Touchscreen.h>
#include <mbedtls/base64.h>
#include <vector>

#include "secrets.h"

static const int SCREEN_W = 320;
static const int SCREEN_H = 240;
static const int TOOLBAR_H = 40;
static const int DISPLAY_SCALE = 4;
static const int DRAW_W = SCREEN_W / DISPLAY_SCALE;       // 80
static const int DRAW_H = (SCREEN_H - TOOLBAR_H) / DISPLAY_SCALE;  // 50

static const int TOUCH_CS_PIN = 33;
static const int TOUCH_IRQ_PIN = 36;
static const int TOUCH_CLK_PIN = 25;
static const int TOUCH_MISO_PIN = 39;
static const int TOUCH_MOSI_PIN = 32;
static const int TOUCH_RAW_MIN_X = 250;
static const int TOUCH_RAW_MAX_X = 3850;
static const int TOUCH_RAW_MIN_Y = 220;
static const int TOUCH_RAW_MAX_Y = 3850;

static const int TFT_BACKLIGHT_PIN = 21;

TFT_eSPI tft = TFT_eSPI();
SPIClass touchSPI(HSPI);
XPT2046_Touchscreen touch(TOUCH_CS_PIN, TOUCH_IRQ_PIN);

static uint16_t drawing[DRAW_W * DRAW_H];
static uint16_t brushColor = TFT_WHITE;
static int brushSizeIndex = 0;
static bool hadLastPoint = false;
static int lastX = 0;
static int lastY = 0;
static unsigned long statusUntilMs = 0;
static String statusText = "Draw";
static uint16_t statusColor = TFT_WHITE;

static const uint16_t palette[] = {
    TFT_WHITE,
    TFT_RED,
    TFT_YELLOW,
    TFT_GREEN,
    TFT_CYAN,
    TFT_BLUE,
    TFT_MAGENTA,
};
static const int PALETTE_COUNT = sizeof(palette) / sizeof(palette[0]);
static const char* BRUSH_LABELS[] = {"S", "M", "L"};
static const int BRUSH_RADIUS[] = {0, 1, 2};
static const int BRUSH_SIZE_COUNT = sizeof(BRUSH_RADIUS) / sizeof(BRUSH_RADIUS[0]);

int clampInt(int value, int low, int high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

int screenMapX(int rawX) {
  rawX = clampInt(rawX, TOUCH_RAW_MIN_X, TOUCH_RAW_MAX_X);
  return map(rawX, TOUCH_RAW_MIN_X, TOUCH_RAW_MAX_X, 0, SCREEN_W - 1);
}

int screenMapY(int rawY) {
  rawY = clampInt(rawY, TOUCH_RAW_MIN_Y, TOUCH_RAW_MAX_Y);
  return map(rawY, TOUCH_RAW_MIN_Y, TOUCH_RAW_MAX_Y, 0, SCREEN_H - 1);
}

bool readTouchPoint(int& sx, int& sy) {
  if (!touch.touched()) return false;
  TS_Point p = touch.getPoint();
  sx = screenMapX(p.x);
  sy = screenMapY(p.y);
  return sx >= 0 && sx < SCREEN_W && sy >= 0 && sy < SCREEN_H;
}

void setStatus(const String& text, uint16_t color = TFT_WHITE, unsigned long ms = 1800) {
  statusText = text;
  statusColor = color;
  statusUntilMs = millis() + ms;
  tft.fillRect(204, 4, 112, 22, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(statusColor, TFT_BLACK);
  tft.drawString(statusText, 260, 15, 2);
}

void drawToolbar() {
  const int y = SCREEN_H - TOOLBAR_H;
  tft.fillRect(0, y, SCREEN_W, TOOLBAR_H, TFT_DARKGREY);
  tft.drawFastHLine(0, y, SCREEN_W, TFT_WHITE);

  for (int i = 0; i < PALETTE_COUNT; ++i) {
    int x = 4 + i * 24;
    tft.fillRoundRect(x, y + 7, 22, 26, 4, palette[i]);
    tft.drawRoundRect(x, y + 7, 22, 26, 4, palette[i] == brushColor ? TFT_BLACK : TFT_WHITE);
    if (palette[i] == TFT_WHITE) {
      tft.drawRoundRect(x + 1, y + 8, 20, 24, 3, TFT_DARKGREY);
    }
  }

  tft.setTextDatum(MC_DATUM);
  tft.fillRoundRect(176, y + 6, 34, 28, 4, TFT_NAVY);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.drawString(BRUSH_LABELS[brushSizeIndex], 193, y + 20, 2);

  tft.fillRoundRect(216, y + 6, 28, 28, 4, TFT_RED);
  tft.setTextColor(TFT_WHITE, TFT_RED);
  tft.drawString("X", 230, y + 20, 2);

  tft.fillRoundRect(250, y + 6, 66, 28, 4, TFT_DARKGREEN);
  tft.setTextColor(TFT_WHITE, TFT_DARKGREEN);
  tft.drawString("SAVE", 283, y + 20, 2);
}

void clearDrawing() {
  for (int i = 0; i < DRAW_W * DRAW_H; ++i) drawing[i] = TFT_BLACK;
  tft.fillRect(0, 0, SCREEN_W, SCREEN_H - TOOLBAR_H, TFT_BLACK);
  hadLastPoint = false;
  setStatus("Cleared", TFT_YELLOW);
}

void plotLogicalPixel(int x, int y, uint16_t color) {
  if (x < 0 || x >= DRAW_W || y < 0 || y >= DRAW_H) return;
  drawing[y * DRAW_W + x] = color;
  tft.fillRect(x * DISPLAY_SCALE, y * DISPLAY_SCALE, DISPLAY_SCALE, DISPLAY_SCALE, color);
}

void drawBrushAt(int x, int y) {
  int lx = x / DISPLAY_SCALE;
  int ly = y / DISPLAY_SCALE;
  int radius = BRUSH_RADIUS[brushSizeIndex];
  for (int dy = -radius; dy <= radius; ++dy) {
    for (int dx = -radius; dx <= radius; ++dx) {
      plotLogicalPixel(lx + dx, ly + dy, brushColor);
    }
  }
}

void drawLine(int x0, int y0, int x1, int y1) {
  int dx = abs(x1 - x0);
  int sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0);
  int sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;

  while (true) {
    drawBrushAt(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void handleToolbarTap(int x, int y) {
  hadLastPoint = false;
  const int toolbarY = SCREEN_H - TOOLBAR_H;

  for (int i = 0; i < PALETTE_COUNT; ++i) {
    int bx = 4 + i * 24;
    if (x >= bx && x < bx + 22 && y >= toolbarY + 7 && y < toolbarY + 33) {
      brushColor = palette[i];
      drawToolbar();
      setStatus("Color", TFT_WHITE, 800);
      return;
    }
  }

  if (x >= 176 && x < 210 && y >= toolbarY + 6 && y < toolbarY + 34) {
    brushSizeIndex = (brushSizeIndex + 1) % BRUSH_SIZE_COUNT;
    drawToolbar();
    setStatus("Size " + String(BRUSH_LABELS[brushSizeIndex]), TFT_WHITE, 900);
    return;
  }

  if (x >= 216 && x < 244 && y >= toolbarY + 6 && y < toolbarY + 34) {
    clearDrawing();
    return;
  }

  if (x >= 250 && x < 316 && y >= toolbarY + 6 && y < toolbarY + 34) {
    uploadDrawing();
    return;
  }
}

void writeLe16(std::vector<uint8_t>& out, uint16_t value) {
  out.push_back(value & 0xFF);
  out.push_back((value >> 8) & 0xFF);
}

void writeLe32(std::vector<uint8_t>& out, uint32_t value) {
  out.push_back(value & 0xFF);
  out.push_back((value >> 8) & 0xFF);
  out.push_back((value >> 16) & 0xFF);
  out.push_back((value >> 24) & 0xFF);
}

std::vector<uint8_t> makeBmp() {
  const uint32_t rowBytes = ((DRAW_W * 3U + 3U) / 4U) * 4U;
  const uint32_t pixelBytes = rowBytes * DRAW_H;
  const uint32_t fileBytes = 54 + pixelBytes;

  std::vector<uint8_t> bmp;
  bmp.reserve(fileBytes);

  bmp.push_back('B');
  bmp.push_back('M');
  writeLe32(bmp, fileBytes);
  writeLe16(bmp, 0);
  writeLe16(bmp, 0);
  writeLe32(bmp, 54);
  writeLe32(bmp, 40);
  writeLe32(bmp, DRAW_W);
  writeLe32(bmp, DRAW_H);
  writeLe16(bmp, 1);
  writeLe16(bmp, 24);
  writeLe32(bmp, 0);
  writeLe32(bmp, pixelBytes);
  writeLe32(bmp, 2835);
  writeLe32(bmp, 2835);
  writeLe32(bmp, 0);
  writeLe32(bmp, 0);

  for (int y = DRAW_H - 1; y >= 0; --y) {
    uint32_t rowStart = bmp.size();
    for (int x = 0; x < DRAW_W; ++x) {
      uint16_t c = drawing[y * DRAW_W + x];
      uint8_t r = ((c >> 11) & 0x1F) * 255 / 31;
      uint8_t g = ((c >> 5) & 0x3F) * 255 / 63;
      uint8_t b = (c & 0x1F) * 255 / 31;
      bmp.push_back(b);
      bmp.push_back(g);
      bmp.push_back(r);
    }
    while ((bmp.size() - rowStart) < rowBytes) bmp.push_back(0);
  }

  return bmp;
}

String base64Encode(const std::vector<uint8_t>& bytes) {
  size_t encodedLen = 0;
  mbedtls_base64_encode(nullptr, 0, &encodedLen, bytes.data(), bytes.size());

  std::vector<uint8_t> encoded(encodedLen + 1);
  if (mbedtls_base64_encode(encoded.data(), encoded.size(), &encodedLen, bytes.data(), bytes.size()) != 0) {
    return "";
  }
  encoded[encodedLen] = '\0';
  return String((const char*)encoded.data());
}

bool configLooksReady() {
  return strlen(WIFI_SSID) > 0 &&
         strlen(WIFI_PASSWORD) > 0 &&
         strncmp(WIFI_SSID, "YOUR_", 5) != 0 &&
         strncmp(WIFI_PASSWORD, "YOUR_", 5) != 0 &&
         strncmp(UPLOAD_URL, "YOUR_", 5) != 0 &&
         strncmp(UPLOAD_TOKEN, "YOUR_", 5) != 0;
}

void connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return;

  setStatus("WiFi...", TFT_CYAN, 10000);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(250);
  }
}

void uploadDrawing() {
  if (!configLooksReady()) {
    setStatus("Config", TFT_RED, 2500);
    return;
  }

  connectWifi();
  if (WiFi.status() != WL_CONNECTED) {
    setStatus("No WiFi", TFT_RED, 2500);
    return;
  }

  setStatus("Saving...", TFT_CYAN, 10000);
  std::vector<uint8_t> bmp = makeBmp();
  String encoded = base64Encode(bmp);
  if (encoded.length() == 0) {
    setStatus("Encode fail", TFT_RED, 2500);
    return;
  }

  String filename = "cyd-drawing-" + String(millis()) + ".bmp";
  String payload;
  payload.reserve(encoded.length() + 220);
  payload += "{\"token\":\"";
  payload += UPLOAD_TOKEN;
  payload += "\",\"filename\":\"";
  payload += filename;
  payload += "\",\"mimeType\":\"image/bmp\",\"data\":\"";
  payload += encoded;
  payload += "\"}";

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  http.setTimeout(20000);
  if (!http.begin(client, UPLOAD_URL)) {
    setStatus("URL fail", TFT_RED, 2500);
    return;
  }

  http.addHeader("Content-Type", "application/json");
  int code = http.POST(payload);
  http.end();

  // Apps Script commonly saves the file and then returns a 302 redirect.
  // Treat that redirect as success so the ESP32 does not spend memory chasing it.
  if (code >= 200 && code < 400) {
    setStatus("Saved!", TFT_GREEN, 3000);
  } else {
    setStatus("Fail " + String(code), TFT_RED, 3000);
  }
}

void setup() {
  pinMode(TFT_BACKLIGHT_PIN, OUTPUT);
  digitalWrite(TFT_BACKLIGHT_PIN, HIGH);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextWrap(false);

  touchSPI.begin(TOUCH_CLK_PIN, TOUCH_MISO_PIN, TOUCH_MOSI_PIN, TOUCH_CS_PIN);
  touch.begin(touchSPI);

  for (int i = 0; i < DRAW_W * DRAW_H; ++i) drawing[i] = TFT_BLACK;
  drawToolbar();
  setStatus("Draw", TFT_WHITE, 1200);
}

void loop() {
  int x = 0;
  int y = 0;
  bool pressed = readTouchPoint(x, y);

  if (!pressed) {
    hadLastPoint = false;
    if (statusUntilMs != 0 && millis() > statusUntilMs) {
      statusUntilMs = 0;
      setStatus("Draw", TFT_WHITE, 1200);
    }
    delay(8);
    return;
  }

  if (y >= SCREEN_H - TOOLBAR_H) {
    handleToolbarTap(x, y);
    delay(220);
    return;
  }

  if (hadLastPoint) {
    drawLine(lastX, lastY, x, y);
  } else {
    drawBrushAt(x, y);
  }
  lastX = x;
  lastY = y;
  hadLastPoint = true;
  delay(8);
}
