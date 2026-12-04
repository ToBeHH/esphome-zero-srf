# Zero Gen3 – Bluetooth-Protokoll

🇬🇧 [English](PROTOCOL.md) · 🇩🇪 Deutsch

Zusammenfassung dessen, was diese Komponente verwendet, mit Quelle und Prüfstand.
**V** = am eigenen Bike (SR/F MY2024) verifiziert, **T** = per Unit-Test gegen eine Referenz geprüft,
**Q** = nur aus Quellen übernommen.

## Funk und GATT

| Thema | Stand | Quelle | |
|---|---|---|---|
| Funk | BLE (nicht Classic SPP wie Gen2) | ZeroLogs | V |
| Name | `ZERO_` + Nummer (Großbuchstaben), öffentliche Adresse mit Telit-OUI `00:80:25` | Android-HCI-Log | V |
| Pairing | Legacy-Pairing (kein LE Secure Connections), Passkey: Dash zeigt 6 Ziffern, Gegenüber gibt ein | HCI-Log, Handbuch | V |
| Pairing-Slot | Das Bike hält nur eine Kopplung gleichzeitig | Handbuch, Test am Bike | V |
| Service | `0xFEFB` (Telit/Stollmann *Terminal I/O*) | ZeroBLE, ZeroLogs | V |
| Characteristics | `0000000x-0000-1000-8000-008025000000`: **01** TX (write w/o resp), **02** RX (notify), **03** Credits an Bike (write), **04** Credits vom Bike (indicate), **09** MTU RX (write), **0A** MTU TX (indicate) | ZeroBLE `Connection.kt` | V |
| ATT-MTU | Handy fragt 247 an, Bike antwortet **158** | HCI-Log | V |
| Setup-Reihenfolge (ZeroLogs-App) | MTU → CCCD 0A → CCCD 04 → CCCD 02 → Credits auf 03. **Char 09 wird nicht geschrieben** | HCI-Log | V |
| Verschlüsselung | CCCD-Writes ohne Verschlüsselung werden abgelehnt (Insufficient Authentication) | ZeroLogs | Q |

## Flusskontrolle (Terminal I/O)

Credit-basiert. Jede Seite gewährt der anderen Credits (1 Byte über Char 03 bzw. 04). Jede Notification auf 02
verbraucht einen Credit des ESP, jeder Write auf 01 einen Credit des Bikes. Die Komponente gewährt
`initial_credits` und füllt wieder auf diesen Wert auf, sobald höchstens ein Viertel übrig ist.

## Frame-Format

```
F1 F2 F4 F8 | u32 Blöcke | u16 Typ | u16 Zähler | Payload (auf 4 Byte aufgefüllt) | u32 CRC | F8 F4 F2 F1
```

* Little Endian. „Blöcke“ = Payload-Länge / 4.
* CRC: Standard-CRC-32 (zlib) über Start-Marker bis Ende der Payload. **T** gegen das ZeroLogs-Beispiel
  `f1f2f4f8 00000000 0100 0000 bd9067f9 f8f4f2f1` (Anfrage Typ 1).
* Lese-Anfrage = Frame mit leerer Payload und dem gewünschten Typ. Zähler 0.
* Ein Frame kann über mehrere Notifications verteilt sein; der Parser setzt sie zusammen und
  synchronisiert bei Müll auf den Start-Marker neu (Zähler „Resyncs“).

## Pakettypen

| Typ | Name | Richtung | Decoder | Stand |
|---|---|---|---|---|
| 1 | ProtocolVersion | lesen | Major/Minor/Patch | Q (ZeroNavBridge verlangt Major ≥ 29) |
| 3 | Status | lesen | ja, siehe unten | V (VIN, Modell, SoC, Laden plausibel) |
| 4 | PowerPack | lesen | – | bei Gen3 nicht implementiert: das Bike antwortet mit Typ 2 (RESEND) ohne Inhalt (nur Gen2) |
| 5 | BatteryStatus | lesen | – | bei Gen3 nicht implementiert, wie Typ 4 |
| 6 | MainBoard | lesen | nur Hex | Layout unbekannt |
| 10–13 | DashStats, ControlUnits, ErrorCodes, FactoryModes | lesen | nur Hex | Layout unbekannt |
| 16, 18 | DisplayConfig, ModeConfig | lesen | nur Hex | Layout unbekannt |
| 22 | LiveData | lesen | ja | V (Odometer plausibel) |
| 23 | RangeEstimation | lesen | ja, siehe unten | V (SR/F 2024, Protokoll 29.0.0: dieselben Faktoren wie Firmware r30/r46) |
| 27 | ChargeConfig | lesen | ja | Q; die SR/F 2024 (Protokoll 29.0.0) antwortet nur mit Typ 2 (RESEND), siehe unten |
| 32 | FeatureConfig | lesen | nur Hex | Layout unbekannt |

Alle übrigen Typen (Schreiben von Modi, Ladeplan, Uhrzeit, Navigation, Firmware …) sind im Code
**nicht erreichbar**: `request_packet()` lehnt alles außerhalb dieser Liste ab.

### Typ 3 – Status (≥ 70 Byte)

