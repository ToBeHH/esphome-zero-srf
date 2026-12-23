# Zero SR/F BLE Bridge für ESPHome / Home Assistant

🇬🇧 [English](README.md) · 🇩🇪 Deutsch

ESPHome-Komponente und Gerätekonfiguration, mit der ein **ESP32** (z. B. D1 Mini ESP32) per **Bluetooth Low
Energy** eine **Zero Motorcycles Gen3** (SR/F, SR/S ab MY2020, SR ab 2022, DSR/X ab 2023, S/DS/DSR ab 2024 –
„Cypher III“) ausliest und die Werte über die native ESPHome-API an **Home Assistant** liefert.

Gedacht für die Garage: Der ESP hängt am Dauerstrom. Sobald das Bike in Reichweite ist und sein Bluetooth
aktiv ist (Zündung an oder Laden), verbindet er sich, liest Ladestand und weitere Werte und hält die
Verbindung, solange geladen wird. Eine optionale WS2812-LED zeigt den Zustand an.

> **KI-Transparenzhinweis (EU AI Act, Verordnung (EU) 2024/1689):** Dieses Repository – Code und
> Dokumentation – wurde überwiegend mithilfe von KI erstellt. Es wurde von einem erfahrenen Softwareentwickler
> gründlich geprüft.

> **Status: experimentell.** Transport, Framing und CRC sind gegen Referenzen getestet, Verbindungsaufbau
> und Pairing laufen an einer SR/F MY2024. Mehrere Paket-Layouts stammen aus Fremdquellen und sind nur
> teilweise am Bike verifiziert – siehe [docs/PROTOCOL.de.md](docs/PROTOCOL.de.md).

## Funktionen

* Ladestand (auch > 100 % mit *Extended Range Charging*), Ladestecker, Lädt, Ladeleistung, Akkuleistung,
  Restladezeit,
  Ladeziel, Kilometerstand, Fahrbereit, VIN, Modell, Protokollversion
* Geschätzte Restreichweite, berechnet wie in der Zero-App (Strecke, Fahrstil, Temperatur, Gelände in Home
  Assistant wählbar)
* Pairing mit Passkey direkt aus Home Assistant (Textfeld „Pairing code“), Lernmodus für die Bike-Adresse
* **Nur Lese-Anfragen** aus einer festen Allow-List – das Bike wird nie umkonfiguriert
* Letzte Werte bleiben über ESP-Neustarts erhalten (Flash)
* Optionale Status-LED (WS2812) mit Farbcodes für Verbindung, Pairing, Laden, Fehler, niedrigen Ladestand
  ([Anschluss](docs/WIRING.de.md))
* Umfangreiche Diagnose: GATT-Dump, Hex-Dump, Rohpakete als HA-Event, Paketstatistik, CRC-/Resync-Zähler
* Kein MQTT, kein Web-Interface, API und OTA verschlüsselt

## Schnellstart

1. Dateien nach `/config/esphome/` kopieren (`zero-srf.yaml` + Ordner `zero_srf/`)
2. Secrets anlegen (Vorlage: [`secrets.yaml.example`](secrets.yaml.example))
3. Im ESPHome Device Builder `zero-srf` → *Install* (erstes Mal per USB)
4. In Home Assistant die entdeckte ESPHome-Integration hinzufügen
5. Kopplungsmodus („Learn mode“) einschalten, am Bike Pairing starten, Code in „Pairing code“ eintippen

Ausführlich: **[docs/INSTALLATION.de.md](docs/INSTALLATION.de.md)** und **[docs/PAIRING.de.md](docs/PAIRING.de.md)**.

> ⚠️ Die Zero kann **nur ein gekoppeltes Gerät** halten (steht im Handbuch und ist am Bike bestätigt). Wer den
> ESP koppelt, muss die Zero-App/ZeroNavBridge auf dem Handy danach neu koppeln.

## Dokumentation

| Dokument | Inhalt |
|---|---|
| [docs/INSTALLATION.de.md](docs/INSTALLATION.de.md) | Hardware, Secrets, Flashen, Aufnahme in HA, Updates |
| [docs/WIRING.de.md](docs/WIRING.de.md) | Anschluss der optionalen Status-LED, mit Schaltplan |
| [docs/PAIRING.de.md](docs/PAIRING.de.md) | Kopplungsablauf, Pairing-Slot, Automation für die Code-Eingabe per Push |
| [docs/ENTITIES.de.md](docs/ENTITIES.de.md) | Alle Entitäten, LED-Farben, Bedeutung der Werte |
| [docs/DEBUGGING.de.md](docs/DEBUGGING.de.md) | Logs, Debug-Schalter, Fehlerbilder, was man für einen Bug-Report braucht |
| [docs/PROTOCOL.de.md](docs/PROTOCOL.de.md) | Was über das Gen3-BLE-Protokoll bekannt ist und was nicht |
| [docs/CONFIGURATION.de.md](docs/CONFIGURATION.de.md) | Alle Optionen der Komponente `zero_ble` |
| [SECURITY.de.md](SECURITY.de.md) | Sicherheitsmodell und Meldung von Schwachstellen |
| [CHANGELOG.md](CHANGELOG.md) | Versionen (nur Englisch) |

