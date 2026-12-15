#include <Arduino.h>
#include <LittleFS.h>
#ifdef ESP8266
#include <ESP8266mDNS.h>
#include <ESP8266WiFi.h>
#include <DNSServer.h>
#else
#include <ESPmDNS.h>
#include <WiFi.h>
#endif

#include "config_defaults.h"
#include "ConfigManager.h"
#include "LedManager.h"
#include "EffectsManager.h"
#include "ArtNetManager.h"
#include "TelnetManager.h"
#include "WebManager.h"

// FTP server (peterus/ESP-FTP-Server-Lib) - enabled with -DUSE_FTP
#ifdef USE_FTP
#include <ESP-FTP-Server-Lib.h>
FTPServer ftpSrv;
#endif

#if __has_include("secrets.h")
#include "secrets.h" // optional, gitignored hardcoded WiFi
#endif

ConfigManager cfgMgr;
LedManager ledMgr;
EffectsManager effMgr;
ArtNetManager* artMgrPtr = nullptr;
TelnetManager* telnetMgrPtr = nullptr;
WebManager* webMgrPtr = nullptr;

unsigned long lastStatus = 0;

bool wifiConnected = false;
#ifdef ESP8266
DNSServer dnsServer;
#endif

bool tryConnectWiFi(const String& ssid, const String& pass, int timeoutSec){
  if(ssid.length()==0) return false;
  Serial.printf("[WiFi] Trying SSID %s\n", ssid.c_str());
  WiFi.begin(ssid.c_str(), pass.c_str());
  int tries = timeoutSec * 2;
  while(WiFi.status()!=WL_CONNECTED && tries>0){
    delay(500);
    Serial.print(".");
    tries--;
  }
  Serial.println();
  return WiFi.status()==WL_CONNECTED;
}

void setupWifi(){
  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);

  // 1. Hardcoded from secrets.h
  String hardSSID, hardPass;
#ifdef WIFI_SSID
  hardSSID = WIFI_SSID;
  hardPass = WIFI_PASSWORD;
#endif
  if(hardSSID.length()>0 && tryConnectWiFi(hardSSID, hardPass, 10)){
    wifiConnected = true;
  } else if(cfgMgr.config.wifiSSID.length()>0 && tryConnectWiFi(cfgMgr.config.wifiSSID, cfgMgr.config.wifiPass, 10)){
    wifiConnected = true;
  }

  if(wifiConnected){
    Serial.printf("[WiFi] Connected! IP: %s RSSI %d SSID %s\n", WiFi.localIP().toString().c_str(), WiFi.RSSI(), WiFi.SSID().c_str());
    return;
  }

  // 3. Fallback AP mode
  Serial.println("[WiFi] Failed to connect, starting AP portal");
  String apName = cfgMgr.config.hostname + "-setup";
  WiFi.mode(WIFI_AP_STA);
  bool apOk = WiFi.softAP(apName.c_str(), "coollights");
  Serial.printf("[WiFi] AP %s %s IP %s\n", apName.c_str(), apOk?"started":"failed", WiFi.softAPIP().toString().c_str());

#ifdef ESP8266
  // Captive portal DNS
  dnsServer.start(53, "*", WiFi.softAPIP());
#endif

  // In AP mode, we continue, WebManager will let user configure WiFi via /api/config
  // The AP stays active, user can connect to it and set WiFi creds, then reboot
  wifiConnected = false;
}

void setupMDNS(){
  String hostname = cfgMgr.config.hostname;
  hostname.toLowerCase();
  if(MDNS.begin(hostname.c_str())){
    Serial.printf("[mDNS] Started %s.local\n", hostname.c_str());
    MDNS.addService("http","tcp",80);
    MDNS.addService("telnet","tcp",23);
#ifdef USE_FTP
    MDNS.addService("ftp","tcp",21);
#endif
    MDNS.addServiceTxt("http","tcp","version","1.0");
  } else {
    Serial.println("[mDNS] Failed");
  }
}

void setup(){
  Serial.begin(115200);
  delay(500);
  Serial.println("\n\n=== coollights ESP12F booting ===");

  // LittleFS + Config
  cfgMgr.begin();

  // LED: data pin is fixed D2 (GPIO4 on ESP8266) at compile time in LedManager.
  ledMgr.begin(D2, cfgMgr.config.ledCount, cfgMgr.config.brightness);

  // Effects
  effMgr.begin(&ledMgr);
  // Restore saved effect
  {
    String effName = cfgMgr.config.effect;
    JsonObject params = cfgMgr.config.effectParams.as<JsonObject>();
    effMgr.setEffect(effName, params);
    Serial.printf("[Main] Restored effect %s\n", effName.c_str());
  }

  // WiFi
  setupWifi();
  setupMDNS();

  // ArtNet
  artMgrPtr = new ArtNetManager(&ledMgr, &cfgMgr);
  artMgrPtr->begin();

  // Telnet
  telnetMgrPtr = new TelnetManager(&cfgMgr, &effMgr, &ledMgr, artMgrPtr);
  telnetMgrPtr->begin();

  // Web
  webMgrPtr = new WebManager(&cfgMgr, &effMgr, &ledMgr, artMgrPtr);
  webMgrPtr->begin();

#ifdef USE_FTP
  ftpSrv.addUser("esp8266", "esp8266");
  ftpSrv.addFilesystem("LittleFS", &LittleFS);
  {
    bool ftpOk = ftpSrv.begin();
    Serial.printf("[FTP] Server %s (user esp8266, path LittleFS/effects/)\n", ftpOk ? "started" : "FAILED");
  }
#endif

  Serial.println("=== Setup done ===");
  if(wifiConnected){
    Serial.printf("Open http://%s.local or http://%s\n", cfgMgr.config.hostname.c_str(), WiFi.localIP().toString().c_str());
  } else {
    Serial.printf("AP mode: connect to %s-setup with pass coollights, then open http://192.168.4.1 or http://%s.local\n", cfgMgr.config.hostname.c_str(), cfgMgr.config.hostname.c_str());
    Serial.printf("Or open http://%s\n", WiFi.softAPIP().toString().c_str());
  }
}

void loop(){
  // Handle mDNS and DNS for portal
#ifdef ESP8266
  MDNS.update();
  if(!wifiConnected) dnsServer.processNextRequest();
#endif

  // ArtNet (if active, it overrides effect rendering by directly showing)
  if(artMgrPtr) artMgrPtr->loop();

  // Telnet
  if(telnetMgrPtr) telnetMgrPtr->loop();

  // Web
  if(webMgrPtr) webMgrPtr->loop();

  // Only render effect if ArtNet not active
  if(artMgrPtr && !artMgrPtr->isActive()){
    effMgr.update();
  }

#ifdef USE_FTP
  ftpSrv.handle();
#endif

  // Periodic status
  if(millis() - lastStatus > 10000){
    lastStatus = millis();
    Serial.printf("[Status] heap %d ip %s effect %s artnet %d\n", ESP.getFreeHeap(), WiFi.localIP().toString().c_str(), effMgr.getCurrentName().c_str(), artMgrPtr? artMgrPtr->isActive():0);
  }

  // Small delay to yield WiFi
  yield();
}
