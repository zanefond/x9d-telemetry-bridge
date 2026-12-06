#include "sport.h"
#include <cstdio>
#include <cstring>

SportParser g_sport;

SportParser::SportParser() : _idx(0), _inFrame(false), _stuffed(false) {
  memset(&_state, 0, sizeof(_state));
}

void SportParser::resetFrame() {
  _idx = 0;
  _inFrame = false;
  _stuffed = false;
}

uint32_t SportParser::lastFrameAgeMs() const {
  if (_state.frameCount == 0) {
    return 0xFFFFFFFFu;
  }
  return millis() - _state.lastFrameMs;
}

bool SportParser::isTelemetryActive(uint32_t timeoutMs) const {
  return _state.frameCount > 0 && (millis() - _state.lastFrameMs) < timeoutMs;
}

bool SportParser::checkCrc(const uint8_t* pkt) {
  uint16_t crc = 0;
  for (int i = 1; i < 9; ++i) {
    crc += pkt[i];
    crc += (crc >> 8);
    crc &= 0x00FFu;
  }
  return crc == 0x00FFu;
}

bool SportParser::feed(uint8_t byte) {
  if (byte == 0x7Eu) {
    _idx = 0;
    _inFrame = true;
    _stuffed = false;
    return false;
  }

  if (!_inFrame) {
    return false;
  }

  if (_stuffed) {
    byte ^= 0x20u;
    _stuffed = false;
  } else if (byte == 0x7Du) {
    _stuffed = true;
    return false;
  }

  _buf[_idx++] = byte;
  if (_idx < 9) {
    return false;
  }

  _inFrame = false;
  _idx = 0;

  if (!checkCrc(_buf)) {
    _state.crcErrors++;
    return false;
  }

  _state.frameCount++;
  _state.lastFrameMs = millis();
  decodePacket(_buf);
  return true;
}

void SportParser::decodePacket(const uint8_t* pkt) {
  uint8_t prim = pkt[1];
  if (prim != 0x10u) {
    return;
  }

  uint16_t appId = (uint16_t)pkt[2] | ((uint16_t)pkt[3] << 8);
  uint32_t uval = (uint32_t)pkt[4] |
                  ((uint32_t)pkt[5] << 8) |
                  ((uint32_t)pkt[6] << 16) |
                  ((uint32_t)pkt[7] << 24);
  int32_t sval = (int32_t)uval;

  // Exact link IDs
  switch (appId) {
    case 0xF101u:
      _state.rssi = (uint8_t)(uval & 0xFFu);
      _state.hasRssi = true;
      return;
    case 0xF102u:
      _state.a1 = (float)(uval & 0xFFu) * 0.1f;
      _state.hasA1 = true;
      return;
    case 0xF103u:
      _state.a2 = (float)(uval & 0xFFu) * 0.1f;
      _state.hasA2 = true;
      return;
    case 0xF104u:
      _state.rxbt = (float)(uval & 0xFFu) * 0.1f;
      _state.hasRxbt = true;
      return;
    case 0xF105u:
      _state.swr = (uint8_t)(uval & 0xFFu);
      _state.hasSwr = true;
      return;
    default:
      break;
  }

  // Range-based sensor AppIDs (0x0XX0 - 0x0XXF)
  uint16_t baseId = appId & 0xFFF0u;
  switch (baseId) {
    case 0x0100u:  // Alt
      _state.alt = (float)sval / 100.0f;
      _state.hasAlt = true;
      break;
    case 0x0110u:  // VSpd
      _state.vspd = (float)sval / 100.0f;
      _state.hasVspd = true;
      break;
    case 0x0200u:  // Curr
      _state.curr = (float)sval / 10.0f;
      _state.hasCurr = true;
      break;
    case 0x0210u:  // VFAS
      _state.vfas = (float)sval / 100.0f;
      _state.hasVfas = true;
      break;
    case 0x0300u: {  // Cells
      uint8_t count = (uint8_t)((uval & 0xF0u) >> 4);
      uint8_t idx = (uint8_t)(uval & 0x0Fu);
      if (count > SPORT_MAX_CELLS) count = SPORT_MAX_CELLS;
      if (idx < SPORT_MAX_CELLS) {
        if (count > 0) {
          _state.cellsCount = count;
        } else if (idx + 1 > _state.cellsCount) {
          _state.cellsCount = idx + 1;
        }
        _state.cellV[idx] = (float)((uval >> 8) & 0xFFFu) / 500.0f;
        if (idx + 1 < _state.cellsCount && idx + 1 < SPORT_MAX_CELLS) {
          _state.cellV[idx + 1] = (float)((uval >> 20) & 0xFFFu) / 500.0f;
        }
        float sum = 0.0f;
        for (uint8_t i = 0; i < _state.cellsCount; ++i) {
          sum += _state.cellV[i];
        }
        _state.cellsTotal = sum;
        _state.hasCells = true;
      }
      break;
    }
    case 0x0400u:  // Tmp1
      _state.tmp1 = sval;
      _state.hasTmp1 = true;
      break;
    case 0x0410u:  // Tmp2
      _state.tmp2 = sval;
      _state.hasTmp2 = true;
      break;
    case 0x0500u:  // RPM
      _state.rpm = uval;
      _state.hasRpm = true;
      break;
    case 0x0600u:  // Fuel
      _state.fuel = sval;
      _state.hasFuel = true;
      break;
    case 0x0800u: {  // GPS lat/lon
      bool isLon = (uval & 0x80000000UL) != 0;
      bool isNeg = (uval & 0x40000000UL) != 0;
      uint32_t raw = uval & 0x3FFFFFFFUL;
      double deg = (double)raw / 600000.0;
      if (isNeg) deg = -deg;
      if (isLon) {
        _state.gpsLon = deg;
        _state.hasGpsLon = true;
      } else {
        _state.gpsLat = deg;
        _state.hasGpsLat = true;
      }
      break;
    }
    case 0x0820u:  // GPS alt
      _state.gpsAlt = (float)sval / 100.0f;
      _state.hasGpsAlt = true;
      break;
    case 0x0830u:  // GSpd (knots * 1000)
      _state.gspdKnots = (float)uval / 1000.0f;
      _state.hasGspd = true;
      break;
    case 0x0840u:  // Hdg
      _state.hdg = (float)uval / 100.0f;
      _state.hasHdg = true;
      break;
    default:
      break;
  }
}

