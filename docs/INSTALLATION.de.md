# Installation

🇬🇧 [English](INSTALLATION.md) · 🇩🇪 Deutsch

## 1. Hardware

| Teil | Hinweis |
|---|---|
| ESP32 | D1 Mini ESP32 (WROOM-32). Andere ESP32 mit Bluetooth gehen, `board` anpassen |
| Versorgung | 5-V-Netzteil, Dauerstrom |
| LED (optional) | 1× WS2812/WS2812B als Statusanzeige. Ohne sie funktioniert alles, siehe [WIRING.de.md](WIRING.de.md) |

**Platzierung:** Bluetooth reicht in der Garage nur wenige Meter, Metall und Wände dämpfen stark. Den ESP
möglichst mit Sichtverbindung zum Dash/Tank montieren. Der Sensor **„Bike RSSI“** hilft beim Ausrichten:
besser als −80 dBm ist gut, unter −90 dBm wird es instabil. Notfalls ein ESP32 mit externer Antenne
(z. B. WROOM-32U) verwenden.

## 2. Dateien nach Home Assistant kopieren

Ziel ist der ESPHome-Ordner, meist `/config/esphome/` (je nach Installation auch `/homeassistant/esphome/`).

```
/config/esphome/
├── zero-srf.yaml
├── secrets.yaml           ← existiert meist schon, Einträge ergänzen
└── zero_srf/
    └── components/zero_ble/...
```

Wege dorthin:

* **Samba/File-Editor-App:** Ordner `zero_srf` und `zero-srf.yaml` hineinkopieren.
* **SSH:** `tools/deploy-to-ha.sh` (erwartet einen SSH-Alias `ha` in `~/.ssh/config`).
* **Git als External Component:** Statt des lokalen Ordners kann die Komponente auch direkt aus dem
  Repository geladen werden:
  ```yaml
  external_components:
    - source: github://ToBeHH/esphome-zero-srf@v0.6.0
      components: [zero_ble]
      refresh: 1d
  ```
  Dafür muss `zero_srf/components` im Repo unter `components/` liegen oder `path:` angegeben werden:
  ```yaml
    - source:
        type: git
        url: https://github.com/ToBeHH/esphome-zero-srf
        ref: v0.6.0
        path: zero_srf/components
      components: [zero_ble]
  ```
  `v0.6.0` legt das aktuelle Release fest; mit `main` folgt man dem neuesten Stand.

> macOS: Beim Kopieren per Finder/Samba entstehen `._*`-Dateien. Diese brechen den ESPHome-Build
> (`._zero_ble.cpp`). Vorher löschen oder `COPYFILE_DISABLE=1` verwenden (macht das Deploy-Skript).

## 3. Secrets

In `/config/esphome/secrets.yaml` ergänzen (Vorlage: `secrets.yaml.example`):

```yaml
wifi_ssid: "MeinWLAN"
wifi_password: "..."
zero_srf_ap_password: "..."     # Fallback-Hotspot, mind. 8 Zeichen
zero_srf_api_key: "..."         # 32 Byte Base64: openssl rand -base64 32
```

Der API-Schlüssel verschlüsselt die Verbindung zu Home Assistant **und** die OTA-Updates
(`ota: encryption: {}`).

## 4. Anpassen

Oben in `zero-srf.yaml` unter `substitutions`:

| Wert | Standard | Bedeutung |
|---|---|---|
| `name` / `friendly_name` | `zero-srf` / `Zero SRF` | Hostname und Gerätename in HA |
| `led_pin` | `GPIO16` | Datenpin der WS2812 |
| `led_brightness` | `0.45` | Helligkeit der Status-LED |
| `led_low_soc` | `20` | unter diesem Ladestand (ohne Ladestecker) leuchtet die LED orange |
| `poll_interval` | `5s` | Abfrageintervall bei bestehender Verbindung |
| `bike_mac` | – | optional feste Bike-Adresse (sonst Lernmodus, siehe [PAIRING](PAIRING.de.md)) |

Weitere Optionen der Komponente: [CONFIGURATION.de.md](CONFIGURATION.de.md).

## 5. Flashen

1. ESPHome Device Builder → `zero-srf` → **Install**.
2. Erstes Mal: *Plug into this computer* (USB, im Browser) oder *Manual download* und mit
   [web.esphome.io](https://web.esphome.io) flashen.
3. Danach laufen Updates verschlüsselt per WLAN (*Wirelessly*).

Der erste Build dauert mit ESP-IDF einige Minuten (Bluetooth-Stack). Flash-Belegung ca. 73 %, RAM ca. 57 %.

## 6. In Home Assistant aufnehmen

Einstellungen → Geräte & Dienste. Unter **Entdeckt** erscheint *ESPHome: zero-srf* → **Hinzufügen**.
Wenn nach einem Schlüssel gefragt wird: den Wert von `zero_srf_api_key` eingeben.
Falls nichts entdeckt wird: *Integration hinzufügen* → ESPHome → Host = IP des ESP, Port `6053`.

Danach findest du alle Entitäten unter Geräte & Dienste → ESPHome → **Zero SRF**. Ein Bereich (z. B.
„Garage“) lässt sich am Gerät zuweisen; die Entity-IDs bekommen dann ggf. den Bereich als Präfix.

## 7. Kein Web-Interface

Die Konfiguration enthält bewusst **keinen** `web_server`. Er wäre im LAN ohne Passwort und unverschlüsselt
erreichbar. Logs gibt es über die verschlüsselte API (Device Builder → *Logs*) und
`esphome logs zero-srf.yaml`.

Nur wenn der ESP kein WLAN findet, öffnet er nach ca. einer Minute den Hotspot **„zero-srf Fallback“**
(Passwort `zero_srf_ap_password`). Darüber stellt `captive_portal` eine Seite zum Eintragen des WLANs und
für ein Firmware-Update bereit. Sobald das WLAN wieder geht, ist auch diese Seite weg.

Wer das Web-Interface trotzdem zum Debuggen braucht, kann es vorübergehend ergänzen:
```yaml
web_server:
  port: 80
  version: 3
  ota: false
  auth:
    username: admin
    password: !secret zero_srf_web_password
```

## 8. Updates

Neue Version kopieren (gleiche Wege wie oben), dann *Install → Wirelessly*. Die Kopplung mit dem Bike bleibt
erhalten (Bonds liegen im NVS des ESP). Gespeicherte Werte ebenfalls.

## 9. Weiter

→ [PAIRING.de.md](PAIRING.de.md)
