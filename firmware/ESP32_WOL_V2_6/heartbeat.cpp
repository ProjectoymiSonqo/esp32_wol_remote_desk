#include <Arduino.h>
#include "wifi_manager.h"
#include <esp_timer.h>
#include "config.h"
#include "heartbeat.h"
#include "mqtt_manager.h"

static uint32_t last = 0;
static bool reported=false, failed=false;
void resetHeartbeat() { reported = false; }

void serviceHeartbeat() {
  uint32_t now = millis();
  if ((failed && now-last<10000) || (reported && now-last<cfg::reportMs)) return;
  last = now;
  failed=true;
  char buf[45];
  int n = snprintf(buf, sizeof(buf), "r=%d|u=%llu|h=%lu|m=%lu",
    (int)WiFi.RSSI(), (unsigned long long)(esp_timer_get_time()/1000000ULL),
    (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap());
  if (n < 0 || n >= (int)sizeof(buf)) {
    Serial.println("Heartbeat length error");
    return;
  }
  Serial.printf("[HB] %d bytes %s IP %s\n", n, buf, WiFi.localIP().toString().c_str());
  Serial.printf("[WiFi] reconnects=%lu\n",(unsigned long)reconnectCount());
  reported=reportHeartbeat(buf);
  failed=!reported;
  Serial.println(reported ? "Heartbeat TX OK" : "Heartbeat TX Failed");
}
