#pragma once
#include <Arduino.h>
#include "ConfigManager.h"
#include "EffectsManager.h"
#include "LedManager.h"
#include "ArtNetManager.h"

#ifdef ESP8266
#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>
#else
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#endif

class WebManager {
public:
  WebManager(ConfigManager* cfg, EffectsManager* eff, LedManager* led, ArtNetManager* art);
  bool begin();
  void loop();

  ConfigManager* cfgMgr;
  EffectsManager* effMgr;
  LedManager* ledMgr;
  ArtNetManager* artMgr;

private:
  AsyncWebServer server;
  AsyncWebSocket ws;
  String wsBuffer; // reassembles fragmented WS text frames

  void setupRoutes();
  void handleWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len);
  static WebManager* instance;
  static void onWsEventStatic(AsyncWebSocket *s, AsyncWebSocketClient *c, AwsEventType t, void *a, uint8_t *d, size_t l){
    if(instance) instance->handleWsEvent(s,c,t,a,d,l);
  }
};
