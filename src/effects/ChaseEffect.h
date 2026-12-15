#pragma once
#include "Effect.h"
class ChaseEffect : public Effect {
public:
  String getName() override { return "chase"; }
  String getDisplayName() override { return "Theater Chase"; }
  String getParamSchemaJson() override {
    return R"([
      {"name":"color","label":"Color","type":"color","default":"#00FF00"},
      {"name":"bgcolor","label":"Background","type":"color","default":"#000000"},
      {"name":"speed","label":"Speed","type":"range","min":1,"max":100,"default":40},
      {"name":"size","label":"Size","type":"range","min":1,"max":10,"default":3},
      {"name":"spacing","label":"Spacing","type":"range","min":2,"max":15,"default":5},
      {"name":"brightness","label":"Brightness","type":"range","min":0,"max":255,"default":150}
    ])";
  }
  void render(CRGB* leds, int numLeds, uint32_t now, JsonObject params) override {
    String cStr = params["color"] | "#00FF00";
    String bgStr = params["bgcolor"] | "#000000";
    int speed = params["speed"] | 40;
    int size = params["size"] | 3;
    int spacing = params["spacing"] | 5;
    // Clamp to schema ranges: spacing==0 would be division/modulo-by-zero crash via API
    if(speed < 1) speed = 1;
    if(speed > 100) speed = 100;
    if(size < 1) size = 1;
    if(size > 10) size = 10;
    if(spacing < 2) spacing = 2;
    if(spacing > 15) spacing = 15;
    // Brightness applied centrally by EffectsManager.
    CRGB col = hexToCRGB(cStr); CRGB bg = hexToCRGB(bgStr);
    int offset = (now * speed / 50) % spacing;
    for(int i=0;i<numLeds;i++){
      int pos = (i + offset) % spacing;
      leds[i] = (pos < size) ? col : bg;
    }
  }
private:
  CRGB hexToCRGB(String s){
    if(s.length()==7 && s[0]=='#'){
      uint8_t r=strtol(s.substring(1,3).c_str(),nullptr,16);
      uint8_t g=strtol(s.substring(3,5).c_str(),nullptr,16);
      uint8_t b=strtol(s.substring(5,7).c_str(),nullptr,16);
      return CRGB(r,g,b);
    }
    return CRGB::Green;
  }
};
