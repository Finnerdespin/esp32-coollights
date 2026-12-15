#pragma once
#include "Effect.h"

class SolidEffect : public Effect {
public:
  String getName() override { return "solid"; }
  String getDisplayName() override { return "Static Color"; }
  String getParamSchemaJson() override {
    return R"([
      {"name":"color","label":"Color","type":"color","default":"#FF0000"},
      {"name":"brightness","label":"Brightness","type":"range","min":0,"max":255,"default":128}
    ])";
  }
  void render(CRGB* leds, int numLeds, uint32_t now, JsonObject params) override {
    String colStr = params["color"] | "#FF0000";
    uint8_t r=255,g=0,b=0;
    if(colStr.length()==7 && colStr[0]=='#'){
      r = strtol(colStr.substring(1,3).c_str(), nullptr, 16);
      g = strtol(colStr.substring(3,5).c_str(), nullptr, 16);
      b = strtol(colStr.substring(5,7).c_str(), nullptr, 16);
    }
    // Brightness applied centrally by EffectsManager.
    for(int i=0;i<numLeds;i++) leds[i] = CRGB(r,g,b);
  }
};