size_t sportFormatJson(char* out, size_t maxLen, bool uartInverted) {
  const TelemetryState& s = g_sport.state();
  uint32_t age = g_sport.lastFrameAgeMs();
  bool active = g_sport.isTelemetryActive();

  char cellsArr[128];
  size_t cp = 0;
  cellsArr[0] = '[';
  cp = 1;
  uint8_t nCells = s.hasCells ? s.cellsCount : 0;
  for (uint8_t i = 0; i < nCells && cp + 10 < sizeof(cellsArr); ++i) {
    if (i > 0) cellsArr[cp++] = ',';
    int n = snprintf(cellsArr + cp, sizeof(cellsArr) - cp, "%.2f", s.cellV[i]);
    if (n > 0) cp += (size_t)n;
  }
  if (cp + 2 <= sizeof(cellsArr)) {
    cellsArr[cp++] = ']';
    cellsArr[cp] = '\0';
  }

  int n = snprintf(
      out, maxLen,
      "{\"active\":%s,\"frames\":%lu,\"crcErr\":%lu,\"ageMs\":%lu,\"inv\":%s,"
      "\"rssi\":%u,\"a1\":%.1f,\"a2\":%.1f,\"rxbt\":%.1f,\"swr\":%u,"
      "\"vfas\":%.2f,\"curr\":%.1f,\"cellsTotal\":%.2f,\"cells\":%s,\"fuel\":%ld,"
      "\"alt\":%.2f,\"vspd\":%.2f,\"rpm\":%lu,\"tmp1\":%ld,\"tmp2\":%ld,"
      "\"lat\":%.6f,\"lon\":%.6f,\"gpsAlt\":%.2f,\"gspd\":%.2f,\"hdg\":%.1f,"
      "\"hasGps\":%s}",
      active ? "true" : "false",
      (unsigned long)s.frameCount,
      (unsigned long)s.crcErrors,
      (unsigned long)(s.frameCount > 0 ? age : 0),
      uartInverted ? "true" : "false",
      (unsigned)s.rssi, s.a1, s.a2, s.rxbt, (unsigned)s.swr,
      s.vfas, s.curr, s.cellsTotal, cellsArr, (long)s.fuel,
      s.alt, s.vspd, (unsigned long)s.rpm, (long)s.tmp1, (long)s.tmp2,
      s.gpsLat, s.gpsLon, s.gpsAlt, s.gspdKnots, s.hdg,
      (s.hasGpsLat && s.hasGpsLon) ? "true" : "false");

  if (n < 0) return 0;
  return (size_t)n < maxLen ? (size_t)n : (maxLen - 1);
}

size_t sportFormatBleText(char* out, size_t maxLen) {
  const TelemetryState& s = g_sport.state();
  if (!g_sport.isTelemetryActive()) {
    int n = snprintf(out, maxLen, "NO_TELEM frames=%lu crcErr=%lu\n",
                     (unsigned long)s.frameCount, (unsigned long)s.crcErrors);
    return (n > 0 && (size_t)n < maxLen) ? (size_t)n : 0;
  }

  int n = snprintf(
      out, maxLen,
      "RSSI=%u RxBt=%.1f VFAS=%.1f Curr=%.1f Alt=%.1f VSpd=%.1f Fuel=%ld Lat=%.6f Lon=%.6f GSpd=%.1f\n",
      (unsigned)s.rssi, s.rxbt, s.vfas, s.curr, s.alt, s.vspd,
      (long)s.fuel, s.gpsLat, s.gpsLon, s.gspdKnots);
  if (n < 0) return 0;
  return (size_t)n < maxLen ? (size_t)n : (maxLen - 1);
}
