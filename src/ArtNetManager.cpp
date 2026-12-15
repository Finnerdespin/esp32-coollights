#include "ArtNetManager.h"
#include <FastLED.h>

ArtNetManager* ArtNetManager::instance = nullptr;

ArtNetManager::ArtNetManager(LedManager* l, ConfigManager* c): ledMgr(l), cfgMgr(c){
  instance = this;
}

bool ArtNetManager::begin(){
  artnet.begin();
  // callback
  artnet.setArtDmxCallback(onDmxFrameStatic);
  Serial.printf("[ArtNet] Started, enabled=%d uni=%d mode=%s\n", cfgMgr->config.artnet.enabled, cfgMgr->config.artnet.universe, cfgMgr->config.artnet.mode.c_str());
  return true;
}

void ArtNetManager::loop(){
  if(!cfgMgr->config.artnet.enabled) {
    active = false;
    return;
  }
  artnet.read();

  // timeout handling
  if(active && millis() - lastPacket > (unsigned long)cfgMgr->config.artnet.timeoutMs){
    active = false;
    Serial.println("[ArtNet] Timeout, returning to effect");
  }
}

bool ArtNetManager::isActive(){
  if(!cfgMgr->config.artnet.enabled) return false;
  return active;
}

String ArtNetManager::getStatusJson(){
  JsonDocument doc;
  doc["active"] = active;
  doc["lastMs"] = active ? (millis() - lastPacket) : -1;
  doc["enabled"] = cfgMgr->config.artnet.enabled;
  doc["universe"] = cfgMgr->config.artnet.universe;
  String out;
  serializeJson(doc, out);
  return out;
}

void ArtNetManager::onDmxFrameStatic(uint16_t universe, uint16_t length, uint8_t sequence, uint8_t* data){
  if(instance) instance->onDmxFrame(universe, length, sequence, data);
}

void ArtNetManager::onDmxFrame(uint16_t universe, uint16_t length, uint8_t sequence, uint8_t* data){
  if(!cfgMgr->config.artnet.enabled) return;
  // Clamp claimed length: header length is attacker-controlled and the
  // library buffer holds at most 512 DMX channels (OOB read otherwise).
  int len = (int)length;
  if(len > 512) len = 512;
  if(len < 0) len = 0;
  // Multi-universe: configured Net/Subnet/Universe is the FIRST universe.
  // Library passes the full 16-bit field: (Net<<8)|(Subnet<<4)|Universe.
  // 250 RGB LEDs = 750 channels = universe N (170 px) + N+1 (80 px), etc.
  int startUniverse = ((cfgMgr->config.artnet.net & 127) << 8)
                    | ((cfgMgr->config.artnet.subnet & 15) << 4)
                    | (cfgMgr->config.artnet.universe & 15);
  int uniOffset = (int)universe - startUniverse;
  if(uniOffset < 0) return;
  lastPacket = millis();
  if(!active){
    Serial.printf("[ArtNet] Received uni %d len %d\n", universe, length);
  }
  active = true;

  // Apply DMX to LEDs
  if(!ledMgr || !ledMgr->leds) return;
  String mode = cfgMgr->config.artnet.mode;
  mode.toUpperCase();
  int startAddr = cfgMgr->config.artnet.startAddress; // 0-indexed, first universe only
  if(startAddr < 0) startAddr = 0;
  if(startAddr > 511) startAddr = 511;
  const int pxPerFullUniverse = 170; // floor(512/3)
  int firstCapacity = (512 - startAddr) / 3;
  int basePixel;
  int offset; // channel offset within this packet
  if(uniOffset == 0){
    basePixel = 0;
    offset = startAddr;
  } else {
    basePixel = firstCapacity + (uniOffset - 1) * pxPerFullUniverse;
    offset = 0;
  }
  if(basePixel >= ledMgr->numLeds) return; // extra universe beyond strip
  for(int i=basePixel;i<ledMgr->numLeds;i++){
    int idx = offset + (i - basePixel) * 3;
    if(idx+2 >= len) break;
    uint8_t r,g,b;
    if(mode=="GRB"){
      g=data[idx]; r=data[idx+1]; b=data[idx+2];
    } else if(mode=="BRG"){
      b=data[idx]; r=data[idx+1]; g=data[idx+2];
    } else if(mode=="BGR"){
      b=data[idx]; g=data[idx+1]; r=data[idx+2];
    } else if(mode=="RBG"){
      r=data[idx]; b=data[idx+1]; g=data[idx+2];
    } else if(mode=="GBR"){
      g=data[idx]; b=data[idx+1]; r=data[idx+2];
    } else { // RGB default
      r=data[idx]; g=data[idx+1]; b=data[idx+2];
    }
    ledMgr->leds[i]=CRGB(r,g,b);
  }
  // Use currently applied brightness (effect param / global slider, kept in sync)
  FastLED.setBrightness((uint8_t)ledMgr->brightness);
  ledMgr->show();
}
