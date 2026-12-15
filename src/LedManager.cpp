#include "LedManager.h"

LedManager::~LedManager(){
  if(leds) delete[] leds;
}

bool LedManager::begin(int p, int count, int b){
  pin = D2; // fixed compile-time pin (p kept for API compat, actual hardware pin is D2)
  (void)p;
  if(count < 1) count = 1;
  if(count > MAX_LEDS) count = MAX_LEDS;
  numLeds = count;
  if(b < 0) b = 0;
  if(b > 255) b = 255;
  brightness = b;
  maxLeds = MAX_LEDS;
  if(leds) delete[] leds;
  leds = new CRGB[maxLeds];
  // init all black
  for(int i=0;i<maxLeds;i++) leds[i]=CRGB::Black;

  // FastLED setup - D2 fixed compile-time pin for ESP8266 speed
  // On ESP8266 D2 == GPIO4, on ESP32 D2 == GPIO2, but template requires compile-time
  // We use D2 constant which maps correctly per board header
  // If user wants other pin at runtime, we would need if-else templated versions, but we keep D2 fixed as per your hardware
  FastLED.addLeds<WS2812B, D2, GRB>(leds, maxLeds);
  FastLED.setBrightness(brightness);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 4000);
  FastLED.clear(true);
  Serial.printf("[LED] Init pin D2 (%d) effective %d max %d brightness %d\n", pin, numLeds, maxLeds, brightness);
  return true;
}

void LedManager::setCount(int newCount){
  if(newCount < 1) newCount = 1;
  if(newCount > MAX_LEDS) newCount = MAX_LEDS;
  if(newCount == numLeds) return;
  Serial.printf("[LED] Effective count %d -> %d (physical %d stays)\n", numLeds, newCount, maxLeds);
  // clear old tail or new head if expanding
  if(newCount < numLeds){
    for(int i=newCount;i<numLeds;i++) leds[i]=CRGB::Black;
  }
  numLeds = newCount;
  // No need to re-add FastLED controller, we keep max allocation
  // Effects will only render up to numLeds, rest stays black
}

void LedManager::setBrightness(int b){
  if(b < 0) b = 0;
  if(b > 255) b = 255;
  brightness = b;
  FastLED.setBrightness((uint8_t)b);
}

void LedManager::clear(){
  if(!leds) return;
  for(int i=0;i<numLeds;i++) leds[i]=CRGB::Black;
}

void LedManager::show(){
  FastLED.show();
}

void LedManager::setPixel(int i, CRGB c){
  if(i<0 || i>=numLeds) return;
  leds[i]=c;
}
