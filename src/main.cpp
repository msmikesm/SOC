#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <WiFi.h>
#include <NimBLEDevice.h>

// ================= DISPLAY =================
class LGFX : public lgfx::LGFX_Device
{
  lgfx::Panel_ST7735S _panel;
  lgfx::Bus_SPI _bus;

public:
  LGFX()
  {
    auto cfg = _bus.config();
    cfg.spi_host = SPI2_HOST;
    cfg.spi_mode = 0;
    cfg.freq_write = 27000000;

    cfg.pin_sclk = 10;
    cfg.pin_mosi = 11;
    cfg.pin_miso = -1;
    cfg.pin_dc = 13;

    _bus.config(cfg);
    _panel.setBus(&_bus);

    auto pcfg = _panel.config();
    pcfg.pin_cs = 12;
    pcfg.pin_rst = 14;

    pcfg.panel_width = 80;
    pcfg.panel_height = 160;

    pcfg.offset_x = 26;
    pcfg.offset_y = 1;

    pcfg.invert = true;

    _panel.config(pcfg);
    setPanel(&_panel);
  }
};

LGFX tft;

// ================= STATE =================
int view = 0;
#define BTN 0
bool lastBtn = 1;

// ================= WIFI =================
struct WiFiState
{
  int count;
  int avgRssi;
} wifiState;

unsigned long lastWifiScan = 0;

// ================= DEVICE =================
struct Device
{
  String id;
  int rssi;
  int lastRssi;
  int trend;

  uint8_t hits;
  uint8_t score;
};

Device devices[10];

// ================= INIT =================
void initDevices()
{
  for (int i = 0; i < 10; i++)
  {
    devices[i].id = "";
    devices[i].rssi = -999;
    devices[i].lastRssi = -999;
    devices[i].trend = 0;
    devices[i].hits = 0;
    devices[i].score = 0;
  }
}

// ================= DEVICE HELPERS =================
int findDevice(String id)
{
  for (int i = 0; i < 10; i++)
  {
    if (devices[i].id == id)
      return i;
  }
  return -1;
}

void addDevice(String id, int rssi)
{
  int idx = findDevice(id);

  if (idx == -1)
  {
    for (int i = 0; i < 10; i++)
    {
      if (devices[i].id == "")
      {
        devices[i].id = id;
        devices[i].hits = 1;
        devices[i].score = 5;
        idx = i;
        break;
      }
    }
  }

  if (idx != -1)
  {
    devices[idx].hits++;

    devices[idx].lastRssi = devices[idx].rssi;
    devices[idx].rssi = rssi;

    devices[idx].trend =
        (rssi > devices[idx].lastRssi) ? 1 : (rssi < devices[idx].lastRssi) ? -1
                                                                            : 0;

    devices[idx].score += 2;
    if (devices[idx].score > 255)
      devices[idx].score = 255;
  }
}

// ================= GHOST CLEANUP =================
void ghostCleanup()
{
  for (int i = 0; i < 10; i++)
  {

    if (devices[i].id == "")
      continue;

    if (devices[i].score > 0)
      devices[i].score--;

    devices[i].hits = max(0, devices[i].hits - 1);

    if (devices[i].score == 0)
    {
      devices[i].id = "";
      devices[i].rssi = -999;
      devices[i].hits = 0;
      devices[i].trend = 0;
    }
  }
}

// ================= BLE =================
int bleActivity = 0;
int bestRssi = -100;

void bleScan()
{
  NimBLEScan *scan = NimBLEDevice::getScan();

  scan->setActiveScan(true);
  scan->setInterval(60);
  scan->setWindow(20);

  scan->start(2, false);

  NimBLEScanResults res = scan->getResults();

  int count = res.getCount();
  bleActivity = count;
  bestRssi = -100;

  for (int i = 0; i < count && i < 10; i++)
  {
    const NimBLEAdvertisedDevice *dev = res.getDevice(i);

    String id = dev->getAddress().toString().c_str();
    int rssi = dev->getRSSI();

    addDevice(id, rssi);

    if (rssi > bestRssi)
      bestRssi = rssi;
  }

  NimBLEDevice::getScan()->clearResults();
}

// ================= WIFI =================
bool isRouterNoise(int rssi)
{
  return (rssi > -50);
}

void wifiScan()
{
  if (millis() - lastWifiScan < 6000)
    return;
  lastWifiScan = millis();

  int n = WiFi.scanNetworks(false, true);

  int sum = 0;
  int valid = 0;

  for (int i = 0; i < n; i++)
  {
    int r = WiFi.RSSI(i);

    if (!isRouterNoise(r))
    {
      sum += r;
      valid++;
    }
  }

  wifiState.count = valid;
  wifiState.avgRssi = (valid > 0) ? sum / valid : -90;
}

// ================= ACTIVITY =================
float activityIndex()
{
  float bleA = constrain(bleActivity, 0, 10) * 10;
  float wifiA = constrain(wifiState.count, 0, 10) * 5;

  return (bleA * 0.7 + wifiA * 0.3);
}

// ================= RADAR =================
void drawRadar(float a)
{

  static float prev = 0;
  float delta = a - prev;
  prev = a;

  int color;

  if (a > 60 && delta > 4)
    color = TFT_RED;
  else if (a > 30)
    color = TFT_YELLOW;
  else
    color = TFT_GREEN;

  tft.fillScreen(color);
  tft.setTextColor(TFT_BLACK);

  tft.setCursor(2, 2);
  tft.print("RADAR v10.4");

  tft.setCursor(2, 20);
  tft.printf("ACT:%d", (int)a);

  tft.setCursor(2, 40);
  tft.printf("BLE:%d WIFI:%d", bleActivity, wifiState.count);

  tft.setCursor(2, 60);

  if (delta > 3)
    tft.print("RISING");
  else if (delta < -3)
    tft.print("FALLING");
  else
    tft.print("STABLE");
}

// ================= AREA =================
void drawArea()
{
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_CYAN);

  tft.setCursor(2, 2);
  tft.printf("BLE:%d PRI", bleActivity);

  tft.setCursor(2, 18);
  tft.printf("WIFI:%d", wifiState.count);
}

// ================= TOP =================
void drawTop()
{
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_YELLOW);

  tft.setCursor(2, 2);
  tft.print("TOP DEVICES");

  int line = 0;

  for (int i = 0; i < 10 && line < 5; i++)
  {
    if (devices[i].score >= 3)
    {
      tft.setCursor(2, 20 + line * 14);

      String shortId = devices[i].id;
      shortId = shortId.substring(shortId.length() - 5);

      tft.printf("%s %d", shortId.c_str(), devices[i].rssi);

      line++;
    }
  }
}

// ================= BUTTON =================
void handleButton()
{
  bool b = digitalRead(BTN);

  if (lastBtn == 1 && b == 0)
  {
    view = (view + 1) % 3;
  }

  lastBtn = b;
}

// ================= SETUP =================
void setup()
{
  pinMode(38, OUTPUT);
  digitalWrite(38, HIGH);

  pinMode(BTN, INPUT_PULLUP);

  tft.init();
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  NimBLEDevice::init("");

  initDevices();
}

// ================= LOOP =================
void loop()
{
  handleButton();

  wifiScan();
  bleScan();

  ghostCleanup();

  float act = activityIndex();

  if (view == 0)
    drawRadar(act);
  if (view == 1)
    drawArea();
  if (view == 2)
    drawTop();

  delay(650);
}