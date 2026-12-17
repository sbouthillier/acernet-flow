#!/usr/bin/env bash
# Flash depuis l'hôte macOS (Docker Desktop ne donne pas accès à l'USB au conteneur).
# Prérequis :  pip install esptool
# Usage     :  firmware/scripts/flash-host.sh [/dev/cu.usbmodemXXXX]
set -euo pipefail

FW_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD_DIR:-$FW_DIR/build}"
RUNNERS="$BUILD/zephyr/runners.yaml"
BIN="$BUILD/zephyr/zephyr.bin"

[[ -f "$BIN" ]] || { echo "Introuvable : $BIN (compiler d'abord dans le conteneur)"; exit 1; }

PORT="${1:-$(ls /dev/cu.usbmodem* 2>/dev/null | head -n1 || true)}"
[[ -n "$PORT" ]] || { echo "Aucun port /dev/cu.usbmodem* : brancher le board ou passer le port en argument"; exit 1; }

# Adresse de l'application telle que calculée par le build Zephyr
ADDR="$(grep -o -- '--esp-app-address=[0-9a-fA-Fx]*' "$RUNNERS" 2>/dev/null | head -n1 | cut -d= -f2 || true)"
ADDR="${ADDR:-0x0}"

ESPTOOL="$(command -v esptool || command -v esptool.py)"
echo "Flash de $BIN à $ADDR sur $PORT"
"$ESPTOOL" --chip esp32s3 --port "$PORT" --baud 921600 write_flash "$ADDR" "$BIN"
