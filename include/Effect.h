#pragma once
#include <Arduino.h>
#include <FastLED.h>
#include <ArduinoJson.h>
#include <vector>

struct EffectParamDef {
  String name;
  String label;
  String type; // "color", "range", "select", "bool"
  float min = 0;
  float max = 255;
  float def = 0;
  String defStr;
  std::vector<String> options;
};

class Effect {
public:
  virtual ~Effect() {}
  virtual String getName() = 0; // internal id, e.g. "pride"
  virtual String getDisplayName() { return getName(); }
  virtual String getParamSchemaJson() { return "[]"; } // JSON array of param defs

  // Called when effect becomes active
  virtual void init(CRGB* leds, int numLeds, JsonObject params) {}

  // Called each frame, should be non-blocking, fast
  // now = millis()
  virtual void render(CRGB* leds, int numLeds, uint32_t now, JsonObject params) = 0;
};
