#include <Arduino.h>
#include "config.h"
#include "sport.h"
#include "net_wifi.h"
#include "net_ble.h"

static bool s_uartInverted = false;
static uint32_t s_lastInvertAttemptMs = 0;
static uint32_t s_lastValidFrameMs = 0;
static uint32_t s_lastLogMs = 0;

static uint32_t s_btnDownAt = 0;
static bool s_btnWasDown = false;

static void setLed(bool on) {
  digitalWrite(PIN_LED, on ? LOW : HIGH);
}

static void blinkLedQuick(uint8_t count, uint16_t onMs = 80, uint16_t offMs = 80) {
  for (uint8_t i = 0; i < count; ++i) {
    setLed(true);
    delay(onMs);
    setLed(false);
    delay(offMs);
  }
}

static void setupUart(uint32_t baud, bool inverted) {
  Serial1.end();
  Serial1.setRxBufferSize(1024);
  Serial1.begin(baud, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX, inverted);
  g_sport.resetFrame();
}

static void updateLed() {
  uint32_t now = millis();
  if (s_lastValidFrameMs > 0 && (now - s_lastValidFrameMs) < 300) {
    // Fast flicker while receiving telemetry frames
    setLed(((now / 50) % 2) == 0);
  } else {
    // Slow blink when no telemetry is present
    setLed((now % 1500) < 150);
  }
}

static void checkBootButton() {
  bool down = (digitalRead(PIN_BOOT_BTN) == LOW);
  uint32_t now = millis();

  if (down && !s_btnWasDown) {
    s_btnWasDown = true;
    s_btnDownAt = now;
  } else if (!down && s_btnWasDown) {
    s_btnWasDown = false;
  } else if (down && s_btnWasDown && (now - s_btnDownAt >= 2000)) {
    g_cfg.mode = (uint8_t)((g_cfg.mode + 1) % 3);
    configSave(g_cfg);
    Serial.printf("[SYS] BOOT long press -> mode=%s, rebooting...\n",
                  configModeName(g_cfg.mode));
    blinkLedQuick(3);
    delay(50);
    ESP.restart();
  }
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  setLed(false);
  pinMode(PIN_BOOT_BTN, INPUT_PULLUP);

  Serial.begin(115200);
  delay(200);

  configLoad(g_cfg);

  s_uartInverted = (g_cfg.invert == INVERT_ON);
  Serial1.setRxBufferSize(1024);
  Serial1.begin(g_cfg.baud, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX, s_uartInverted);
  s_lastInvertAttemptMs = millis();

  if (g_cfg.mode == MODE_WIFI || g_cfg.mode == MODE_BOTH) {
    netWifiInit(g_cfg);
  }
  if (g_cfg.mode == MODE_BLE || g_cfg.mode == MODE_BOTH) {
    netBleInit(g_cfg);
  }

  Serial.printf("[SYS] X9D S.Port Telemetry Bridge started | mode=%s baud=%lu inv=%s\n",
                configModeName(g_cfg.mode),
                (unsigned long)g_cfg.baud,
                configInvertName(g_cfg.invert));
}

void loop() {
  if (g_pendingRebootAt != 0 && (int32_t)(millis() - g_pendingRebootAt) >= 0) {
    Serial.println("[SYS] Applying pending reboot...");
    delay(50);
    ESP.restart();
  }

  uint8_t rawBuf[256];
  size_t rawLen = 0;
  while (Serial1.available() > 0 && rawLen < sizeof(rawBuf)) {
    int c = Serial1.read();
    if (c < 0) break;
    uint8_t b = (uint8_t)c;
    rawBuf[rawLen++] = b;
    if (g_sport.feed(b)) {
      s_lastValidFrameMs = millis();
    }
  }

  if (rawLen > 0) {
    netWifiSendRaw(rawBuf, rawLen);
    netBleSendRaw(rawBuf, rawLen);
  }

  if (g_cfg.invert == INVERT_AUTO) {
    uint32_t now = millis();
    if (!g_sport.isTelemetryActive(3000) && (now - s_lastInvertAttemptMs >= 3000)) {
      s_uartInverted = !s_uartInverted;
      setupUart(g_cfg.baud, s_uartInverted);
      s_lastInvertAttemptMs = now;
      Serial.printf("[UART] Auto-invert toggled -> %s\n",
                    s_uartInverted ? "INVERTED" : "NORMAL");
    }
  }

  netWifiLoop(s_uartInverted);
  netBleLoop(s_uartInverted);
  checkBootButton();
  updateLed();

  uint32_t now = millis();
  if (now - s_lastLogMs >= 5000) {
    s_lastLogMs = now;
    const TelemetryState& st = g_sport.state();
    uint32_t age = g_sport.lastFrameAgeMs();
    Serial.printf("[STAT] mode=%s ip=%s ble=%s(%s) tcp=%u frames=%lu crcErr=%lu ageMs=%ld inv=%s\n",
                  configModeName(g_cfg.mode),
                  netWifiIp().c_str(),
                  netBleActive() ? (netBleConnected() ? "conn" : "adv") : "off",
                  configBleFmtName(g_cfg.bleFormat),
                  (unsigned)netWifiTcpClientCount(),
                  (unsigned long)st.frameCount,
                  (unsigned long)st.crcErrors,
                  st.frameCount > 0 ? (long)age : -1L,
                  s_uartInverted ? "inv" : "norm");
  }

  if (rawLen == 0) {
    delay(2);
  }
}
