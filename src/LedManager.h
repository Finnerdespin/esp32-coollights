#pragma once
#include <FastLED.h>
#include "config_defaults.h"

class LedManager {
public:
  CRGB* leds = nullptr; // always MAX_LEDS allocated
  int numLeds = 0; // effective count (1-MAX_LEDS)
  int maxLeds = MAX_LEDS;
  int pin = D2;
  int brightness = 128;

  bool begin(int pin, int count, int brightness);
  void setCount(int newCount);
  void setBrightness(int b);
  void clear();
  void show();
  void setPixel(int i, CRGB c);
  ~LedManager();
};
