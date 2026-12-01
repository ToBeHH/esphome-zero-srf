#!/usr/bin/env bash
# Copies the project to Home Assistant (/config/esphome) using the SSH alias "ha" (~/.ssh/config).
# Run from the repository root: tools/deploy-to-ha.sh
set -euo pipefail
cd "$(dirname "$0")/.."
TARGET=$(ssh ha 'for d in /config/esphome /homeassistant/esphome; do [ -d "$d" ] && { echo "$d"; break; }; done')
[ -n "$TARGET" ] || { echo "ESPHome folder not found on HA"; exit 1; }
echo "Target: ha:$TARGET"
# COPYFILE_DISABLE: keep macOS tar from packing AppleDouble files (._*)
COPYFILE_DISABLE=1 tar czf - --exclude='._*' --exclude='.DS_Store' zero-srf.yaml zero_srf \
  | ssh ha "tar xzf - -C '$TARGET' && find '$TARGET/zero_srf' \( -name '._*' -o -name '.DS_Store' \) -delete && ls -la '$TARGET/zero-srf.yaml' '$TARGET/zero_srf/components/zero_ble'"
ssh ha "grep -qE '^zero_srf_api_key:' '$TARGET/secrets.yaml' 2>/dev/null" \
  || echo "NOTE: $TARGET/secrets.yaml is still missing entries (see docs/INSTALLATION.md)."
echo "Done. In the ESPHome Device Builder: 'zero-srf' -> Install."
