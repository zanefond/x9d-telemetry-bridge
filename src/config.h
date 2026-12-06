#pragma once

#include <Arduino.h>

// Hardware pin definitions for ESP32-C3 SuperMini
constexpr int PIN_UART_RX = 20;
constexpr int PIN_UART_TX = 21;
constexpr int PIN_LED = 8;       // Active LOW
constexpr int PIN_BOOT_BTN = 9;  // Active LOW, internal pullup

enum BridgeMode : uint8_t {
  MODE_WIFI = 0,
  MODE_BLE = 1,
  MODE_BOTH = 2,
};

enum UartInvertMode : uint8_t {
  INVERT_OFF = 0,
  INVERT_ON = 1,
  INVERT_AUTO = 2,
};

enum BleFormat : uint8_t {
  BLE_FMT_RAW = 0,
  BLE_FMT_TEXT = 1,
};

struct AppConfig {
  uint8_t mode;
  uint32_t baud;
  uint8_t invert;
  char ssid[33];
  char password[65];
  bool udpEnabled;
  uint8_t bleFormat;
};

void configSetDefaults(AppConfig& cfg);
void configLoad(AppConfig& cfg);
void configSave(const AppConfig& cfg);

const char* configModeName(uint8_t mode);
const char* configInvertName(uint8_t inv);
const char* configBleFmtName(uint8_t fmt);

// Global config and pending reboot helper
extern AppConfig g_cfg;
extern volatile uint32_t g_pendingRebootAt;
void scheduleReboot(uint32_t delayMs = 500);
