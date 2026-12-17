#include <atomic>
#include "wifi_manager.h"
#include <Arduino.h>
#include "ping/ping_sock.h"
#include "lwip/inet.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "config.h"
#include "desktop_monitor.h"
#include "mqtt_manager.h"

namespace {
enum State { UNKNOWN_PC, ONLINE_PC, UNREACHABLE_PC };
State state = UNKNOWN_PC;

esp_ping_handle_t session=nullptr;
std::atomic<int> completed{0};
int outcome=0;
void success(esp_ping_handle_t,void*) { outcome=1; }
void timeout(esp_ping_handle_t,void*) { outcome=-1; }
void finished(esp_ping_handle_t,void*) {
  completed.store(outcome ? outcome : 2);
  outcome=0;
}
bool setupPing() {
  esp_ping_config_t p=ESP_PING_DEFAULT_CONFIG();
  if(!ipaddr_aton(cfg::desktop,&p.target_addr)) return false;
  p.count=1;
  p.timeout_ms=cfg::timeoutMs;
  esp_ping_callbacks_t cb={};
  cb.on_ping_success=success;
  cb.on_ping_timeout=timeout;
  cb.on_ping_end=finished;
  return esp_ping_new_session(&p,&cb,&session)==ESP_OK;
}
}
void serviceDesktop(bool link,bool cloud) {
  static uint32_t lastProbe=0, lastReport=0, generation=0;
  static bool busy=false, discard=false, immediate=true, pending=true, retry=false;
  static unsigned misses=0;
  uint32_t now=millis(), current=linkEpoch();
  if(!link || current!=generation) {
    generation=current;
    discard=busy;
    immediate=pending=true;
    retry=false;
    misses=0;
    state=UNKNOWN_PC;
    if(!link) return;
  }
  int result=completed.exchange(0);
  if(result) {
    busy=false;
    if(!discard && result!=2) {
      bool reply=result==1;
      State old=state;
      if (reply) {
        misses = 0;
        state = ONLINE_PC;
        Serial.println("[PING] PC Reply OK");
      } else {
        if (misses < cfg::failures) ++misses;
        if (misses >= cfg::failures) state = UNREACHABLE_PC;
        Serial.printf("[PING] Timeout (%u/%u)\n", misses, cfg::failures);
      }
      if (old != state) pending = true;
    }
  }
  if(!busy && (immediate || now-lastProbe>=cfg::pingMs)) {
    immediate=false;
    lastProbe=now;
    discard=false;
    busy=(session || setupPing()) && esp_ping_start(session)==ESP_OK;
    if(!busy) Serial.println("[PING] start failed");
  }
  if(!cloud || current!=linkEpoch()) { pending=true; return; }
  if(retry && now-lastReport<10000) return;
  if (!pending && now-lastReport < cfg::reportMs) return;
  pending = false;
  lastReport = now;
  const char *value = state == ONLINE_PC ? "online" :
                      state == UNREACHABLE_PC ? "unreachable" : "unknown";
  bool ok = reportDesktop(value);
  pending=retry=!ok;
  Serial.printf("[PC] %s | MQTT %s\n", value, ok ? "TX OK" : "TX Failed");
}
