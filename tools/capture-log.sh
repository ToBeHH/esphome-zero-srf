#!/usr/bin/env bash
# Records the ESP's ESPHome log to a file (through the encrypted API).
# Usage (in the folder with zero-srf.yaml and secrets.yaml):  tools/capture-log.sh <IP|zero-srf.local> [seconds]
# The file may contain VIN, bike MAC and GPS - redact them before sharing.
set -euo pipefail
DEVICE=${1:?Specify the IP or hostname of the ESP}
SECONDS_TO_RUN=${2:-120}
YAML=${YAML:-zero-srf.yaml}
OUT="zero-srf-$(date +%Y%m%d-%H%M%S).log"
echo "Recording ${SECONDS_TO_RUN}s -> ${OUT}"
timeout "${SECONDS_TO_RUN}" esphome logs "${YAML}" --device "${DEVICE}" 2>&1 \
  | sed -u 's/\x1b\[[0-9;]*m//g' | tee "${OUT}" || true
echo "Done: ${OUT} ($(wc -l < "${OUT}") lines)"
