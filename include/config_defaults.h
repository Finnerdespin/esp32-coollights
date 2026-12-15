#pragma once

#ifndef MAX_LEDS
#ifdef ESP8266
#define MAX_LEDS 500
#else
#define MAX_LEDS 1000
#endif
#endif

#define DEFAULT_HOSTNAME "coollights"
#define DEFAULT_LED_PIN D2  // NodeMCU D2 = GPIO4 on ESP8266, GPIO2 on ESP32
#define DEFAULT_LED_COUNT 250
#define DEFAULT_BRIGHTNESS 128
#define DEFAULT_EFFECT "pride"
#define DEFAULT_WIFI_TIMEOUT 15 // seconds to try hardcoded WiFi before portal

// For ESP8266 NodeMCU mapping:
// D0=16, D1=5, D2=4, D3=0, D4=2, D5=14, D6=12, D7=13, D8=15
// User says D2, so GPIO4

#define ARTNET_DEFAULT_ENABLED false
#define ARTNET_DEFAULT_UNIVERSE 0
#define ARTNET_DEFAULT_NET 0
#define ARTNET_DEFAULT_SUBNET 0
#define ARTNET_DEFAULT_START_ADDRESS 0
#define ARTNET_DEFAULT_MODE "RGB"
#define ARTNET_DEFAULT_TIMEOUT 2500 // ms, return to effect if no ArtNet
