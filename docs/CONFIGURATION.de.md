# Konfiguration der Komponente `zero_ble`

🇬🇧 [English](CONFIGURATION.md) · 🇩🇪 Deutsch

```yaml
external_components:
  - source: { type: local, path: zero_srf/components }
    components: [zero_ble]

esp32_ble:
  io_capability: keyboard_only   # ESP kann einen Passkey "eingeben" (über HA)
  auth_req_mode: sc_mitm_bond
  max_connections: 1

esp32_ble_tracker:
  scan_parameters: { active: true, continuous: true }   # Scan-Response liefert den Namen

ble_client:
  - id: zero_client
    mac_address: "00:00:00:00:00:00"   # Platzhalter, die Komponente setzt die Adresse selbst
    auto_connect: true

zero_ble:
  id: zero
  ble_client_id: zero_client
  # alle folgenden Optionen sind optional
```

| Option | Standard | Bedeutung |
|---|---|---|
| `poll_interval` | `5s` | Abstand zwischen zwei Abfragezyklen (Status + LiveData, ggf. + Ladekonfig + Reichweite) |
| `request_timeout` | `4s` | Wartezeit auf eine Antwort, danach Timeout-Zähler und nächste Anfrage |
| `initial_credits` | `32` | Terminal-I/O-Credits, die der ESP dem Bike beim Start gewährt (4–255) |
| `chunk_delay` | `30ms` | Pause zwischen Teil-Writes, wenn ein Frame größer als die MTU ist |
| `security_level` | `mitm` | `none`, `encrypt`, `no_mitm`, `mitm` – wie die Verschlüsselung angefordert wird |
| `security_timeout` | `45s` | Zeit für Verschlüsselung/Pairing inkl. Code-Eingabe |
| `setup_step_timeout` | `6s` | Zeit pro GATT-Schritt im Terminal-I/O-Setup |
| `name_prefix` | `Zero` | Namensanfang zum Erkennen im Kopplungsmodus (ohne Groß-/Kleinschreibung) |
| `bike_mac` | – | feste Adresse; dann ist kein Kopplungsmodus zum Lernen nötig |
| `learn_timeout` | `5min` | Dauer des Kopplungsmodus |
| `mask_sensitive` | `true` | Passcode-Feld im Statuspaket (Bytes 58–65) nie loggen/veröffentlichen |
| `idle_release` | `0s` | > 0: trennt, wenn das Bike so lange nicht lädt (Handy kommt wieder dran) |
| `reconnect_holdoff` | `10min` | Wartezeit nach `idle_release` |
| `gatt_dump` | `true` | bei der ersten Verbindung alle Services/Characteristics loggen |
| `restore_values` | `true` | letzte Werte im Flash speichern und beim Start veröffentlichen |
| `write_mtu_char` | `false` | Char 09 (MTU) schreiben; die ZeroLogs-App tut das nicht |
| `on_packet` | – | Automation mit `type` (uint16) und `payload` (`std::vector<uint8_t>`) für jedes empfangene Paket |

## Sensor-Plattformen

`sensor`, `binary_sensor` und `text_sensor` mit `platform: zero_ble` und `zero_ble_id`. Die verfügbaren
Schlüssel stehen in `zero_srf/components/zero_ble/sensor.py`, `binary_sensor.py`, `text_sensor.py`;
eine vollständige Verwendung zeigt `zero-srf.yaml`.

## Methoden für Lambdas

| Aufruf | Wirkung |
|---|---|
| `id(zero).set_enabled(bool)` | Verbindung erlauben/trennen |
| `id(zero).set_learn_mode(bool)` | Kopplungsmodus |
| `id(zero).submit_passkey(std::string)` | Pairing-Code |
| `id(zero).confirm_numeric_comparison(bool)` | Vergleichscode bestätigen (`true`) oder ablehnen |
| `id(zero).request_packet(uint16_t)` | ein Lese-Paket aus der Allow-List anfordern |
| `id(zero).probe_all()` | alle Lese-Pakete anfordern |
| `id(zero).set_extended_polling(bool)` | Ladekonfig + Reichweitenfaktoren mit abfragen |
| `id(zero).set_range_route(i)` / `set_range_ride_style(i)` / `set_range_temperature(i)` / `set_range_terrain(i)` | Reichweiten-Einstellungen als Index, in der Reihenfolge der Selects in `zero-srf.yaml` (z. B. Strecke 0 = City … 4 = City/Freeway) |
| `id(zero).set_hex_dump(bool)` | Hex-Dump ein/aus |
| `id(zero).reconnect()` / `remove_bond()` / `forget_bike()` | siehe [ENTITIES](ENTITIES.de.md#bedienung) |
| `get_link_state()`, `is_ready()`, `has_data()`, `get_soc()`, `get_range_km()`, `is_charging()`, `is_plugged_in()`, `is_learn_mode()` | Zustand abfragen |
