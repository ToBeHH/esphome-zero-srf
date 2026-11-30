#!/usr/bin/env bash
# Kopiert das Projekt nach Home Assistant (/config/esphome) ueber den SSH-Alias "ha" (~/.ssh/config).
# Aufruf aus dem Repository-Wurzelverzeichnis: tools/deploy-to-ha.sh
set -euo pipefail
cd "$(dirname "$0")/.."
TARGET=$(ssh ha 'for d in /config/esphome /homeassistant/esphome; do [ -d "$d" ] && { echo "$d"; break; }; done')
[ -n "$TARGET" ] || { echo "ESPHome-Ordner auf HA nicht gefunden"; exit 1; }
echo "Ziel: ha:$TARGET"
# COPYFILE_DISABLE: macOS-tar soll keine AppleDouble-Dateien (._*) mitpacken
COPYFILE_DISABLE=1 tar czf - --exclude='._*' --exclude='.DS_Store' zero-srf.yaml zero_srf \
  | ssh ha "tar xzf - -C '$TARGET' && find '$TARGET/zero_srf' \( -name '._*' -o -name '.DS_Store' \) -delete && ls -la '$TARGET/zero-srf.yaml' '$TARGET/zero_srf/components/zero_ble'"
ssh ha "grep -qE '^zero_srf_api_key:' '$TARGET/secrets.yaml' 2>/dev/null" \
  || echo "HINWEIS: In $TARGET/secrets.yaml fehlen noch Eintraege (siehe docs/INSTALLATION.md)."
echo "Fertig. Im ESPHome Device Builder 'zero-srf' -> Install."
