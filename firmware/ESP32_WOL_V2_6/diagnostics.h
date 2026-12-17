#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Only used from the MQTT dispatch / Arduino loop thread.
class Diagnostics {
  bool seen=false, up=false, pending=false;
  uint32_t epoch=0, mqtt=0, wakes=0, born=0, last=0;
  uint64_t lastWake=0;
  unsigned attempts=0;
  char id[9]="manual";
public:
  void observe(bool ready,uint32_t generation) {
    if(ready && (!up || generation!=epoch)) {
      if(seen) ++mqtt;
      seen=true;
    }
    epoch=generation;
    up=ready;
  }
  void wol(uint64_t now) { ++wakes; lastWake=now; }
  void request(const char* cmd,uint32_t now) {
    if(!strcmp(cmd,"diag")) strcpy(id,"manual");
    else if(!strncmp(cmd,"diag:",5) && strlen(cmd)==13 &&
            strspn(cmd+5,"0123456789abcdefABCDEF")==8) strcpy(id,cmd+5);
    else return;
    pending=true;
    attempts=0;
    born=now;
  }
  bool due(bool connected,uint32_t now) {
    if(!pending) return false;
    if(now-born>=10000) { pending=false; return false; }
    if(!connected || (attempts && now-last<2000)) return false;
    last=now;
    ++attempts;
    return true;
  }
  void finish(bool ok) { if(ok || attempts>=3) pending=false; }
  bool format(char* out,size_t size,uint64_t seconds,int signal,const char* ap,
              int channel,uint32_t wifi,uint32_t heap,uint32_t low,int reason) const {
    if(!ap || strlen(ap)!=17) return false;
    int n=snprintf(out,size,
      "v=2.6.0|id=%s|u=%llu|r=%d|ap=%s|ch=%d|w=%lu|q=%lu|h=%lu|m=%lu|b=%d|n=%lu|a=%lld",
      id,(unsigned long long)seconds,signal,ap,channel,(unsigned long)wifi,
      (unsigned long)mqtt,(unsigned long)heap,(unsigned long)low,reason,
      (unsigned long)wakes,wakes?(long long)(seconds-lastWake):-1LL);
    return n>0 && (size_t)n<size;
  }
};
