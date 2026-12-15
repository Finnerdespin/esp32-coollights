#include "EffectsManager.h"
#include "effects/SolidEffect.h"
#include "effects/OffEffect.h"
#include "effects/PrideEffect.h"
#include "effects/RainbowEffect.h"
#include "effects/ChaseEffect.h"
#include "effects/TwinkleEffect.h"

EffectsManager::EffectsManager(){
  // register built-in effects
  registry.push_back(new SolidEffect());
  registry.push_back(new PrideEffect());
  registry.push_back(new RainbowEffect());
  registry.push_back(new ChaseEffect());
  registry.push_back(new TwinkleEffect());
  registry.push_back(new OffEffect());
}

EffectsManager::~EffectsManager(){
  for(auto e: registry) delete e;
}

bool EffectsManager::begin(LedManager* ledMgr){
  leds = ledMgr;
  currentParams["brightness"] = 128;
  currentParams["color"] = "#FF0000";
  // default to pride
  setEffect("pride", currentParams.as<JsonObject>());
  return true;
}

Effect* EffectsManager::findByName(String name){
  for(auto e: registry){
    if(e->getName() == name) return e;
  }
  return nullptr;
}

bool EffectsManager::setEffect(String name, JsonObject params){
  Effect* eff = findByName(name);
  if(!eff){
    Serial.printf("[Effects] Unknown effect %s\n", name.c_str());
    return false;
  }
  current = eff;
  // Snapshot-copy FIRST: caller may pass currentParams itself (begin() does),
  // and clear() below would free the pool `params` points into (use-after-free).
  JsonDocument snapshot;
  snapshot.set(params);
  currentParams.clear();
  for(JsonPair kv : snapshot.as<JsonObject>()){
    currentParams[kv.key()] = kv.value();
  }
  // Brightness default comes from LedManager (config), not a hardcoded 128,
  // so per-effect schema defaults / saved config are not silently overridden.
  if(currentParams["brightness"].isNull()){
    currentParams["brightness"] = leds ? leds->brightness : 128;
  }
  Serial.printf("[Effects] Set to %s\n", name.c_str());
  current->init(leds->leds, leds->numLeds, currentParams.as<JsonObject>());
  return true;
}

bool EffectsManager::setEffectFromJson(String name, JsonDocument& doc){
  JsonObject obj = doc.as<JsonObject>();
  if(obj.isNull()){
    // doc might be params themselves
    JsonDocument tmp;
    tmp.set(doc);
    return setEffect(name, tmp.as<JsonObject>());
  }
  return setEffect(name, obj);
}

void EffectsManager::update(){
  if(!leds || !leds->leds || !current) return;
  uint32_t now = millis();
  // throttle to ~60fps max, but allow effect to decide
  if(now - lastRender < 16) return; // ~60fps
  lastRender = now;
  // Single brightness source of truth: current effect param, applied here
  // (effects no longer call FastLED.setBrightness themselves).
  int bri = currentParams["brightness"] | leds->brightness;
  leds->setBrightness(bri);
  current->render(leds->leds, leds->numLeds, now, currentParams.as<JsonObject>());
  leds->show();
}

void EffectsManager::setParamBrightness(int b){
  if(b < 0) b = 0;
  if(b > 255) b = 255;
  currentParams["brightness"] = b;
  if(leds) leds->setBrightness(b);
}

String EffectsManager::getCurrentName(){
  if(current) return current->getName();
  return "none";
}

JsonDocument EffectsManager::getCurrentParams(){
  return currentParams;
}

String EffectsManager::getEffectsListJson(){
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for(auto e: registry){
    JsonObject o = arr.add<JsonObject>();
    o["name"] = e->getName();
    o["displayName"] = e->getDisplayName();
    // schema is json string, parse
    String schemaStr = e->getParamSchemaJson();
    JsonDocument schemaDoc;
    DeserializationError err = deserializeJson(schemaDoc, schemaStr);
    if(!err) o["params"] = schemaDoc.as<JsonArray>();
    else o["params"] = JsonArray();
  }
  String out;
  serializeJson(doc, out);
  return out;
}

String EffectsManager::getCurrentEffectJson(){
  JsonDocument doc;
  doc["name"] = getCurrentName();
  doc["params"] = currentParams;
  String out;
  serializeJson(doc, out);
  return out;
}
