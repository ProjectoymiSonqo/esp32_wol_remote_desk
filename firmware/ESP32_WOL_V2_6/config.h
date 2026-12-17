#pragma once
#include <stdint.h>
#include "secrets.h"
namespace cfg {
constexpr int minRSSI = -65;
constexpr uint32_t reportMs = 60000;
constexpr char desktop[] = TARGET_IP;
constexpr uint8_t mac[] = {TARGET_MAC};
constexpr uint8_t broadcast[] = {LAN_BROADCAST};
constexpr uint16_t port = 9;
constexpr uint32_t pingMs = 15000;
constexpr uint32_t timeoutMs = 1000;
constexpr unsigned failures = 3;
}
