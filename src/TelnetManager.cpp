#include "TelnetManager.h"
#include <ArduinoJson.h>

TelnetManager* TelnetManager::instance = nullptr;

TelnetManager::TelnetManager(ConfigManager* cfg, EffectsManager* eff, LedManager* led, ArtNetManager* art)
: cfgMgr(cfg), effMgr(eff), ledMgr(led), artMgr(art){
  instance = this;
}

bool TelnetManager::begin(){
  telnet.onConnect(onConnectStatic);
  telnet.onDisconnect(onDisconnectStatic);
  telnet.onInputReceived(onInputStatic);
  // false = don't check WiFi connection, allows AP mode
  bool ok = telnet.begin(23, false);
  Serial.printf("[Telnet] Started on port 23: %s\n", ok?"ok":"fail");
  return ok;
}

void TelnetManager::loop(){
  telnet.loop();
}

void TelnetManager::onTelnetConnect(String ip){
  Serial.printf("[Telnet] Client connected %s\n", ip.c_str());
  telnet.println("\n=== coollights Telnet Console ===");
  telnet.print("Hostname: "); telnet.println(cfgMgr->config.hostname);
  telnet.print("IP: "); telnet.println(WiFi.localIP().toString());
  telnet.print("LEDs: "); telnet.print(String(ledMgr->numLeds)); telnet.print(" on pin "); telnet.println(String(cfgMgr->config.ledPin));
  telnet.print("Current effect: "); telnet.println(effMgr->getCurrentName());
  telnet.println("Type 'help' for commands");
  telnet.print("> ");
}

void TelnetManager::onTelnetDisconnect(String ip){
  Serial.printf("[Telnet] Client disconnected %s\n", ip.c_str());
}

void TelnetManager::onTelnetInput(String str){
  str.trim();
  if(str.length()==0){
    telnet.print("> ");
    return;
  }
  Serial.printf("[Telnet] CMD: %s\n", str.c_str());
  executeCommand(str);
  telnet.print("> ");
}

void TelnetManager::printHelp(){
  telnet.println("Commands:");
  telnet.println("  help - this help");
  telnet.println("  status - show status");
  telnet.printf("  leds <count> - set led count (1-%d)\n", MAX_LEDS);
  telnet.println("  brightness <0-255> - set brightness");
  telnet.println("  effect list - list effects");
  telnet.println("  effect set <name> [json params] - set effect, e.g. effect set solid {\"color\":\"#FF0000\"}");
  telnet.println("  effect params - show current params");
  telnet.println("  color #RRGGBB - quick set solid color");
  telnet.println("  hostname <name> - set mDNS hostname (reboot needed)");
  telnet.println("  artnet on/off - enable disable ArtNet");
  telnet.println("  artnet universe <n> - set universe 0-15");
  telnet.println("  artnet mode <RGB|GRB|...> - set channel order");
  telnet.println("  artnet status - ArtNet status");
  telnet.println("  save - save config to flash");
  telnet.println("  reboot / restart - reboot device");
  telnet.println("  files - use Web UI /api/files or FTP port 21 for file management");
  telnet.println("  upload effects - Use FTP (port 21) or Web UI Upload to add effect JSONs to /effects/");
}

