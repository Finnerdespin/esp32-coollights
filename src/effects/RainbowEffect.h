#pragma once
#include "Effect.h"
class RainbowEffect : public Effect {
public:
  String getName() override { return "rainbow"; }
  String getDisplayName() override { return "Rainbow"; }
  String getParamSchemaJson() override {
    return R"([
      {"name":"brightness","label":"Brightness","type":"range","min":0,"max":255,"default":128},
      {"name":"speed","label":"Speed","type":"range","min":1,"max":100,"default":20},
      {"name":"deltaHue","label":"Density","type":"range","min":1,"max":50,"default":7}
    ])";
  }
  void render(CRGB* leds, int numLeds, uint32_t now, JsonObject params) override {
    // Brightness applied centrally by EffectsManager.
    int speed = params["speed"] | 20;
    int delta = params["deltaHue"] | 7;
    if(speed < 1) speed = 1;
    if(speed > 100) speed = 100;
    if(delta < 1) delta = 1;
    if(delta > 50) delta = 50;
    uint8_t baseHue = (now * speed / 100) & 0xFF;
    for(int i=0;i<numLeds;i++){
      leds[i] = CHSV(baseHue + i*delta, 255, 255);
    }
  }
};