| Offset | Länge | Inhalt |
|---|---|---|
| 0 | 18 | VIN (ASCII, nullterminiert) |
| 18 | 17 | Hersteller |
| 35 | 16 | Modell |
| 51, 52 | 1 | unbekannt (geloggt als `b51`, `b52`) |
| 53 | 1 | Ladestecker (≠ 0) |
| 54 | 1 | lädt (≠ 0) |
| 55 | 1 | SoC in % (mit Extended Range bis ca. 110) |
| 56 | 1 | unbekannt (`b56`) |
| 57 | 1 | fahrbereit (≠ 0) |
| 58–65 | 8 | **Passcode-ähnliches Feld – wird maskiert** |
| 66 | 2 | Ladeleistung, s16 × 100 W |
| 68 | 2 | Restladezeit in min |

### Typ 22 – LiveData (≥ 39 Byte)

| Offset | Typ | Inhalt |
|---|---|---|
| 0 | u32 | Odometer × 100 m |
| 4 | s32 | verbrauchte Energie (Skala unklar) |
| 8 | s16 | Verbrauch (Skala unklar) |
| 10 | s16 | Geschwindigkeit km/h × 100 |
| 12 | s32 | Neigung ° × 10 (links negativ) |
| 16 | s16 | Akkuleistung in **ganzen kW**, Summe über alle Packs (Vorzeichen beim Laden noch unbekannt) |
| 18, 22, 26 | s32 | Drehmoment, Rekuperation, Rekuperation Bremse (Skala unklar) |
| 30, 34 | s32 | Längen-, Breitengrad in rad × 1e8 |
| 38 | u8 | SoC % |

### Typ 23 – RangeEstimation (15 Byte)

Kein Reichweiten-Messwert, sondern 15 feste Faktoren aus der MBB-Firmware (gleich in Firmware r30 und r46):
`B3 6D 87 5A 78 64 5A 50 64 5A 5A 5F 64 64 5A`

Eine SR/F 2024 mit Protokoll 29.0.0 sendet genau diese Bytes, gefolgt von einem Füllbyte `FF` (16 Byte im
Frame).

| Byte | Inhalt |
|---|---|
| 0–4 | Streckenreichweite in Meilen: City 179, Highway 109, City/Highway 135, Freeway 90, City/Freeway 120 |
| 5–7 | Kapazität neu / mittel / alt: 100 / 90 / 80 % |
| 8–9 | Fahrstil zurückhaltend / sportlich: 100 / 90 % |
| 10–12 | Temperatur kalt / mild / warm: 90 / 95 / 100 % |
| 13–14 | Gelände flach / hügelig: 100 / 90 % |

Die App berechnet die Reichweite selbst:
`Reichweite = SoC/100 × route × cap_new/100 × ride_style/100 × temp/100 × terrain/100`.
Strecke, Fahrstil, Temperatur und Gelände sind App-Einstellungen; verwendet wird nur `cap_new`. Der ESP rechnet
genauso (Sensor „Range“, siehe [ENTITIES.de.md](ENTITIES.de.md#reichweite)). Die Einheit Meilen ist aus Zeros
veröffentlichten Reichweitenangaben abgeleitet, zu denen diese Werte passen.

### Typ 27 – ChargeConfig (≥ 6 Byte)

`[0]` aktiv · `[1]` Lagermodus · `[2]` Ladeziel % · `[3]` Overcharge · `[4]` wiederkehrend · `[5]` Override

Eine SR/F 2024 mit Protokoll 29.0.0 kennt diesen Typ nicht: Sie beantwortet jede Anfrage mit Typ 2 (RESEND)
ohne Inhalt, wie bei Typ 4/5. Nach der Anfrage und zwei Wiederholungen gibt der ESP auf (Ereignis „Bike keeps
requesting a resend for type 27 - giving up …“) und lässt den Typ bis zur nächsten Verbindung aus dem
Abfragezyklus weg. „Charge target“ und „Charge configuration“ bleiben dann leer. Das gilt genauso für jeden
anderen abgefragten Typ, den das Bike ablehnt.

## Offene Punkte

* ~~Getrennte Werte für Hauptakku und Power Tank~~ – über BLE nicht verfügbar, nur auf dem CAN-Bus
  ([#2](https://github.com/ToBeHH/esphome-zero-srf/issues/2))
* Bedeutung von `b51`, `b52`, `b56` im Statuspaket
* Skalierung der „(raw)“-Werte in LiveData
* ~~Ob die SR/F 2024 dieselben RangeEstimation-Faktoren (23) sendet wie Firmware r30/r46~~ – ja, identisch
* Welche Bikes/Firmwarestände Typ 27 (ChargeConfig) noch beantworten; die SR/F 2024 mit Protokoll 29.0.0
  nicht
* Vorzeichen der Akkuleistung in LiveData (Laden vs. Fahren)

Beiträge mit Hex-Dumps sind willkommen, siehe [DEBUGGING.de.md](DEBUGGING.de.md#rohdaten-für-unbekannte-pakete).

## Quellen

* [Belkaar/ZeroBLE](https://github.com/Belkaar/ZeroBLE) (`Connection.kt`, `BasePacket.kt`, `StatusPacket.kt`, `LiveDataPacket.kt`, `ChargeConfigPacket.kt`)
* [zerologs.bike/learn/bluetooth-protocol](https://zerologs.bike/learn/bluetooth-protocol)
* [zerologs.bike/learn/gen3-log-format](https://zerologs.bike/learn/gen3-log-format)
* Telit Terminal I/O Profile Specification
* CVE-2026-1354 / ICSA-26-111-06 (erzwungenes Pairing bis Firmware 44)
