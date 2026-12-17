#pragma once
#include "AdafruitIO_WiFi.h"
class SmartAdafruitIO : public AdafruitIO_WiFi {
public:
  using AdafruitIO_WiFi::AdafruitIO_WiFi;
  bool publishDiag(const char* topic, const char* payload) {
    return _mqtt && _mqtt->publish(topic, payload);
  }
protected:
  void _connect() override;
};
void installWiFiLog();

uint32_t linkEpoch();
uint32_t reconnectCount();
