#include <esp_timer.h>
#include <esp_system.h>
#include "diagnostics.h"
#include "mqtt_manager.h"
#include "wifi_manager.h"
#include "wol.h"
#include "secrets.h"

static SmartAdafruitIO io(IO_USERNAME, IO_KEY, WIFI_SSID, WIFI_PASS);
static auto *cmd = io.feed("desktop-cmd");
static auto *ack = io.feed("desktop-ack");
static auto *pc = io.feed("desktop-status");
static auto *hb = io.feed("esp32-status");
static bool pingPending = false, wakePending = false;

static Diagnostics diag;
static void receiveCommand(AdafruitIO_Data *data) {
  String value = data->toString();
  value.trim();
  Serial.printf("[MQTT RX] %s\n", value.c_str());
  if (value == "ping") pingPending = true;
  else if (value == "wake") wakePending = true;
  else diag.request(value.c_str(),millis());
}
void beginCloud() {
  installWiFiLog();
  cmd->onMessage(receiveCommand);
  io.connect();
}
bool serviceCloud() {
  io.run();
  bool ready=WiFi.status()==WL_CONNECTED && io.status()>=AIO_CONNECTED;
  diag.observe(ready,linkEpoch());
  return ready;
}
bool reportDesktop(const char *state) { return pc->save(String(state)); }
bool reportHeartbeat(char *payload) {
  return WiFi.status() == WL_CONNECTED && io.status() >= AIO_CONNECTED && hb->save(payload);
}
struct Ack {
  const char *value=nullptr;
  uint32_t born=0, last=0;
  unsigned tries=0;
  void set(const char* v) { value=v; born=millis(); tries=0; }
  void send(bool cloud) {
    if(!value) return;
    uint32_t now=millis();
    if(now-born>=8000) { value=nullptr; return; }
    if(!cloud || (tries && now-last<2000)) return;
    last=now;
    ++tries;
    bool ok=ack->save(String(value));
    Serial.printf("[ACK] %s #%u %s\n",value,tries,ok?"TX OK":"TX Failed");
    if(ok || tries>=3) value=nullptr;
  }
};
static Ack pong, wake;
void serviceCommands(bool cloud, bool link) {
  if(pingPending) { pingPending=false; pong.set("pong"); }
  if(wakePending) { wakePending=false; wake.value=nullptr; startWake(); }
  const char* result=tickWake(link);
  if(result) wake.set(result);
  pong.send(cloud);
  wake.send(cloud);
  uint64_t seconds=esp_timer_get_time()/1000000ULL;
  if(result && !strcmp(result,"wol_sent")) diag.wol(seconds);
  if(!diag.due(cloud,millis())) return;
  char buf[192];
  bool valid=diag.format(buf,sizeof(buf),seconds,WiFi.RSSI(),WiFi.BSSIDstr().c_str(),
      WiFi.channel(),reconnectCount(),ESP.getFreeHeap(),ESP.getMinFreeHeap(),esp_reset_reason());
  bool ok=valid && io.publishDiag(IO_USERNAME "/feeds/esp32-diagnostic",buf);
  Serial.printf("[DIAG] %s %u bytes\n",ok?"TX OK":"failed",valid?(unsigned)strlen(buf):0);
  diag.finish(ok);
}
