#!/usr/bin/env bash
# Schneidet das ESPHome-Log des ESP in eine Datei mit (ueber die verschluesselte API).
# Aufruf (im Ordner mit zero-srf.yaml und secrets.yaml):  tools/capture-log.sh <IP|zero-srf.local> [Sekunden]
# Die Datei kann VIN, Bike-MAC und GPS enthalten - vor dem Teilen schwaerzen.
set -euo pipefail
DEVICE=${1:?IP oder Hostname des ESP angeben}
SECONDS_TO_RUN=${2:-120}
YAML=${YAML:-zero-srf.yaml}
OUT="zero-srf-$(date +%Y%m%d-%H%M%S).log"
echo "Schneide ${SECONDS_TO_RUN}s mit -> ${OUT}"
timeout "${SECONDS_TO_RUN}" esphome logs "${YAML}" --device "${DEVICE}" 2>&1 \
  | sed -u 's/\x1b\[[0-9;]*m//g' | tee "${OUT}" || true
echo "Fertig: ${OUT} ($(wc -l < "${OUT}") Zeilen)"
