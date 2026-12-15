#pragma once
#include <Arduino.h>
#include "LedManager.h"
#include "ConfigManager.h"

#ifdef ESP8266
#include <ArtnetWifi.h>
#else
#include <ArtnetWifi.h>
#endif

class ArtNetManager {
public:
  ArtNetManager(LedManager* l, ConfigManager* c);
  bool begin();
  void loop();
  bool isActive(); // true if recently received ArtNet
  String getStatusJson();

  LedManager* ledMgr;
  ConfigManager* cfgMgr;
private:
  ArtnetWifi artnet;
  unsigned long lastPacket = 0;
  bool active = false;
  String mode = "RGB"; // RGB, GRB etc
  int uni = 0;

  void onDmxFrame(uint16_t universe, uint16_t length, uint8_t sequence, uint8_t* data);
  static ArtNetManager* instance; // for static callback hack
  static void onDmxFrameStatic(uint16_t universe, uint16_t length, uint8_t sequence, uint8_t* data);
};
