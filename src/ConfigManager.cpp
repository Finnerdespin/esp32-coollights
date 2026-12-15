#include "ConfigManager.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

bool ConfigManager::begin() {
  if(!LittleFS.begin()){
    Serial.println("[Config] LittleFS mount failed, formatting...");
    LittleFS.format();
    LittleFS.begin();
  }
  // try load, if not exist save defaults
  if(!load()){
    Serial.println("[Config] No config, saving defaults");
    config.effectParams.clear();
    config.effectParams["brightness"] = DEFAULT_BRIGHTNESS;
    save();
  }
  return true;
}

bool ConfigManager::load() {
  if(!LittleFS.exists(CONFIG_PATH)) return false;
  File f = LittleFS.open(CONFIG_PATH, "r");
  if(!f) return false;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if(err){
    Serial.printf("[Config] JSON error: %s\n", err.c_str());
    return false;
  }
  config.hostname = doc["hostname"] | DEFAULT_HOSTNAME;
  config.ledPin = doc["ledPin"] | DEFAULT_LED_PIN;
  config.ledCount = doc["ledCount"] | DEFAULT_LED_COUNT;
  config.brightness = doc["brightness"] | DEFAULT_BRIGHTNESS;
  config.effect = doc["effect"] | DEFAULT_EFFECT;
  if(doc["effectParams"].is<JsonObject>()){
    config.effectParams.clear();
    config.effectParams.set(doc["effectParams"]);
  }
  // artnet
  if(doc["artnet"].is<JsonObject>()){
    JsonObject a = doc["artnet"];
    config.artnet.enabled = a["enabled"] | ARTNET_DEFAULT_ENABLED;
    config.artnet.universe = a["universe"] | ARTNET_DEFAULT_UNIVERSE;
    config.artnet.net = a["net"] | ARTNET_DEFAULT_NET;
    config.artnet.subnet = a["subnet"] | ARTNET_DEFAULT_SUBNET;
    config.artnet.startAddress = a["startAddress"] | ARTNET_DEFAULT_START_ADDRESS;
    config.artnet.mode = a["mode"] | ARTNET_DEFAULT_MODE;
    config.artnet.timeoutMs = a["timeoutMs"] | ARTNET_DEFAULT_TIMEOUT;
  }
  config.wifiSSID = doc["wifiSSID"] | "";
  config.wifiPass = doc["wifiPass"] | "";

  // sanitize
  config.hostname.toLowerCase();
  config.hostname.replace(" ", "-");
  if(config.hostname.length()==0) config.hostname = DEFAULT_HOSTNAME;
  if(config.ledCount < 1) config.ledCount = 1;
  if(config.ledCount > MAX_LEDS) config.ledCount = MAX_LEDS;

  Serial.printf("[Config] Loaded: host=%s leds=%d effect=%s artnet=%d uni=%d\n",
    config.hostname.c_str(), config.ledCount, config.effect.c_str(), config.artnet.enabled, config.artnet.universe);
  return true;
}

bool ConfigManager::save() {
  JsonDocument doc;
  doc["hostname"] = config.hostname;
  doc["ledPin"] = config.ledPin;
  doc["ledCount"] = config.ledCount;
  doc["brightness"] = config.brightness;
  doc["effect"] = config.effect;
  doc["effectParams"] = config.effectParams;
  JsonObject art = doc["artnet"].to<JsonObject>();
  art["enabled"] = config.artnet.enabled;
  art["universe"] = config.artnet.universe;
  art["net"] = config.artnet.net;
  art["subnet"] = config.artnet.subnet;
  art["startAddress"] = config.artnet.startAddress;
  art["mode"] = config.artnet.mode;
  art["timeoutMs"] = config.artnet.timeoutMs;
  doc["wifiSSID"] = config.wifiSSID;
  doc["wifiPass"] = config.wifiPass;

  File f = LittleFS.open(CONFIG_PATH, "w");
  if(!f){
    Serial.println("[Config] Failed to open for write");
    return false;
  }
  serializeJson(doc, f);
  f.close();
  Serial.println("[Config] Saved");
  return true;
}

bool ConfigManager::saveArtNet() {
  return save();
}

bool ConfigManager::saveEffect(String name, JsonObject params) {
  config.effect = name;
  config.effectParams.clear();
  for(JsonPair kv : params){
    config.effectParams[kv.key()] = kv.value();
  }
  config.brightness = params["brightness"] | config.brightness;
  return save();
}

void ConfigManager::resetToDefaults() {
  config = DeviceConfig();
  config.effectParams["brightness"] = DEFAULT_BRIGHTNESS;
  save();
}

String ConfigManager::getConfigJson() {
  JsonDocument doc;
  doc["hostname"] = config.hostname;
  doc["ledPin"] = config.ledPin;
  doc["ledCount"] = config.ledCount;
  doc["brightness"] = config.brightness;
  doc["effect"] = config.effect;
  doc["effectParams"] = config.effectParams;
  doc["wifiSSID"] = config.wifiSSID;
  String out;
  serializeJson(doc, out);
  return out;
}

String ConfigManager::getArtNetJson() {
  JsonDocument doc;
  doc["enabled"] = config.artnet.enabled;
  doc["universe"] = config.artnet.universe;
  doc["net"] = config.artnet.net;
  doc["subnet"] = config.artnet.subnet;
  doc["startAddress"] = config.artnet.startAddress;
  doc["mode"] = config.artnet.mode;
  doc["timeoutMs"] = config.artnet.timeoutMs;
  String out;
  serializeJson(doc, out);
  return out;
}
