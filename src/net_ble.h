#pragma once

#include <Arduino.h>
#include "config.h"

void netBleInit(const AppConfig& cfg);
void netBleLoop(bool uartInverted);
void netBleSendRaw(const uint8_t* data, size_t len);
bool netBleActive();
bool netBleConnected();
