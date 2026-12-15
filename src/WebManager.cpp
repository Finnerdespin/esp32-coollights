#include "WebManager.h"
#include <LittleFS.h>
#ifndef NO_ELEGANTOTA
#include <ElegantOTA.h>
#endif
#include <ArduinoJson.h>
#include <ArduinoOTA.h>

WebManager* WebManager::instance = nullptr;

WebManager::WebManager(ConfigManager* cfg, EffectsManager* eff, LedManager* led, ArtNetManager* art)
: cfgMgr(cfg), effMgr(eff), ledMgr(led), artMgr(art), server(80), ws("/ws"){
  instance = this;
}

bool WebManager::begin(){
  // SECURITY: deny direct static access to /config.json (contains wifiPass).
  // Registered BEFORE serveStatic so it wins. /api/config never returns the password.
  server.on("/config.json", HTTP_GET, [](AsyncWebServerRequest *req){
    req->send(404, "text/plain", "not found");
  });
  server.on("/config.json", HTTP_HEAD, [](AsyncWebServerRequest *req){
    req->send(404, "text/plain", "not found");
  });
  // Serve static files from LittleFS data/
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  // Also explicit for index
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req){
    req->send(LittleFS, "/index.html", "text/html");
  });

  // API: status
  server.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest *req){
    JsonDocument doc;
    doc["hostname"] = cfgMgr->config.hostname;
    doc["hostname_local"] = cfgMgr->config.hostname + ".local";
    doc["ip"] = WiFi.localIP().toString();
    doc["mac"] = WiFi.macAddress();
    doc["rssi"] = WiFi.RSSI();
    doc["uptime"] = millis();
    doc["ledCount"] = ledMgr->numLeds;
    doc["maxLeds"] = MAX_LEDS;
    doc["ledPin"] = ledMgr->pin; // actual fixed hardware pin (D2), not stale config value
    doc["brightness"] = cfgMgr->config.brightness;
    doc["effect"] = effMgr->getCurrentName();
    doc["effectParams"] = effMgr->getCurrentParams();
    doc["artnet"] = cfgMgr->config.artnet.enabled;
    doc["artnetActive"] = artMgr->isActive();
    doc["freeHeap"] = ESP.getFreeHeap();
    String out; serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server.on("/api/config", HTTP_GET, [this](AsyncWebServerRequest *req){
    String json = cfgMgr->getConfigJson();
    req->send(200, "application/json", json);
  });

  server.on("/api/config", HTTP_POST, [](AsyncWebServerRequest *req){}, NULL,
    [this](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
      // Accumulate body across TCP chunks; process+respond once at the end.
      static String body;
      if(index==0) body = String();
      body.reserve(total+1);
      for(size_t k=0;k<len;k++) body += (char)data[k];
      if(index+len < total) return;
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, body);
      if(err){
        req->send(400, "application/json", "{\"error\":\"invalid json\"}");
        return;
      }
      bool needReboot = false;
      if(!doc["hostname"].isNull()){
        String newHost = doc["hostname"].as<String>();
        newHost.toLowerCase(); newHost.replace(" ","-");
        if(newHost!=cfgMgr->config.hostname && newHost.length()>0){
          cfgMgr->config.hostname = newHost;
          needReboot = true;
        }
      }
      if(!doc["ledCount"].isNull()){
        int cnt = doc["ledCount"] | cfgMgr->config.ledCount;
        if(cnt>=1 && cnt<=MAX_LEDS){
          cfgMgr->config.ledCount = cnt;
          ledMgr->setCount(cnt);
        }
      }
      // ledPin intentionally ignored: WS2812B data is fixed to D2 in firmware.
      if(!doc["brightness"].isNull()){
        int b = doc["brightness"] | cfgMgr->config.brightness;
        if(b < 0) b = 0;
        if(b > 255) b = 255;
        cfgMgr->config.brightness = b;
        effMgr->setParamBrightness(b); // single source: current effect param
      }
      if(!doc["wifiSSID"].isNull()){
        cfgMgr->config.wifiSSID = doc["wifiSSID"].as<String>();
        cfgMgr->config.wifiPass = doc["wifiPass"].as<String>();
        needReboot = true;
      }
      cfgMgr->save();
      JsonDocument resp;
      resp["ok"]=true;
      resp["needReboot"]=needReboot;
      String out; serializeJson(resp,out);
      req->send(200,"application/json",out);
    }
  );

  server.on("/api/effects", HTTP_GET, [this](AsyncWebServerRequest *req){
    String list = effMgr->getEffectsListJson();
    req->send(200, "application/json", list);
  });

  server.on("/api/effects/current", HTTP_GET, [this](AsyncWebServerRequest *req){
    String cur = effMgr->getCurrentEffectJson();
    req->send(200, "application/json", cur);
  });

  server.on("/api/effects/current", HTTP_POST, [](AsyncWebServerRequest *req){}, NULL,
    [this](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
      static String body;
      if(index==0) body = String();
      body.reserve(total+1);
      for(size_t k=0;k<len;k++) body += (char)data[k];
      if(index+len < total) return;
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, body);
      if(err){
        req->send(400,"application/json","{\"error\":\"invalid json\"}");
        return;
      }
      String name = doc["name"] | "";
      JsonDocument flatParams; // must outlive params use below (no dangling JsonObject)
      JsonObject params = doc["params"].as<JsonObject>();
      if(params.isNull()){
        if(!doc["name"].isNull()){
          for(JsonPair kv: doc.as<JsonObject>()){
            if(String(kv.key().c_str())!="name") flatParams[kv.key()] = kv.value();
          }
          params = flatParams.as<JsonObject>();
        } else {
          params = doc.as<JsonObject>();
        }
      }
      bool ok = false;
      if(name.length()>0){
        ok = effMgr->setEffect(name, params);
        if(ok){
          cfgMgr->saveEffect(name, params);
        }
      }
      JsonDocument resp;
      resp["ok"]=ok;
      resp["effect"]=effMgr->getCurrentName();
      String out; serializeJson(resp,out);
      req->send(ok?200:400,"application/json",out);
    }
  );

  server.on("/api/artnet", HTTP_GET, [this](AsyncWebServerRequest *req){
    String json = cfgMgr->getArtNetJson();
    req->send(200,"application/json",json);
  });

  server.on("/api/artnet", HTTP_POST, [](AsyncWebServerRequest *req){}, NULL,
    [this](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
      static String body;
      if(index==0) body = String();
      body.reserve(total+1);
      for(size_t k=0;k<len;k++) body += (char)data[k];
      if(index+len < total) return;
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, body);
      if(err){ req->send(400,"application/json","{\"error\":\"invalid\"}"); return; }
      if(!doc["enabled"].isNull()) cfgMgr->config.artnet.enabled = doc["enabled"] | cfgMgr->config.artnet.enabled;
      if(!doc["universe"].isNull()) cfgMgr->config.artnet.universe = doc["universe"] | cfgMgr->config.artnet.universe;
      if(!doc["net"].isNull()) cfgMgr->config.artnet.net = doc["net"] | cfgMgr->config.artnet.net;
      if(!doc["subnet"].isNull()) cfgMgr->config.artnet.subnet = doc["subnet"] | cfgMgr->config.artnet.subnet;
      if(!doc["startAddress"].isNull()) cfgMgr->config.artnet.startAddress = doc["startAddress"] | cfgMgr->config.artnet.startAddress;
      if(!doc["mode"].isNull()) cfgMgr->config.artnet.mode = doc["mode"].as<String>();
      if(!doc["timeoutMs"].isNull()) cfgMgr->config.artnet.timeoutMs = doc["timeoutMs"] | cfgMgr->config.artnet.timeoutMs;
      // Clamp numerics at ingestion (negative startAddress/timeout = OOB/never-timeout)
      if(cfgMgr->config.artnet.universe < 0) cfgMgr->config.artnet.universe = 0;
      if(cfgMgr->config.artnet.universe > 15) cfgMgr->config.artnet.universe = 15;
      if(cfgMgr->config.artnet.subnet < 0) cfgMgr->config.artnet.subnet = 0;
      if(cfgMgr->config.artnet.subnet > 15) cfgMgr->config.artnet.subnet = 15;
      if(cfgMgr->config.artnet.net < 0) cfgMgr->config.artnet.net = 0;
      if(cfgMgr->config.artnet.net > 127) cfgMgr->config.artnet.net = 127;
      if(cfgMgr->config.artnet.startAddress < 0) cfgMgr->config.artnet.startAddress = 0;
      if(cfgMgr->config.artnet.startAddress > 511) cfgMgr->config.artnet.startAddress = 511;
      if(cfgMgr->config.artnet.timeoutMs < 0) cfgMgr->config.artnet.timeoutMs = 2500;
      if(cfgMgr->config.artnet.timeoutMs > 60000) cfgMgr->config.artnet.timeoutMs = 60000;
      cfgMgr->save();
      JsonDocument resp; resp["ok"]=true;
      String out; serializeJson(resp,out);
      req->send(200,"application/json",out);
    }
  );

  // File upload for effects (sanitized basename, real success reporting)
  static bool uploadOk = false;
  static File uploadFile;
  server.on("/api/upload/effect", HTTP_POST, [](AsyncWebServerRequest *req){
    req->send(uploadOk ? 200 : 500, "application/json", uploadOk ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"upload failed\"}");
  }, [this](AsyncWebServerRequest *req, String filename, size_t index, uint8_t *data, size_t len, bool final){
    if(!index){
      if(uploadFile) uploadFile.close(); // never leak previous/aborted handle
      // Sanitize: basename only, whitelist chars, reject traversal/dotfiles
      int s1 = filename.lastIndexOf('/');
      int s2 = filename.lastIndexOf('\\');
      int slash = (s1 > s2) ? s1 : s2;
      if(slash >= 0) filename = filename.substring(slash + 1);
      String safe;
      for(size_t k=0;k<filename.length();k++){
        char c = filename[k];
        if(isalnum((unsigned char)c) || c=='.' || c=='-' || c=='_') safe += c;
      }
      uploadOk = (safe.length()>0 && safe != "." && safe != "..");
      Serial.printf("[Web] Upload start %s -> %s\n", filename.c_str(), safe.c_str());
      if(uploadOk){
        if(!LittleFS.exists("/effects")){
          LittleFS.mkdir("/effects");
        }
        uploadFile = LittleFS.open("/effects/" + safe, "w");
        if(!uploadFile) uploadOk = false;
      }
    }
    if(len){
      if(uploadFile){
        if(uploadFile.write(data, len) != len) uploadOk = false;
      } else {
        uploadOk = false;
      }
    }
    if(final){
      if(uploadFile) uploadFile.close();
      Serial.printf("[Web] Upload done ok=%d %u bytes\n", uploadOk, (unsigned int)(index+len));
    }
  });

  // Simple file manager list
  server.on("/api/files", HTTP_GET, [](AsyncWebServerRequest *req){
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
#ifdef ESP8266
    Dir dir = LittleFS.openDir("/");
    while(dir.next()){
      JsonObject o = arr.add<JsonObject>();
      o["name"]=dir.fileName();
      o["size"]=dir.fileSize();
    }
#else
    File root = LittleFS.open("/");
    File file = root.openNextFile();
    while(file){
      JsonObject o = arr.add<JsonObject>();
      o["name"]=String(file.name());
      o["size"]=file.size();
      file = root.openNextFile();
    }
#endif
    String out; serializeJson(doc,out);
    req->send(200,"application/json",out);
  });

  server.on("/api/reboot", HTTP_POST, [](AsyncWebServerRequest *req){
    req->send(200,"application/json","{\"ok\":true,\"msg\":\"rebooting\"}");
    delay(500);
    ESP.restart();
  });

  // WebSocket for terminal + live updates
  ws.onEvent(onWsEventStatic);
  server.addHandler(&ws);

  // OTA
