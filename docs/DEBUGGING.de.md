# Debugging

🇬🇧 [English](DEBUGGING.md) · 🇩🇪 Deutsch

## Wo die Logs sind

| Weg | Befehl / Ort |
|---|---|
| ESPHome Device Builder | Gerät `zero-srf` → **Logs** → *Wirelessly* |
| Kommandozeile | `esphome logs zero-srf.yaml --device <IP>` |
| Mitschnitt in Datei | `tools/capture-log.sh <IP> [Sekunden]` → `zero-srf-<Zeitstempel>.log` |
| USB (Bootlog, Absturz) | `esphome logs zero-srf.yaml --device /dev/ttyUSB0` |

Die Komponente loggt unter dem Tag **`zero_ble`** auf Stufe DEBUG. `esp32_ble_client` und `ble_client` ebenfalls auf DEBUG, der Rest auf INFO, damit das
Log lesbar bleibt (`logger: logs:` in `zero-srf.yaml`).

Es gibt kein Web-Interface – Logs laufen ausschließlich über die verschlüsselte API.

## Debug-Schalter in Home Assistant

| Entität | Wann einschalten |
|---|---|
| **Debug Hex dump in log** | Werte fehlen/sind falsch, neue Paketlayouts untersuchen. Jeder Frame (TX und RX) komplett als Hex |
| **Debug Raw packets as HA event** | Daten über längere Zeit in HA sammeln. Entwicklerwerkzeuge → Ereignisse → `esphome.zero_srf_packet` abonnieren |
| **Debug Packet type** + **Debug Request packet type** | gezielt ein Paket anfordern (z. B. 6 MainBoard, 23 RangeEstimation) |
| **Debug Request all read packets** | einmal alle bekannten Lese-Typen anfordern |
| **Extended polling (charge target, range)** | Ladeziel (27) und Reichweite (23) zyklisch mitlesen |

Die Debug-Sensoren (Frames OK, CRC errors, Resyncs, Credits, Connections, Bonds, Heap, Packet statistics)
zeigen den Zustand ohne Log. Sie sind als *Diagnose* kategorisiert und teils standardmäßig deaktiviert.

## Ablauf einer erfolgreichen Verbindung im Log

```
[zero_ble] Bike found: 00:80:25:xx:xx:xx 'ZERO_xxxxx' (RSSI -71) - address saved, connecting...   (Kopplungsmodus)
[zero_ble] ATT MTU 158 -> TX chunk ...
[zero_ble] ---- GATT dump ... ----                        (nur bei der ersten Verbindung)
[zero_ble] Link encrypted (auth_mode 0x.., stored bonds: 1)   (beim ersten Mal vorher Passkey-Anfrage)
[zero_ble] GATT op ... subscribe MTU TX (0A) / Remote Credits (04) / UART RX (02), grant initial credits (03)
[zero_ble] Terminal I/O ready (ATT MTU 158, chunk ..., credits local 32 / remote ...)
[zero_ble] >> Request type 1 (ProtocolVersion) ...
[zero_ble] << Packet type 1 (ProtocolVersion), counter 0, payload .. bytes
[zero_ble] Status: SoC 75 %, plugged in YES, charging YES, ready NO, charge power 3300 W, time remaining 95 min [b51=.. b52=.. b56=..]
```

## Typische Fehlerbilder

