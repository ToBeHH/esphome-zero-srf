# Debugging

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
| **Debug Hex-Dump im Log** | Werte fehlen/sind falsch, neue Paketlayouts untersuchen. Jeder Frame (TX und RX) komplett als Hex |
| **Debug Rohpakete als HA-Event** | Daten über längere Zeit in HA sammeln. Entwicklerwerkzeuge → Ereignisse → `esphome.zero_srf_packet` abonnieren |
| **Debug Pakettyp** + **abfragen** | gezielt ein Paket anfordern (z. B. 4 PowerPack, 5 BatteryStatus) |
| **Debug Alle Lese-Pakete abfragen** | einmal alle bekannten Lese-Typen anfordern |
| **Erweitertes Polling** | Ladeziel (27) und Reichweite (23) zyklisch mitlesen |

Die Debug-Sensoren (Frames OK, CRC-Fehler, Resyncs, Credits, Verbindungen, Bonds, Heap, Paketstatistik)
zeigen den Zustand ohne Log. Sie sind als *Diagnose* kategorisiert und teils standardmäßig deaktiviert.

## Ablauf einer erfolgreichen Verbindung im Log

```
[zero_ble] Bike gefunden: 00:80:25:xx:xx:xx 'ZERO_xxxxx' (RSSI -71) - Adresse gespeichert, verbinde...   (Kopplungsmodus)
[zero_ble] ATT-MTU 158 -> TX-Chunk ...
[zero_ble] GATT-Dump ...                                  (nur bei der ersten Verbindung)
[zero_ble] Link verschluesselt (auth_mode 0x.., Bonds gespeichert: 1)   (beim ersten Mal vorher Passkey-Anfrage)
[zero_ble] GATT-Op ... subscribe MTU TX (0A) / Credits (04) / RX (02), grant initial credits (03)
[zero_ble] Terminal I/O bereit (ATT-MTU 158, Chunk ..., Credits lokal 32 / remote ...)
[zero_ble] >> Anfrage Typ 1 (ProtocolVersion) ...
[zero_ble] << Paket Typ 1 (ProtocolVersion), Zaehler 0, Payload .. Bytes
[zero_ble] Status: SoC 75 %, Stecker YES, laedt YES, bereit NO, Ladeleistung 3300 W, Restzeit 95 min [b51=.. b52=.. b56=..]
```

## Typische Fehlerbilder

| Meldung / Symptom | Ursache | Abhilfe |
|---|---|---|
| BLE Status bleibt „Suche Bike“ | Bike-Bluetooth aus (Zündung aus, nicht am Laden) oder außer Reichweite | Zündung an / Ladekabel stecken, „Bike RSSI“ prüfen, ESP näher montieren |
| „Kein Bike gekoppelt“ | keine Adresse gespeichert | Kopplungsmodus (PAIRING.md) oder `bike_mac` setzen |
| Auth fail `0x06` / *ENC_FAIL* | Bike hat den Bond nicht mehr | **Bond löschen**, neu koppeln |
| Pairing scheitert direkt | MITM wird nicht unterstützt | `security_level: no_mitm` |
| „Service 0xFEFB unvollständig“ | anderer Dash/andere Firmware | GATT-Dump aus dem Log in ein Issue |
| CCCD … status `0x05`/`0x0F` | Verschlüsselung fehlt | Pairing wiederholen |
| „Keine Antwort auf Typ 3 … Remote-Credits 0“ | Bike vergibt keine Sende-Credits | Log „GATT-Op …“ prüfen, ggf. `write_mtu_char: true` testen |
| CRC-Fehler mit „Ende-Marker vor CRC“ | Gen2-Layout statt Gen3 | Hex-Dump in ein Issue |
| „SoC … unplausibel“ | Wert > 120 % → Layout passt nicht | Hex-Dump in ein Issue |
| Verbindung bricht alle paar Minuten ab | Funkstrecke, WLAN-Koexistenz | RSSI prüfen, ESP umplatzieren; „Debug Freier Heap“ beobachten |
| ESP startet neu | Heap/Watchdog | Bootlog per USB, „Debug Größter Heap-Block“ |

## Rohdaten für unbekannte Pakete

So entstehen brauchbare Daten, um z. B. die getrennten Akkuwerte (Typ 4/5) zu entschlüsseln:

1. Warten, bis **Bike verbunden** an ist.
2. **Debug Hex-Dump im Log** einschalten, Log mitschneiden (`tools/capture-log.sh`).
3. **Debug Pakettyp** auf den gewünschten Typ, **Debug Pakettyp abfragen** drücken. Je Typ 2–3 Mal.
4. Dasselbe bei **anderem Zustand** wiederholen (anderer Ladestand, laden/nicht laden, Zündung an/aus) –
   erst der Vergleich zeigt, welches Byte was bedeutet.
5. Den Ladestand aus der Zero-App/vom Dash zum selben Zeitpunkt notieren.

Das Passcode-Feld im Statuspaket wird immer maskiert (`mask_sensitive: true`). **Trotzdem vor dem
Veröffentlichen prüfen:** VIN, GPS-Koordinaten (LiveData Offset 30–37) und Bike-MAC unkenntlich machen.

## Bug-Report

Bitte die Vorlage unter *Issues → Fehler melden* verwenden. Benötigt werden:

* ESPHome-Version, Board, Version dieser Komponente (`project.version`)
* Bike-Modell, Modelljahr, Firmware (MBB/BMS) und Protokollversion (Sensor)
* Werte der Debug-Sensoren (Frames OK, CRC-Fehler, Resyncs, Verbindungen, Paketstatistik)
* Log ab Verbindungsaufbau mit Hex-Dump, sensible Daten geschwärzt

## Unit-Test

Der Protokollteil (`zero_protocol.h`) hat keine ESPHome-Abhängigkeiten:

```bash
cd zero_srf/test
g++ -std=c++17 -Wall -Wextra -I../components/zero_ble test_protocol.cpp -o test_protocol && ./test_protocol
```

Die CI (`.github/workflows/ci.yml`) führt den Test aus und prüft `zero-srf.yaml` mit `esphome config`.

## Bluetooth-Mitschnitt vom Handy (fortgeschritten)

Um die Kommunikation der offiziellen App mitzuschneiden (Android):

1. Entwickleroptionen → **Bluetooth HCI-Snoop-Log aktivieren** (auf „Aktiviert“, nicht „gefiltert“).
2. Bluetooth aus/an, Zero-App verbinden, gewünschte Ansicht öffnen.
3. Fehlerbericht erstellen (`adb bugreport`). Die Datei `FS/data/misc/bluetooth/logs/btsnoop_hci.log` darin
   mit Wireshark öffnen.

Samsung legt teils nur eine Zusammenfassung ohne Nutzdaten ab (`BTSNOOP_LOG_SUMMARY` im dumpstate). Dann
in den Samsung-Entwickleroptionen den Socket-Modus abschalten oder den Hex-Dump des ESP verwenden.
Ein Fehlerbericht enthält viele persönliche Daten – **nie komplett veröffentlichen**.
