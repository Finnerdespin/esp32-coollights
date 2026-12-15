#pragma once
#include "Effect.h"
// Accurate port of https://gist.github.com/kriegsman/964de772d64c502760e5
// Pride2015 by Mark Kriegsman - animated ever-changing rainbows

class PrideEffect : public Effect {
public:
  String getName() override { return "pride"; }
  String getDisplayName() override { return "Pride"; }
  String getParamSchemaJson() override {
    return R"([
      {"name":"brightness","label":"Brightness","type":"range","min":0,"max":255,"default":180},
      {"name":"speed","label":"Speed","type":"range","min":1,"max":100,"default":30}
    ])";
  }

  void init(CRGB* leds, int numLeds, JsonObject params) override {
    sPseudotime = 0;
    sLastMillis = 0;
    sHue16 = 0;
  }

  void render(CRGB* leds, int numLeds, uint32_t now, JsonObject params) override {
    // Brightness is applied centrally by EffectsManager (single source of truth).
    int speed = params["speed"] | 30; // schema 1-100, clamped below (API/Telnet bypass UI)
    if(speed < 1) speed = 1;
    if(speed > 100) speed = 100;

    // Use speed to scale delta time
    uint8_t sat8 = beatsin88(87, 220, 250);
    uint8_t brightdepth = beatsin88(341, 96, 224);
    uint16_t brightnessthetainc16 = beatsin88(203, (25 * 256), (40 * 256));
    uint8_t msmultiplier = beatsin88(147, 23, 60);

    // Scale multiplier by speed param with integer math (30 = original speed).
    // Clamped to [1,255] - no out-of-range float->unsigned conversion.
    int scaled = (int)msmultiplier * speed / 30;
    if(scaled < 1) scaled = 1;
    if(scaled > 255) scaled = 255;
    msmultiplier = (uint8_t)scaled;

    uint16_t hue16 = sHue16;
    uint16_t hueinc16 = beatsin88(113, 1, 3000);

    uint16_t ms = now & 0xFFFF;
    uint16_t deltams = ms - sLastMillis;
    sLastMillis = ms;
    sPseudotime += deltams * msmultiplier;
    sHue16 += deltams * beatsin88(400, 5, 9);
    uint16_t brightnesstheta16 = sPseudotime;

    for(uint16_t i = 0; i < (uint16_t)numLeds; i++) {
      hue16 += hueinc16;
      uint8_t hue8 = hue16 / 256;

      brightnesstheta16 += brightnessthetainc16;
      uint16_t b16 = sin16(brightnesstheta16) + 32768;
      uint16_t bri16 = (uint32_t)((uint32_t)b16 * (uint32_t)b16) / 65536;
      uint8_t bri8 = (uint32_t)(((uint32_t)bri16) * brightdepth) / 65536;
      bri8 += (255 - brightdepth);

      CRGB newcolor = CHSV(hue8, sat8, bri8);

      uint16_t pixelnumber = i;
      pixelnumber = (numLeds - 1) - pixelnumber;

      nblend(leds[pixelnumber], newcolor, 64);
    }
  }

private:
  uint16_t sPseudotime = 0;
  uint16_t sLastMillis = 0;
  uint16_t sHue16 = 0;
};
