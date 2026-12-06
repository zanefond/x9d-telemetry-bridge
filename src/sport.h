#pragma once

#include <Arduino.h>

constexpr uint8_t SPORT_MAX_CELLS = 12;

struct TelemetryState {
  // Link / Rx sensors
  uint8_t rssi;
  float a1;
  float a2;
  float rxbt;
  uint8_t swr;

  // Power / ESC / Battery
  float vfas;
  float curr;
  uint8_t cellsCount;
  float cellV[SPORT_MAX_CELLS];
  float cellsTotal;
  int32_t fuel;

  // Flight / Vario / RPM / Temp
  float alt;
  float vspd;
  uint32_t rpm;
  int32_t tmp1;
  int32_t tmp2;

  // GPS
  double gpsLat;
  double gpsLon;
  float gpsAlt;
  float gspdKnots;
  float hdg;

  // Presence flags
  bool hasRssi;
  bool hasA1;
  bool hasA2;
  bool hasRxbt;
  bool hasSwr;
  bool hasVfas;
  bool hasCurr;
  bool hasCells;
  bool hasAlt;
  bool hasVspd;
  bool hasFuel;
  bool hasGpsLat;
  bool hasGpsLon;
  bool hasGpsAlt;
  bool hasGspd;
  bool hasHdg;
  bool hasRpm;
  bool hasTmp1;
  bool hasTmp2;

  // Frame statistics
  uint32_t frameCount;
  uint32_t crcErrors;
  uint32_t lastFrameMs;
};

class SportParser {
 public:
  SportParser();
  void resetFrame();
  // Returns true when a valid S.Port frame (0x7E + 9 unstuffed bytes + valid CRC) completes
  bool feed(uint8_t byte);

  const TelemetryState& state() const { return _state; }
  uint32_t lastFrameAgeMs() const;
  bool isTelemetryActive(uint32_t timeoutMs = 3000) const;

 private:
  void decodePacket(const uint8_t* pkt);
  static bool checkCrc(const uint8_t* pkt);

  TelemetryState _state;
  uint8_t _buf[9];
  uint8_t _idx;
  bool _inFrame;
  bool _stuffed;
};

extern SportParser g_sport;

// Format telemetry state as JSON for WebSocket dashboard
size_t sportFormatJson(char* out, size_t maxLen, bool uartInverted);

// Format telemetry state as single-line human-readable text for BLE
size_t sportFormatBleText(char* out, size_t maxLen);
