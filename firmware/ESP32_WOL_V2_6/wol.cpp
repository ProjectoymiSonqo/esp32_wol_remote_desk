#include <Arduino.h>
#include <WiFiUdp.h>
#include "wol.h"
#include "config.h"

static WiFiUDP udp;
static unsigned remaining=0, sent=0;
static uint32_t previous=0;

void startWake() {
  if (remaining) return;
  remaining=3;
  sent=0;
}

const char* tickWake(bool connected) {
  if (!remaining) return nullptr;
  if (!connected) {
    remaining=0;
    udp.stop();
  } else {
    if (remaining<3 && millis()-previous<500) return nullptr;
    previous=millis();
    IPAddress dest(cfg::broadcast[0],cfg::broadcast[1],cfg::broadcast[2],cfg::broadcast[3]);
    uint8_t packet[102];
    memset(packet,0xff,6);
    for(int i=0;i<16;++i) memcpy(packet+6+i*6,cfg::mac,6);
    bool ok=udp.beginPacket(dest,cfg::port)
         && udp.write(packet,sizeof(packet))==sizeof(packet)
         && udp.endPacket();
    udp.stop();
    if(ok) ++sent;
    Serial.printf("[WOL] %u/3 %s\n",4-remaining,ok?"OK":"Failed");
    --remaining;
  }
  if(remaining) return nullptr;
  return sent ? "wol_sent" : "wol_failed";
}
