# Zero SR/F BLE Bridge für ESPHome / Home Assistant

ESPHome-Komponente und Gerätekonfiguration, mit der ein **ESP32** (z. B. D1 Mini ESP32) per **Bluetooth Low
Energy** eine **Zero Motorcycles Gen3** (SR/F, SR/S ab MY2020, SR ab 2022, DSR/X ab 2023, S/DS/DSR ab 2024 –
„Cypher III“) ausliest und die Werte über die native ESPHome-API an **Home Assistant** liefert.

Gedacht für die Garage: Der ESP hängt am Dauerstrom. Sobald das Bike in Reichweite ist und sein Bluetooth
aktiv ist (Zündung an oder Laden), verbindet er sich, liest Ladestand und weitere Werte und hält die
Verbindung, solange geladen wird. Eine WS2812-LED zeigt den Zustand an.

> **Status: experimentell.** Transport, Framing und CRC sind gegen Referenzen getestet, Verbindungsaufbau
> und Pairing laufen an einer SR/F MY2024. Mehrere Paket-Layouts stammen aus Fremdquellen und sind nur
> teilweise am Bike verifiziert – siehe [docs/PROTOCOL.md](docs/PROTOCOL.md).

## Funktionen

* Ladestand (auch > 100 % mit *Extended Range Charging*), Ladestecker, Lädt, Ladeleistung, Restladezeit,
  Ladeziel, Kilometerstand, Fahrbereit, VIN, Modell, Protokollversion
* Pairing mit Passkey direkt aus Home Assistant (Textfeld „Pairing-Code“), Lernmodus für die Bike-Adresse
* **Nur Lese-Anfragen** aus einer festen Allow-List – das Bike wird nie umkonfiguriert
* Letzte Werte bleiben über ESP-Neustarts erhalten (Flash)
* Status-LED (WS2812) mit Farbcodes für Verbindung, Pairing, Laden, Fehler, niedrigen Ladestand
* Umfangreiche Diagnose: GATT-Dump, Hex-Dump, Rohpakete als HA-Event, Paketstatistik, CRC-/Resync-Zähler
* Kein MQTT, kein Web-Interface, API und OTA verschlüsselt

## Schnellstart

1. Dateien nach `/config/esphome/` kopieren (`zero-srf.yaml` + Ordner `zero_srf/`)
2. Secrets anlegen (Vorlage: [`secrets.yaml.example`](secrets.yaml.example))
3. Im ESPHome Device Builder `zero-srf` → *Install* (erstes Mal per USB)
4. In Home Assistant die entdeckte ESPHome-Integration hinzufügen
5. Kopplungsmodus einschalten, am Bike Pairing starten, Code in „Pairing-Code“ eintippen

Ausführlich: **[docs/INSTALLATION.md](docs/INSTALLATION.md)** und **[docs/PAIRING.md](docs/PAIRING.md)**.

> ⚠️ Die Zero kann laut Handbuch **nur ein gekoppeltes Gerät** halten. Wer den ESP koppelt, muss die
> Zero-App/ZeroNavBridge auf dem Handy danach neu koppeln.

## Dokumentation

| Dokument | Inhalt |
|---|---|
| [docs/INSTALLATION.md](docs/INSTALLATION.md) | Hardware, Secrets, Flashen, Aufnahme in HA, Updates |
| [docs/PAIRING.md](docs/PAIRING.md) | Kopplungsablauf, Pairing-Slot, Automation für die Code-Eingabe per Push |
| [docs/ENTITIES.md](docs/ENTITIES.md) | Alle Entitäten, LED-Farben, Bedeutung der Werte |
| [docs/DEBUGGING.md](docs/DEBUGGING.md) | Logs, Debug-Schalter, Fehlerbilder, was man für einen Bug-Report braucht |
| [docs/PROTOCOL.md](docs/PROTOCOL.md) | Was über das Gen3-BLE-Protokoll bekannt ist und was nicht |
| [docs/CONFIGURATION.md](docs/CONFIGURATION.md) | Alle Optionen der Komponente `zero_ble` |
| [SECURITY.md](SECURITY.md) | Sicherheitsmodell und Meldung von Schwachstellen |
| [CHANGELOG.md](CHANGELOG.md) | Versionen |

## Aufbau des Repositorys

```
zero-srf.yaml                        ESPHome-Gerätekonfiguration (Beispiel, anpassbar über substitutions)
secrets.yaml.example                 Vorlage für /config/esphome/secrets.yaml
zero_srf/components/zero_ble/        ESPHome External Component (C++/Python)
  zero_protocol.h                    Framing, CRC, Decoder – ohne ESPHome-Abhängigkeiten, host-testbar
  zero_ble.h / zero_ble.cpp          BLE-Client: Pairing, Terminal-I/O-Credits, Polling, Diagnose
  __init__.py, sensor.py, ...        ESPHome-Codegen und Schema
zero_srf/test/test_protocol.cpp      Host-Unit-Test für das Protokoll
examples/home-assistant/             Automationen und Dashboard-Karte
tools/                               Deploy-Skript, Log-Mitschnitt
docs/                                Dokumentation
.github/                             CI (Unit-Test + ESPHome-Config-Check), Issue-Vorlage
```

## Voraussetzungen

* ESPHome ≥ 2026.11 (ESP-IDF-Framework), Home Assistant mit ESPHome-Integration
* ESP32 mit Bluetooth (getestet: D1 Mini ESP32 / ESP32-D0WD-V3). ESP32-S3/C3 sollten gehen, sind aber
  ungetestet; dann `board` und ggf. `led_pin` anpassen.
* Zero mit Gen3-Elektronik und Bluetooth. Gen2-Bikes (bis MY2019, Classic SPP) werden **nicht** unterstützt.

## Danksagung und Quellen

* [Belkaar/ZeroBLE](https://github.com/Belkaar/ZeroBLE) – Android-Bibliothek, Grundlage der Paket-Layouts
* [zerologs.bike – Bluetooth-Protokoll](https://zerologs.bike/learn/bluetooth-protocol)
* [simenhw/zero_esp32_protocol_explorer](https://github.com/simenhw/zero_esp32_protocol_explorer) (Gen2)
* [Unofficial Zero Manual](https://zeromanual.com)

## Haftungsausschluss

Kein offizielles Projekt von Zero Motorcycles. Nutzung auf eigene Verantwortung. Die Komponente sendet nur
Lese-Anfragen; trotzdem gilt: Bluetooth-Kopplung und Firmware-Stände des Bikes liegen in deiner Verantwortung.
Das Bike sollte eine aktuelle Firmware haben (MBB ≥ 45, siehe CVE-2026-1354).

## Lizenz

[MIT](LICENSE)
