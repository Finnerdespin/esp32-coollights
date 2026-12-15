#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "config_defaults.h"

struct ArtNetConfig {
  bool enabled = ARTNET_DEFAULT_ENABLED;
  int universe = ARTNET_DEFAULT_UNIVERSE;
  int net = ARTNET_DEFAULT_NET;
  int subnet = ARTNET_DEFAULT_SUBNET;
  int startAddress = ARTNET_DEFAULT_START_ADDRESS;
  String mode = ARTNET_DEFAULT_MODE; // RGB, GRB etc
  int timeoutMs = ARTNET_DEFAULT_TIMEOUT;
};

struct DeviceConfig {
  String hostname = DEFAULT_HOSTNAME;
  int ledPin = DEFAULT_LED_PIN;
  int ledCount = DEFAULT_LED_COUNT;
  int brightness = DEFAULT_BRIGHTNESS;
  String effect = DEFAULT_EFFECT;
  JsonDocument effectParams; // generic params for current effect
  ArtNetConfig artnet;

  // WiFi
  String wifiSSID = "";
  String wifiPass = "";
};

class ConfigManager {
public:
  DeviceConfig config;

  bool begin();
  bool load();
  bool save();
  bool saveArtNet();
  bool saveEffect(String name, JsonObject params);
  void resetToDefaults();

  String getConfigJson();
  String getArtNetJson();
  
private:
  const char* CONFIG_PATH = "/config.json";
};
