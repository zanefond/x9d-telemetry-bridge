#pragma once

#include <Arduino.h>
#include "config.h"

void netWifiInit(const AppConfig& cfg);
void netWifiLoop(bool uartInverted);
void netWifiSendRaw(const uint8_t* data, size_t len);
bool netWifiActive();
String netWifiIp();
uint8_t netWifiTcpClientCount();
