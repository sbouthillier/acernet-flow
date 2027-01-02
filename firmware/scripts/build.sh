#!/usr/bin/env bash
# Compile hors Dev Container -> build/zephyr/ (ou BUILD_DIR), prêt pour flash-host.sh.
#
# Un conteneur persistant garde les modules west et le cache de compilation.
# Après un changement de west.yml, le supprimer pour qu'il soit recréé :
#   docker rm -f acernet-flow-build
set -euo pipefail

FW_DIR="$(cd "$(dirname "$0")/.." && pwd)"
REPO="$(cd "$FW_DIR/.." && pwd)"
OUT="${BUILD_DIR:-$FW_DIR/build}"
CORE="$(cd "$REPO/../acernet-core" && pwd)"
PROTOCOL="$(cd "$REPO/../acernet-protocol" && pwd)"
IMAGE=ghcr.io/sbouthillier/embedded-zephyr:v1.0.0
NAME=acernet-flow-build
WS=/home/developer/zephyr-workspace

run() { docker exec "$NAME" bash -lc "cd $WS && $1"; }

if [ -z "$(docker ps -aq --filter "name=^$NAME\$")" ]; then
	docker run -d --name "$NAME" --platform linux/amd64 --security-opt label=disable \
		-v "$REPO:$WS/acernet-flow:ro" -v "$CORE:$WS/acernet-core:ro" \
		-v "$PROTOCOL:$WS/acernet-protocol:ro" \
		-e ZEPHYR_BASE="$WS/zephyr" "$IMAGE" sleep infinity > /dev/null
fi
docker start "$NAME" > /dev/null

# Modules : une seule fois, repris au prochain lancement si interrompu
run "test -e .modules-ok || {
	echo 'Recuperation des modules (une seule fois)' &&
	west config manifest.path acernet-flow/firmware && west config manifest.file west.yml &&
	west update --narrow -o=--depth=1 && touch .modules-ok; }"

run "west build -d /tmp/build -b acer_core/esp32s3/procpu acernet-flow/firmware/app"
mkdir -p "$OUT/zephyr"
docker exec "$NAME" tar -C /tmp/build/zephyr -cf - zephyr.bin zephyr.elf runners.yaml |
	tar -C "$OUT/zephyr" --no-same-owner -xf -
ls -l "$OUT/zephyr/zephyr.bin"
