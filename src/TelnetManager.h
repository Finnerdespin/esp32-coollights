#pragma once
#include <Arduino.h>
#include "ConfigManager.h"
#include "EffectsManager.h"
#include "LedManager.h"
#include "ArtNetManager.h"
#include <ESPTelnet.h>

class TelnetManager {
public:
  TelnetManager(ConfigManager* cfg, EffectsManager* eff, LedManager* led, ArtNetManager* art);
  bool begin();
  void loop();

  ConfigManager* cfgMgr;
  EffectsManager* effMgr;
  LedManager* ledMgr;
  ArtNetManager* artMgr;

private:
  ESPTelnet telnet;
  void onTelnetConnect(String ip);
  void onTelnetDisconnect(String ip);
  void onTelnetInput(String str);
  void printHelp();
  void executeCommand(String cmd);

  // wrappers for static callbacks
  static TelnetManager* instance;
  static void onConnectStatic(String ip){ if(instance) instance->onTelnetConnect(ip); }
  static void onDisconnectStatic(String ip){ if(instance) instance->onTelnetDisconnect(ip); }
  static void onInputStatic(String str){ if(instance) instance->onTelnetInput(str); }
};
