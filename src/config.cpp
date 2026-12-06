#include "config.h"
#include <Preferences.h>
#include <cstring>

AppConfig g_cfg;
volatile uint32_t g_pendingRebootAt = 0;

static const char* NVS_NS = "x9d_bridge";

void configSetDefaults(AppConfig& cfg) {
  cfg.mode = MODE_BOTH;
  cfg.baud = 57600;
  cfg.invert = INVERT_OFF;
  strlcpy(cfg.ssid, "X9D-Telem", sizeof(cfg.ssid));
  strlcpy(cfg.password, "12345678", sizeof(cfg.password));
  cfg.udpEnabled = true;
  cfg.bleFormat = BLE_FMT_TEXT;
}

void configLoad(AppConfig& cfg) {
  configSetDefaults(cfg);

  Preferences prefs;
  if (!prefs.begin(NVS_NS, true)) {
    return;
  }

  uint8_t mode = prefs.getUChar("mode", cfg.mode);
  if (mode <= MODE_BOTH) cfg.mode = mode;

  uint32_t baud = prefs.getUInt("baud", cfg.baud);
  if (baud >= 1200 && baud <= 2000000) cfg.baud = baud;

  uint8_t inv = prefs.getUChar("invert", cfg.invert);
  if (inv <= INVERT_AUTO) cfg.invert = inv;

  String ssid = prefs.getString("ssid", cfg.ssid);
  if (ssid.length() >= 1 && ssid.length() <= 32) {
    strlcpy(cfg.ssid, ssid.c_str(), sizeof(cfg.ssid));
  }

  String pass = prefs.getString("pass", cfg.password);
  if (pass.length() == 0 || (pass.length() >= 8 && pass.length() <= 64)) {
    strlcpy(cfg.password, pass.c_str(), sizeof(cfg.password));
  }

  cfg.udpEnabled = prefs.getBool("udp", cfg.udpEnabled);

  uint8_t fmt = prefs.getUChar("blefmt", cfg.bleFormat);
  if (fmt <= BLE_FMT_TEXT) cfg.bleFormat = fmt;

  prefs.end();
}

void configSave(const AppConfig& cfg) {
  Preferences prefs;
  if (!prefs.begin(NVS_NS, false)) {
    return;
  }

  prefs.putUChar("mode", cfg.mode);
  prefs.putUInt("baud", cfg.baud);
  prefs.putUChar("invert", cfg.invert);
  prefs.putString("ssid", cfg.ssid);
  prefs.putString("pass", cfg.password);
  prefs.putBool("udp", cfg.udpEnabled);
  prefs.putUChar("blefmt", cfg.bleFormat);

  prefs.end();
}

const char* configModeName(uint8_t mode) {
  switch (mode) {
    case MODE_WIFI: return "WiFi";
    case MODE_BLE: return "BLE";
    case MODE_BOTH: return "WiFi+BLE";
    default: return "Unknown";
  }
}

const char* configInvertName(uint8_t inv) {
  switch (inv) {
    case INVERT_OFF: return "off";
    case INVERT_ON: return "on";
    case INVERT_AUTO: return "auto";
    default: return "off";
  }
}

const char* configBleFmtName(uint8_t fmt) {
  switch (fmt) {
    case BLE_FMT_RAW: return "raw";
    case BLE_FMT_TEXT: return "text";
    default: return "text";
  }
}

void scheduleReboot(uint32_t delayMs) {
  uint32_t target = millis() + delayMs;
  g_pendingRebootAt = (target == 0) ? 1 : target;
}