#ifndef NO_ELEGANTOTA
  ElegantOTA.begin(&server);
  ElegantOTA.setAuth("admin", "coollights");
#else
  ArduinoOTA.setHostname(cfgMgr->config.hostname.c_str());
  ArduinoOTA.begin();
#endif

  server.begin();
  Serial.println("[Web] HTTP server started on 80");
  return true;
}

void WebManager::handleWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len){
  if(type==WS_EVT_CONNECT){
    Serial.printf("[WS] Client %u connected\n", client->id());
    JsonDocument doc;
    doc["type"]="status";
    doc["hostname"]=cfgMgr->config.hostname;
    doc["effect"]=effMgr->getCurrentName();
    doc["ledCount"]=ledMgr->numLeds;
    String out; serializeJson(doc,out);
    client->text(out);
  } else if(type==WS_EVT_DISCONNECT){
    Serial.printf("[WS] Client %u disconnected\n", client->id());
  } else if(type==WS_EVT_DATA){
    AwsFrameInfo *info = (AwsFrameInfo*)arg;
    if(info->opcode==WS_TEXT){
      // Reassemble fragmented frames, process once on final fragment
      if(info->index==0) wsBuffer = String();
      for(size_t k=0;k<len;k++) wsBuffer += (char)data[k];
      if(!info->final) return;
      String msg = wsBuffer;
      wsBuffer = String();
      Serial.printf("[WS] RX: %s\n", msg.c_str());
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, msg);
      if(!err){
        String t = doc["type"] | "";
        if(t=="setEffect"){
          String name = doc["name"] | "";
          JsonObject params = doc["params"].as<JsonObject>();
          if(name.length()>0){
            bool ok = effMgr->setEffect(name, params);
            if(ok) cfgMgr->saveEffect(name, params);
            JsonDocument resp;
            resp["type"]="effectResult";
            resp["ok"]=ok;
            resp["effect"]=effMgr->getCurrentName();
            String out; serializeJson(resp,out);
            client->text(out);
            ws.textAll(out);
          }
        } else if(t=="ping"){
          client->text("{\"type\":\"pong\"}");
        }
      }
    }
  }
}

void WebManager::loop(){
  ws.cleanupClients();
#ifndef NO_ELEGANTOTA
  ElegantOTA.loop();
#else
  ArduinoOTA.handle();
#endif
}