| Meldung / Symptom | Ursache | Abhilfe |
|---|---|---|
| „BLE status“ bleibt „Searching for bike“ | Bike-Bluetooth aus (Zündung aus, nicht am Laden) oder außer Reichweite | Zündung an / Ladekabel stecken, „Bike RSSI“ prüfen, ESP näher montieren |
| „No bike paired“ | keine Adresse gespeichert | Kopplungsmodus ([PAIRING.de.md](PAIRING.de.md)) oder `bike_mac` setzen |
| Auth fail `0x06` / *ENC_FAIL* | Bike hat den Bond nicht mehr | **Delete bond**, neu koppeln |
| Pairing scheitert direkt | MITM wird nicht unterstützt | `security_level: no_mitm` |
| „Terminal I/O service 0xFEFB incomplete“ | anderer Dash/andere Firmware | GATT-Dump aus dem Log in ein Issue |
| CCCD … status `0x05`/`0x0F` | Verschlüsselung fehlt | Pairing wiederholen |
| „No response to type 3 … remote credits 0“ | Bike vergibt keine Sende-Credits | Log „GATT op …“ prüfen, ggf. `write_mtu_char: true` testen |
| CRC-Fehler mit „end marker comes BEFORE the CRC“ | Gen2-Layout statt Gen3 | Hex-Dump in ein Issue |
| „SoC … implausible“ | Wert > 120 % → Layout passt nicht | Hex-Dump in ein Issue |
| Verbindung bricht alle paar Minuten ab | Funkstrecke, WLAN-Koexistenz | RSSI prüfen, ESP umplatzieren; „Debug Free heap“ beobachten |
| ESP startet neu | Heap/Watchdog | Bootlog per USB, „Debug Largest heap block“ |

## Rohdaten für unbekannte Pakete

So entstehen brauchbare Daten, um z. B. die getrennten Akkuwerte (Typ 4/5) zu entschlüsseln:

1. Warten, bis **Bike connected** an ist.
2. **Debug Hex dump in log** einschalten, Log mitschneiden (`tools/capture-log.sh`).
3. **Debug Packet type** auf den gewünschten Typ, **Debug Request packet type** drücken. Je Typ 2–3 Mal.
4. Dasselbe bei **anderem Zustand** wiederholen (anderer Ladestand, laden/nicht laden, Zündung an/aus) –
   erst der Vergleich zeigt, welches Byte was bedeutet.
5. Den Ladestand aus der Zero-App/vom Dash zum selben Zeitpunkt notieren.

Das Passcode-Feld im Statuspaket wird immer maskiert (`mask_sensitive: true`). **Trotzdem vor dem
Veröffentlichen prüfen:** VIN, GPS-Koordinaten (LiveData Offset 30–37) und Bike-MAC unkenntlich machen.

## Bug-Report

Bitte die Vorlage unter *Issues → Bug report* verwenden. Benötigt werden:

* ESPHome-Version, Board, Version dieser Komponente (`project.version`)
* Bike-Modell, Modelljahr, Firmware (MBB/BMS) und Protokollversion (Sensor)
* Werte der Debug-Sensoren (Frames OK, CRC errors, Resyncs, Connections, Packet statistics)
* Log ab Verbindungsaufbau mit Hex-Dump, sensible Daten geschwärzt

## Unit-Test

Der Protokollteil (`zero_protocol.h`) hat keine ESPHome-Abhängigkeiten:

```bash
cd zero_srf/test
g++ -std=c++17 -Wall -Wextra -I../components/zero_ble test_protocol.cpp -o test_protocol && ./test_protocol
```

Bei jedem Pull Request und jedem Push auf `main` führt die CI (`.github/workflows/ci.yml`) den Test aus,
prüft `zero-srf.yaml` mit `esphome config` und baut die Firmware mit `esphome compile`.

## Bluetooth-Mitschnitt vom Handy (fortgeschritten)

Um die Kommunikation der offiziellen App mitzuschneiden (Android):

1. Entwickleroptionen → **Bluetooth HCI-Snoop-Log aktivieren** (auf „Aktiviert“, nicht „gefiltert“).
2. Bluetooth aus/an, Zero-App verbinden, gewünschte Ansicht öffnen.
3. Fehlerbericht erstellen (`adb bugreport`). Die Datei `FS/data/misc/bluetooth/logs/btsnoop_hci.log` darin
   mit Wireshark öffnen.

Samsung legt teils nur eine Zusammenfassung ohne Nutzdaten ab (`BTSNOOP_LOG_SUMMARY` im dumpstate). Dann
in den Samsung-Entwickleroptionen den Socket-Modus abschalten oder den Hex-Dump des ESP verwenden.
Ein Fehlerbericht enthält viele persönliche Daten – **nie komplett veröffentlichen**.
