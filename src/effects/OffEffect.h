#pragma once
#include "Effect.h"
class OffEffect : public Effect {
public:
  String getName() override { return "off"; }
  String getDisplayName() override { return "Off"; }
  String getParamSchemaJson() override { return "[]"; }
  void render(CRGB* leds, int numLeds, uint32_t now, JsonObject params) override {
    for(int i=0;i<numLeds;i++) leds[i]=CRGB::Black;
  }
};
