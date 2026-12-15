#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "Effect.h"
#include "LedManager.h"

class EffectsManager {
public:
  EffectsManager();
  ~EffectsManager();

  bool begin(LedManager* ledMgr);
  void update(); // call in loop
  bool setEffect(String name, JsonObject params);
  bool setEffectFromJson(String name, JsonDocument& paramsDoc);
  String getCurrentName();
  JsonDocument getCurrentParams();
  String getEffectsListJson(); // [{name,displayName,schema}...]
  String getCurrentEffectJson();
  void setParamBrightness(int b); // single brightness source: current effect param

  LedManager* leds = nullptr;
private:
  Effect* current = nullptr;
  std::vector<Effect*> registry;
  JsonDocument currentParams;
  uint32_t lastRender = 0;
  Effect* findByName(String name);
};
