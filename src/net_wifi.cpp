#include "net_wifi.h"
#include "sport.h"
#include "web_page.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <ESPAsyncWebServer.h>

constexpr uint16_t TCP_PORT = 5760;
constexpr uint16_t UDP_PORT = 5761;
constexpr uint8_t MAX_TCP_CLIENTS = 3;
constexpr uint32_t WS_PUSH_INTERVAL_MS = 200;  // 5 Hz

static bool s_wifiStarted = false;
static WiFiServer s_tcpServer(TCP_PORT);
static WiFiClient s_tcpClients[MAX_TCP_CLIENTS];
static WiFiUDP s_udp;
static AsyncWebServer s_http(80);
static AsyncWebSocket s_ws("/ws");
static uint32_t s_lastWsPushMs = 0;
static bool s_uartInverted = false;

static String jsonEscape(const char* src) {
  String out;
  out.reserve(strlen(src) + 8);
  for (const char* p = src; *p; ++p) {
    if (*p == '"' || *p == '\\') {
      out += '\\';
      out += *p;
    } else if ((uint8_t)*p >= 0x20) {
      out += *p;
    }
  }
  return out;
}

static void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                      AwsEventType type, void* arg, uint8_t* data, size_t len) {
  (void)server;
  (void)arg;
  (void)data;
  (void)len;
  if (type == WS_EVT_CONNECT) {
    char buf[512];
    size_t n = sportFormatJson(buf, sizeof(buf), s_uartInverted);
    if (n > 0) {
      client->text(buf, n);
    }
  }
}

void netWifiInit(const AppConfig& cfg) {
  WiFi.mode(WIFI_AP);
  IPAddress apIp(192, 168, 4, 1);
  IPAddress netmask(255, 255, 255, 0);
  WiFi.softAPConfig(apIp, apIp, netmask);

  const char* pass = (strlen(cfg.password) >= 8) ? cfg.password : nullptr;
  WiFi.softAP(cfg.ssid, pass);

  s_tcpServer.begin();
  s_tcpServer.setNoDelay(true);

  s_udp.begin(UDP_PORT);

  s_ws.onEvent(onWsEvent);
  s_http.addHandler(&s_ws);

  s_http.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(200, "text/html; charset=utf-8", WEB_PAGE_HTML);
  });

  s_http.on("/api/settings", HTTP_GET, [](AsyncWebServerRequest* request) {
    String json = "{";
    json += "\"mode\":" + String(g_cfg.mode);
    json += ",\"baud\":" + String(g_cfg.baud);
    json += ",\"invert\":" + String(g_cfg.invert);
    json += ",\"ssid\":\"" + jsonEscape(g_cfg.ssid) + "\"";
    json += ",\"password\":\"" + jsonEscape(g_cfg.password) + "\"";
    json += ",\"udp\":" + String(g_cfg.udpEnabled ? "true" : "false");
    json += ",\"bleFmt\":" + String(g_cfg.bleFormat);
    json += "}";
    request->send(200, "application/json", json);
  });

  s_http.on("/api/settings", HTTP_POST, [](AsyncWebServerRequest* request) {
    AppConfig next = g_cfg;

    if (request->hasParam("mode", true)) {
      int m = request->getParam("mode", true)->value().toInt();
      if (m < 0 || m > 2) {
        request->send(400, "application/json", "{\"ok\":false,\"err\":\"mode\"}");
        return;
      }
      next.mode = (uint8_t)m;
    }

    if (request->hasParam("baud", true)) {
      uint32_t b = (uint32_t)request->getParam("baud", true)->value().toInt();
      if (b < 1200 || b > 2000000) {
        request->send(400, "application/json", "{\"ok\":false,\"err\":\"baud\"}");
        return;
      }
      next.baud = b;
    }

    if (request->hasParam("invert", true)) {
      int inv = request->getParam("invert", true)->value().toInt();
      if (inv < 0 || inv > 2) {
        request->send(400, "application/json", "{\"ok\":false,\"err\":\"invert\"}");
        return;
      }
      next.invert = (uint8_t)inv;
    }

    if (request->hasParam("ssid", true)) {
      String s = request->getParam("ssid", true)->value();
      s.trim();
      if (s.length() < 1 || s.length() > 32) {
        request->send(400, "application/json", "{\"ok\":false,\"err\":\"ssid\"}");
        return;
      }
      strlcpy(next.ssid, s.c_str(), sizeof(next.ssid));
    }

    if (request->hasParam("password", true)) {
      String p = request->getParam("password", true)->value();
      if (p.length() != 0 && (p.length() < 8 || p.length() > 64)) {
        request->send(400, "application/json", "{\"ok\":false,\"err\":\"password\"}");
        return;
      }
      strlcpy(next.password, p.c_str(), sizeof(next.password));
    }

    if (request->hasParam("udp", true)) {
      String u = request->getParam("udp", true)->value();
      next.udpEnabled = (u == "1" || u == "true" || u == "on");
    }

    if (request->hasParam("bleFmt", true)) {
      int fmt = request->getParam("bleFmt", true)->value().toInt();
      if (fmt < 0 || fmt > 1) {
        request->send(400, "application/json", "{\"ok\":false,\"err\":\"bleFmt\"}");
        return;
      }
      next.bleFormat = (uint8_t)fmt;
    }

    g_cfg = next;
    configSave(g_cfg);
    request->send(200, "application/json", "{\"ok\":true}");
    scheduleReboot(500);
  });

  s_http.begin();
  s_wifiStarted = true;
}

