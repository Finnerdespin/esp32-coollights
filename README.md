# coollights - ESP12F / ESP8266 WS2812B Controller

ESP12F (ESP8266 NodeMCU) firmware that:
- controls WS2812B strip on D2 (GPIO4, fixed in firmware)
- hosts Web UI at `coollights.local` (mDNS name changeable in Web UI, stored in flash)
- effects with params (Pride, Solid/static color, Rainbow, Chase, Twinkle, Off)
- ArtNet (DMX over WiFi) with settings, multi-universe
- Telnet console on port 23
- FTP server on port 21 (user esp8266 / pass esp8266) for uploading files to LittleFS
- OTA firmware update over WiFi (ArduinoOTA / espota)
- LittleFS file system `/config.json` + Web UI files

## Hardware
- Board: NodeMCU ESP12F (ESP8266), PlatformIO env `esp12f` (board nodemcuv2)
- LED pin: D2 = GPIO4 (fixed, compile-time for FastLED speed on ESP8266)
- LEDs: WS2812B, 250 default, 1-500 configurable via Web UI on ESP8266 (1-1000 on ESP32), stored in flash
- Power: separate 5V supply for strip, common GND, level shifter recommended
- Verified build: RAM 45.5%, Flash 43.4%, zero warnings from `src/`

## Quick Start
1. WiFi is hardcoded in `include/secrets.h` (`WIFI_SSID`/`WIFI_PASSWORD`, gitignored).
   Boot order: hardcoded WiFi -> WiFi saved via Web UI -> AP `coollights-setup` (pass `coollights`, http://192.168.4.1)
2. Flash (board must be on USB, `/dev/ttyUSB0` on Linux):
```sh
pio run -e esp12f --target buildfs
pio run -e esp12f --target uploadfs
pio run -e esp12f --target upload
# or: ./flash.sh /dev/ttyUSB0
```
3. Open http://coollights.local (or the IP printed on Serial at 115200 baud)

## Web UI
- Status (hostname, IP, heap, effect, ArtNet active)
- LEDs: count + brightness (pin shown fixed D2)
- Effects: dropdown + auto-generated controls from each effect's param schema, Apply saves to flash
- ArtNet: enable, universe, channel mode, start address, timeout
- System: hostname (reboot to apply new `.local` name), WiFi SSID/pass (reboot), file list, reboot
- Upload effect file, WebSocket terminal box

## Web API
- GET /api/status (includes maxLeds)
- GET /api/config, POST /api/config {hostname,ledCount,brightness,wifiSSID,wifiPass}
- GET /api/effects, GET/POST /api/effects/current {name, params}
- GET/POST /api/artnet {enabled,universe,net,subnet,startAddress,mode,timeoutMs}
- GET /api/files, POST /api/upload/effect (multipart file upload to /effects/)
- POST /api/reboot, WS /ws

## Telnet (port 23, your SSH-like console)
```
telnet coollights.local
help
status
leds 250
brightness 128
effect list
effect set pride {"brightness":180,"speed":30}
effect set solid {"color":"#FF0000","brightness":150}
color #00FF00
hostname newname
artnet on
artnet universe 0
artnet mode RGB
save
reboot
```
Real SSH is not used: ESP8266 Arduino has no practical SSH server (RAM/crypto). Telnet + FTP + Web UI + OTA cover control/upload.

## FTP (port 21)
```
ftp coollights.local
user: esp8266  pass: esp8266
binary
put myEffect.json LittleFS/effects/myEffect.json
```
(`peterus/ESP-FTP-Server-Lib`, filesystem mounted as `LittleFS`. Same files also writable via Web UI Upload.)

## Uploading new effects
1. **Config/script files (no recompile):** upload to LittleFS `/effects/` via FTP or Web UI Upload.
2. **New compiled effect:** add a class in `src/effects/MyEffect.h`, register it in `src/EffectsManager.cpp`, rebuild, then OTA:
```sh
pio run -e esp12f -t upload --upload-protocol espota --upload-port coollights.local
```
Built-in effects cannot be added by the ESP8266 itself at runtime (no C++ compiler on-device) — that is why compiled effects go through OTA.

## Pride Effect
Exact port of https://gist.github.com/kriegsman/964de772d64c502760e5 (Pride2015 by Mark Kriegsman) in `src/effects/PrideEffect.h`, with `brightness`/`speed` params added.

## ArtNet
- UDP 6454, `ArtnetWifi` library
- Configured universe = first universe. Multi-universe: 170 RGB pixels per full universe
  (250 LEDs = channels on U=n LEDs 1-170, U=n+1 LEDs 171-250)
- Modes RGB/GRB/BGR/etc, start address applies to first universe only
- If no ArtNet packet for `timeoutMs`, falls back to the selected effect
- Enable in Web UI or `artnet on` in Telnet

## Config File
LittleFS `/config.json` via ConfigManager: hostname, ledCount, brightness, effect + params, ArtNet, saved WiFi.

## Notes
- `.local` (mDNS) works best on iOS/macOS/Windows with Bonjour; on Android use the IP shown in Serial/Web UI fallback `http://<ip>`
- Hostname change applies after reboot (mDNS restart)
- ESP32 env `nodemcu-32s` exists in platformio.ini but the verified target is `esp12f`
