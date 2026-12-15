#pragma once
#include "Effect.h"
class TwinkleEffect : public Effect {
public:
  String getName() override { return "twinkle"; }
  String getDisplayName() override { return "Twinkle"; }
  String getParamSchemaJson() override {
    return R"([
      {"name":"color","label":"Base Color","type":"color","default":"#0000FF"},
      {"name":"density","label":"Density","type":"range","min":1,"max":100,"default":30},
      {"name":"brightness","label":"Brightness","type":"range","min":0,"max":255,"default":120}
    ])";
  }
  void render(CRGB* leds, int numLeds, uint32_t now, JsonObject params) override {
    String colStr = params["color"] | "#0000FF";
    int density = params["density"] | 30;
    if(density < 1) density = 1;
    if(density > 100) density = 100;
    // Brightness applied centrally by EffectsManager.
    CRGB base = hexToCRGB(colStr);
    // fade a bit
    for(int i=0;i<numLeds;i++) leds[i].nscale8(200);
    // twinkle spawn
    if(random8(100) < density){
      int idx = random16(numLeds);
      leds[idx] = CRGB::White;
    }
    // if existing not black, blend with base
    for(int i=0;i<numLeds;i++){
      if(leds[i]==CRGB::Black) leds[i]=base;
      // else keep white sparkle fading handled above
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
    return CRGB::Blue;
  }
};