void netWifiLoop(bool uartInverted) {
  if (!s_wifiStarted) return;
  s_uartInverted = uartInverted;

  // Cleanup disconnected TCP clients
  for (uint8_t i = 0; i < MAX_TCP_CLIENTS; ++i) {
    if (s_tcpClients[i] && !s_tcpClients[i].connected()) {
      s_tcpClients[i].stop();
    }
    if (s_tcpClients[i] && s_tcpClients[i].connected()) {
      while (s_tcpClients[i].available() > 0) {
        s_tcpClients[i].read();
      }
    }
  }

  // Accept incoming TCP clients (up to MAX_TCP_CLIENTS)
  if (s_tcpServer.hasClient()) {
    WiFiClient incoming = s_tcpServer.available();
    bool placed = false;
    for (uint8_t i = 0; i < MAX_TCP_CLIENTS; ++i) {
      if (!s_tcpClients[i] || !s_tcpClients[i].connected()) {
        if (s_tcpClients[i]) s_tcpClients[i].stop();
        s_tcpClients[i] = incoming;
        s_tcpClients[i].setNoDelay(true);
        placed = true;
        break;
      }
    }
    if (!placed) {
      incoming.stop();
    }
  }

  // WebSocket maintenance & 5 Hz telemetry broadcast
  s_ws.cleanupClients();
  uint32_t now = millis();
  if (now - s_lastWsPushMs >= WS_PUSH_INTERVAL_MS) {
    s_lastWsPushMs = now;
    if (s_ws.count() > 0 && s_ws.availableForWriteAll()) {
      char buf[512];
      size_t n = sportFormatJson(buf, sizeof(buf), s_uartInverted);
      if (n > 0) {
        s_ws.textAll(buf, n);
      }
    }
  }
}

void netWifiSendRaw(const uint8_t* data, size_t len) {
  if (!s_wifiStarted || len == 0) return;

  for (uint8_t i = 0; i < MAX_TCP_CLIENTS; ++i) {
    if (s_tcpClients[i] && s_tcpClients[i].connected()) {
      s_tcpClients[i].write(data, len);
    }
  }

  if (g_cfg.udpEnabled && WiFi.softAPgetStationNum() > 0) {
    IPAddress bcast(192, 168, 4, 255);
    if (s_udp.beginPacket(bcast, UDP_PORT)) {
      s_udp.write(data, len);
      s_udp.endPacket();
    }
  }
}

bool netWifiActive() {
  return s_wifiStarted;
}

String netWifiIp() {
  if (!s_wifiStarted) return "N/A";
  return WiFi.softAPIP().toString();
}

uint8_t netWifiTcpClientCount() {
  if (!s_wifiStarted) return 0;
  uint8_t count = 0;
  for (uint8_t i = 0; i < MAX_TCP_CLIENTS; ++i) {
    if (s_tcpClients[i] && s_tcpClients[i].connected()) {
      count++;
    }
  }
  return count;
}
