#!/bin/bash
set -e
# Flash script for ESP12F coollights
# Usage: ./flash.sh [port]
# If port not given, auto-detects /dev/ttyUSB0 or /dev/ttyACM0

PORT=${1:-}
if [ -z "$PORT" ]; then
  if [ -e /dev/ttyUSB0 ]; then PORT=/dev/ttyUSB0
  elif [ -e /dev/ttyACM0 ]; then PORT=/dev/ttyACM0
  else PORT=/dev/ttyUSB0
  fi
fi

echo "=== coollights flash ==="
echo "Board: ESP12F (nodemcuv2) D2=GPIO4"
echo "Port: $PORT"
echo "LEDs: 250 configurable via Web UI"
echo

PIO=$(command -v pio || echo "$HOME/.local/bin/pio")
cd "$(dirname "$0")"

# Build filesystem (LittleFS with web UI)
echo "[1/4] Building LittleFS image (data/ -> web UI)..."
$PIO run -e esp12f --target buildfs

# Build firmware
echo "[2/4] Building firmware..."
$PIO run -e esp12f

# Upload filesystem
echo "[3/4] Uploading filesystem..."
$PIO run -e esp12f --target uploadfs --upload-port $PORT

# Upload firmware
echo "[4/4] Uploading firmware..."
$PIO run -e esp12f --target upload --upload-port $PORT

echo "Done! Open serial monitor:"
echo "pio device monitor -e esp12f -b 115200 -p $PORT"
echo "Then open http://coollights.local or http://<ip>"
