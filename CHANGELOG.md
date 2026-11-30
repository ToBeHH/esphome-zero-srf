# Changelog

## 0.4.0 – 2026-11-30
* **Sicherheit:** `web_server` entfernt. Logs nur noch über die verschlüsselte API; im Fallback-AP-Modus
  bleibt die Captive-Portal-Seite (WLAN einrichten, Update) verfügbar.
* Ladestand bis 120 % wird übernommen (*Extended Range Charging* liefert bis ca. 110 %); vorher wurden
  Werte > 100 % verworfen.
* ESP-IDF-Optionen aus dem Bootlog: `flash_chip: generic`, `minimum_chip_revision: "3.1"`,
  `sram1_as_iram: true`.
* Dokumentation in `docs/` aufgeteilt, CI, Issue-Vorlage, Beispiel-Automationen.

## 0.3.0 – 2026-11-30
* Feste Bike-Adresse per `bike_mac`, Namensvergleich ohne Groß-/Kleinschreibung (`ZERO_…`).
* `write_mtu_char` (Standard aus) – Setup-Reihenfolge wie die ZeroLogs-App, am Bike verifiziert.
* Letzte Werte im Flash (`restore_values`).
* Pairing-Sperre mit wachsendem Abstand, Vorab-Eingabe des Codes, Numeric Comparison.

## 0.2.0 – 2026-11-29
* Native ESPHome-API statt MQTT, API- und OTA-Verschlüsselung.

## 0.1.0 – 2026-11-29
* Erste Version: Terminal-I/O-Client, Framing/CRC, Decoder für Status, LiveData, ChargeConfig,
  ProtocolVersion, Status-LED, Diagnose-Entitäten, Host-Unit-Test.
