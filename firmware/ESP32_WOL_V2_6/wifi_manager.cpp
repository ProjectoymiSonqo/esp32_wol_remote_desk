#include <atomic>
#include "wifi_manager.h"
#include "config.h"

static std::atomic<uint32_t> epoch{0}, reconnects{0};
static bool up=false, seen=false;
uint32_t linkEpoch(){ return epoch.load(); }
uint32_t reconnectCount(){ return reconnects.load(); }
static void logEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED || event==ARDUINO_EVENT_WIFI_STA_LOST_IP) {
    up=false;
    ++epoch;
  }
  if (event==ARDUINO_EVENT_WIFI_STA_GOT_IP && !up) {
    if (seen) ++reconnects;
    seen=up=true;
    Serial.printf("[WiFi] reconnects=%lu\n",(unsigned long)reconnectCount());
  }
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_START: Serial.println("[WiFi] STA Started"); break;
    case ARDUINO_EVENT_WIFI_STA_CONNECTED: Serial.println("[WiFi] AP Connected"); break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.printf("[WiFi] IP %s BSSID %s CH:%d RSSI:%d dBm\n",
        WiFi.localIP().toString().c_str(), WiFi.BSSIDstr().c_str(),
        (int)WiFi.channel(), (int)WiFi.RSSI());
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.printf("[WiFi] Disconnected reason=%u\n",
                    (unsigned)info.wifi_sta_disconnected.reason);
      break;
    case ARDUINO_EVENT_WIFI_STA_LOST_IP: Serial.println("[WiFi] Lost IP"); break;
    default: break;
  }
}
void installWiFiLog() { WiFi.onEvent(logEvent); }

void SmartAdafruitIO::_connect() {
  _client->setCACert(_aio_root_ca);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(false);
  _disconnect();
  _status = AIO_NET_DISCONNECTED;
  int count = WiFi.scanNetworks();
  int best = -1, strongest = cfg::minRSSI;
  if (count < 0) Serial.printf("[WiFi] Scan error %d\n", count);
  for (int i = 0; i < count; ++i) {
    if (WiFi.SSID(i) != _ssid) continue;
    int r = WiFi.RSSI(i);
    Serial.printf("[AP] %s CH:%d %d dBm %s\n", WiFi.BSSIDstr(i).c_str(),
                  (int)WiFi.channel(i), r, r > cfg::minRSSI ? "PASS" : "REJECT");
    if (r > strongest) {
      best = i;
      strongest = r;
    }
  }
  if (best < 0) {
    Serial.println("[WiFi] No suitable AP");
    WiFi.scanDelete();
    return;
  }
  // Copy before releasing the scan list.
  uint8_t bssid[6];
  memcpy(bssid, WiFi.BSSID(best), sizeof(bssid));
  int channel = WiFi.channel(best);
  Serial.printf("[WiFi] Selected %s CH:%d %d dBm\n",
                WiFi.BSSIDstr(best).c_str(), channel, strongest);
  WiFi.scanDelete();
  WiFi.begin(_ssid, _pass, channel, bssid);
}
