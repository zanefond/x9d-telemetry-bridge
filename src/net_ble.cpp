#include "net_ble.h"
#include "sport.h"

#include <NimBLEDevice.h>
#include <cstring>

static const char* NUS_SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
static const char* NUS_RX_CHAR_UUID = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
static const char* NUS_TX_CHAR_UUID = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

static bool s_bleStarted = false;
static NimBLEServer* s_server = nullptr;
static NimBLECharacteristic* s_txChar = nullptr;
static volatile bool s_connected = false;
static volatile uint16_t s_connId = 0;

static portMUX_TYPE s_rxMux = portMUX_INITIALIZER_UNLOCKED;
static char s_rxCmd[96];
static volatile bool s_hasRxCmd = false;

static uint32_t s_lastTextSendMs = 0;

static size_t currentMaxPayload() {
  if (!s_server || !s_connected) return 20;
  uint16_t mtu = s_server->getPeerMTU(s_connId);
  if (mtu <= 23) return 20;
  size_t payload = (size_t)(mtu - 3);
  return payload > 240 ? 240 : payload;
}

static void bleNotifyChunked(const uint8_t* data, size_t len) {
  if (!s_bleStarted || !s_connected || !s_txChar || len == 0) return;
  size_t chunk = currentMaxPayload();
  size_t offset = 0;
  while (offset < len) {
    size_t n = len - offset;
    if (n > chunk) n = chunk;
    s_txChar->notify(data + offset, n);
    offset += n;
  }
}

static void bleReplyText(const char* text) {
  bleNotifyChunked((const uint8_t*)text, strlen(text));
}

class NusServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) override {
    (void)pServer;
    s_connId = desc->conn_handle;
    s_connected = true;
  }

  void onDisconnect(NimBLEServer* pServer) override {
    s_connected = false;
    pServer->startAdvertising();
  }
};

class NusRxCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* pCharacteristic) override {
    std::string val = pCharacteristic->getValue();
    if (val.empty()) return;

    portENTER_CRITICAL(&s_rxMux);
    size_t n = val.size();
    if (n >= sizeof(s_rxCmd)) n = sizeof(s_rxCmd) - 1;
    memcpy(s_rxCmd, val.data(), n);
    s_rxCmd[n] = '\0';
    s_hasRxCmd = true;
    portEXIT_CRITICAL(&s_rxMux);
  }
};

static NusServerCallbacks s_serverCb;
static NusRxCallbacks s_rxCb;

void netBleInit(const AppConfig& cfg) {
  (void)cfg;
  NimBLEDevice::init("X9D-Telem");
  NimBLEDevice::setMTU(247);

  s_server = NimBLEDevice::createServer();
  s_server->setCallbacks(&s_serverCb);

  NimBLEService* service = s_server->createService(NUS_SERVICE_UUID);
  s_txChar = service->createCharacteristic(
      NUS_TX_CHAR_UUID, NIMBLE_PROPERTY::NOTIFY);

  NimBLECharacteristic* rxChar = service->createCharacteristic(
      NUS_RX_CHAR_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  rxChar->setCallbacks(&s_rxCb);

  service->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(NUS_SERVICE_UUID);
  adv->setScanResponse(true);
  adv->start();

  s_bleStarted = true;
}

static void handleBleCommand(String cmd, bool uartInverted) {
  cmd.trim();
  cmd.toLowerCase();
  if (cmd.length() == 0) return;

  if (cmd == "mode wifi") {
    g_cfg.mode = MODE_WIFI;
    configSave(g_cfg);
    bleReplyText("OK mode=WiFi, rebooting...\n");
    scheduleReboot(400);
  } else if (cmd == "mode ble") {
    g_cfg.mode = MODE_BLE;
    configSave(g_cfg);
    bleReplyText("OK mode=BLE, rebooting...\n");
    scheduleReboot(400);
  } else if (cmd == "mode both") {
    g_cfg.mode = MODE_BOTH;
    configSave(g_cfg);
    bleReplyText("OK mode=WiFi+BLE, rebooting...\n");
    scheduleReboot(400);
  } else if (cmd == "fmt raw") {
    g_cfg.bleFormat = BLE_FMT_RAW;
    configSave(g_cfg);
    bleReplyText("OK fmt=raw\n");
  } else if (cmd == "fmt text") {
    g_cfg.bleFormat = BLE_FMT_TEXT;
    configSave(g_cfg);
    bleReplyText("OK fmt=text\n");
  } else if (cmd == "status") {
    const TelemetryState& st = g_sport.state();
    char msg[192];
    snprintf(msg, sizeof(msg),
             "mode=%s fmt=%s baud=%lu inv=%s(%s) frames=%lu crcErr=%lu\n",
             configModeName(g_cfg.mode),
             configBleFmtName(g_cfg.bleFormat),
             (unsigned long)g_cfg.baud,
             configInvertName(g_cfg.invert),
             uartInverted ? "inv" : "norm",
             (unsigned long)st.frameCount,
             (unsigned long)st.crcErrors);
    bleReplyText(msg);
  } else {
    bleReplyText("ERR cmds: mode wifi|ble|both, fmt raw|text, status\n");
  }
}

void netBleLoop(bool uartInverted) {
  if (!s_bleStarted) return;

  // Process any pending RX command
  char localCmd[96];
  bool hasCmd = false;
  portENTER_CRITICAL(&s_rxMux);
  if (s_hasRxCmd) {
    strlcpy(localCmd, s_rxCmd, sizeof(localCmd));
    s_hasRxCmd = false;
    hasCmd = true;
  }
  portEXIT_CRITICAL(&s_rxMux);

  if (hasCmd) {
    // Support multiple newline-separated lines or single line without newline
    char* p = localCmd;
    while (p && *p) {
      char* nl = strpbrk(p, "\r\n");
      if (nl) {
        *nl = '\0';
        handleBleCommand(String(p), uartInverted);
        p = nl + 1;
        while (*p == '\r' || *p == '\n') p++;
      } else {
        handleBleCommand(String(p), uartInverted);
        break;
      }
    }
  }

  // Send 1 Hz text line when in BLE_FMT_TEXT mode
  if (s_connected && g_cfg.bleFormat == BLE_FMT_TEXT) {
    uint32_t now = millis();
    if (now - s_lastTextSendMs >= 1000) {
      s_lastTextSendMs = now;
      char line[256];
      size_t n = sportFormatBleText(line, sizeof(line));
      if (n > 0) {
        bleNotifyChunked((const uint8_t*)line, n);
      }
    }
  }
}

void netBleSendRaw(const uint8_t* data, size_t len) {
  if (!s_bleStarted || !s_connected || g_cfg.bleFormat != BLE_FMT_RAW) return;
  bleNotifyChunked(data, len);
}

bool netBleActive() {
  return s_bleStarted;
}

bool netBleConnected() {
  return s_bleStarted && s_connected;
}
