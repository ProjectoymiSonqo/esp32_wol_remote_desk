#include <Arduino.h>
#include "AdafruitIO_WiFi.h"
#include "mqtt_manager.h"
#include "desktop_monitor.h"
#include "heartbeat.h"

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("ESP32-C3 WOL V2.6.0");
  beginCloud();
}

void loop() {
  bool cloud=serviceCloud();
  bool link=WiFi.status()==WL_CONNECTED;
  cloud=cloud && link;
  serviceCommands(cloud,link);
  serviceDesktop(link,cloud);
  if(cloud) serviceHeartbeat();
  else resetHeartbeat();
  delay(10);
}