void TelnetManager::executeCommand(String cmd){
  String lower = cmd;
  lower.toLowerCase();

  if(lower=="help" || lower=="?"){
    printHelp();
    return;
  }
  if(lower=="status"){
    telnet.printf("Hostname: %s.local\n", cfgMgr->config.hostname.c_str());
    telnet.printf("IP: %s\n", WiFi.localIP().toString().c_str());
    telnet.printf("LEDs: %d pin %d brightness %d\n", ledMgr->numLeds, cfgMgr->config.ledPin, cfgMgr->config.brightness);
    telnet.printf("Effect: %s\n", effMgr->getCurrentName().c_str());
    JsonDocument p = effMgr->getCurrentParams();
    String out; serializeJson(p, out);
    telnet.printf("Params: %s\n", out.c_str());
    telnet.printf("ArtNet: %s uni %d mode %s active %d\n", cfgMgr->config.artnet.enabled?"on":"off", cfgMgr->config.artnet.universe, cfgMgr->config.artnet.mode.c_str(), artMgr->isActive());
    return;
  }
  if(lower.startsWith("leds ")){
    int cnt = cmd.substring(5).toInt();
    if(cnt>=1 && cnt<=MAX_LEDS){
      ledMgr->setCount(cnt);
      cfgMgr->config.ledCount = cnt;
      cfgMgr->save();
      telnet.printf("LED count set to %d\n", cnt);
    } else telnet.printf("Invalid count 1-%d\n", MAX_LEDS);
    return;
  }
  if(lower.startsWith("brightness ")){
    int b = cmd.substring(11).toInt();
    if(b>=0 && b<=255){
      ledMgr->setBrightness(b);
      cfgMgr->config.brightness = b;
      cfgMgr->save();
      telnet.printf("Brightness %d\n", b);
    } else telnet.println("0-255");
    return;
  }
  if(lower=="effect list"){
    String list = effMgr->getEffectsListJson();
    telnet.println(list);
    return;
  }
  if(lower.startsWith("effect set ")){
    String rest = cmd.substring(11); // after "effect set "
    // split first token name and optional json
    int sp = rest.indexOf(' ');
    String name, jsonPart;
    if(sp==-1){ name=rest; jsonPart="{}"; }
    else { name=rest.substring(0,sp); jsonPart=rest.substring(sp+1); }
    name.trim(); jsonPart.trim();
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, jsonPart);
    if(err){
      // try empty if only name
      doc.clear();
    }
    bool ok = effMgr->setEffect(name, doc.as<JsonObject>());
    if(ok){
      cfgMgr->saveEffect(name, doc.as<JsonObject>());
      telnet.printf("Effect set to %s\n", name.c_str());
    } else {
      telnet.printf("Failed to set effect %s (unknown?)\n", name.c_str());
    }
    return;
  }
  if(lower=="effect params"){
    JsonDocument d = effMgr->getCurrentParams();
    String o; serializeJson(d,o);
    telnet.println(o);
    return;
  }
  if(lower.startsWith("color ")){
    String col = cmd.substring(6);
    col.trim();
    JsonDocument doc;
    doc["color"]=col;
    doc["brightness"]=cfgMgr->config.brightness;
    effMgr->setEffect("solid", doc.as<JsonObject>());
    cfgMgr->saveEffect("solid", doc.as<JsonObject>());
    telnet.printf("Solid color %s\n", col.c_str());
    return;
  }
  if(lower.startsWith("hostname ")){
    String hn = cmd.substring(9);
    hn.trim(); hn.toLowerCase();
    hn.replace(" ", "-");
    if(hn.length()>=1 && hn.length()<=32){
      cfgMgr->config.hostname = hn;
      cfgMgr->save();
      telnet.printf("Hostname set to %s, reboot to apply mDNS\n", hn.c_str());
    } else telnet.println("Invalid hostname");
    return;
  }
  if(lower=="artnet on"){
    cfgMgr->config.artnet.enabled=true; cfgMgr->save(); telnet.println("ArtNet enabled");
    return;
  }
  if(lower=="artnet off"){
    cfgMgr->config.artnet.enabled=false; cfgMgr->save(); telnet.println("ArtNet disabled");
    return;
  }
  if(lower.startsWith("artnet universe ")){
    int u = cmd.substring(16).toInt();
    if(u>=0 && u<=15){ cfgMgr->config.artnet.universe=u; cfgMgr->save(); telnet.printf("Universe %d\n",u); }
    else telnet.println("0-15");
    return;
  }
  if(lower.startsWith("artnet mode ")){
    String m = cmd.substring(12); m.trim(); m.toUpperCase();
    cfgMgr->config.artnet.mode=m; cfgMgr->save(); telnet.printf("Mode %s\n", m.c_str());
    return;
  }
  if(lower=="artnet status"){
    telnet.println(artMgr->getStatusJson());
    return;
  }
  if(lower=="save"){
    cfgMgr->save(); telnet.println("Saved");
    return;
  }
  if(lower=="reboot" || lower=="restart"){
    telnet.println("Rebooting...");
    delay(500);
    ESP.restart();
    return;
  }

  telnet.printf("Unknown command: %s (type help)\n", cmd.c_str());
}