Maßgeblich sind die englischen Versionen. Namen von Entitäten und Log-Meldungen sind englisch.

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
.github/                             CI (Unit-Test, ESPHome-Config-Check, Firmware-Build), Issue-Vorlagen
```

## Voraussetzungen

* ESPHome ≥ 2026.11 (ESP-IDF-Framework), Home Assistant mit ESPHome-Integration
* ESP32 mit Bluetooth (getestet: D1 Mini ESP32 / ESP32-D0WD-V3). ESP32-S3/C3 sollten gehen, sind aber
  ungetestet; dann `board` und ggf. `led_pin` anpassen.
* Zero mit Gen3-Elektronik und Bluetooth. Gen2-Bikes (bis MY2019, Classic SPP) werden **nicht** unterstützt.
* Optional: eine WS2812B-LED als Statusanzeige. Ohne sie funktioniert alles, es fehlt nur die optische Anzeige
  ([Anschluss](docs/WIRING.de.md)).

## Mitmachen

**Beiträge sind sehr willkommen!** Code, Dokumentation, Testergebnisse oder einfach ein Hex-Dump – alles hilft.

### Was am meisten hilft

* **Hex-Dumps unbekannter Pakete** (z. B. Typ 6, 10–13, 16, 18, 32) und von Typ 23, um die
  Reichweitenfaktoren an weiteren Bikes zu bestätigen. Siehe [Rohdaten für unbekannte Pakete](docs/DEBUGGING.de.md#rohdaten-für-unbekannte-pakete) und
  die Issue-Vorlage *Packet layout / raw data*.
* **Rückmeldungen von anderen Bikes** (Modell, Modelljahr, Firmware) und anderen ESP32-Boards – ob es
  funktioniert oder nicht
* **Antworten auf die [offenen Punkte](docs/PROTOCOL.de.md#offene-punkte)** und Prüfungen von Angaben, die
  bisher nur aus Quellen stammen
* Fehlerberichte (Issue-Vorlage *Bug report*), Korrekturen, neue Funktionen und bessere Dokumentation

### Pull Requests

1. Bei größeren Änderungen bitte zuerst ein Issue öffnen, damit wir das Vorgehen abstimmen können.
2. Repository forken, Branch anlegen und einen Pull Request gegen `main` öffnen.
3. Dieselben Prüfungen wie die CI ausführen; sie führt alle bei jedem Pull Request aus. ESPHome braucht eine
   `secrets.yaml`: [`secrets.yaml.example`](secrets.yaml.example) kopieren und einen selbst erzeugten
   API-Schlüssel eintragen.
   ```bash
   (cd zero_srf/test && g++ -std=c++17 -Wall -Wextra -Werror -I../components/zero_ble test_protocol.cpp -o test_protocol && ./test_protocol)
   esphome config zero-srf.yaml
   esphome compile zero-srf.yaml
   ```
4. Im Pull Request angeben, was getestet wurde, und mit welchem Bike und Board.

### Richtlinien

* Code, Kommentare, Log-Meldungen und Dokumentation auf **Englisch**. Wird ein Dokument mit deutscher Fassung
  (`*.de.md`) geändert, bitte auch diese anpassen. Wer kein Deutsch spricht, vermerkt das einfach im Pull
  Request.
* Beim Hinzufügen oder Ändern eines Decoders einen Testfall in `zero_srf/test/test_protocol.cpp` ergänzen.
* Die Komponente **liest nur**: Sie sendet ausschließlich Lese-Anfragen aus einer Allow-List (siehe
  [SECURITY.de.md](SECURITY.de.md)). Änderungen daran bitte vorher in einem Issue besprechen.
* VIN, Bike-MAC, GPS-Koordinaten, WLAN-Passwort und API-Schlüssel **niemals** in Issues, Pull Requests oder
  Logs veröffentlichen.
* Schwachstellen vertraulich melden, wie in [SECURITY.de.md](SECURITY.de.md) beschrieben.
* Beiträge stehen unter der [MIT-Lizenz](LICENSE).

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
