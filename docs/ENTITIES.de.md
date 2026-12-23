# Entitäten

🇬🇧 [English](ENTITIES.md) · 🇩🇪 Deutsch

Entity-IDs entstehen aus dem Gerätenamen (`Zero SRF`) und dem Entitätsnamen, z. B.
`sensor.zero_srf_battery`. Ist am Gerät ein Bereich gesetzt, kann er als Präfix dazukommen
(`sensor.garage_zero_srf_battery`).

Werte bleiben in HA stehen, wenn das Bike weg ist. **„Bike connected“** zeigt, ob sie aktuell sind.
Batterie, Kilometerstand, Ladeziel, VIN und Modell speichert der ESP zusätzlich im Flash (höchstens alle
5 min und beim Trennen), damit sie nach einem ESP-Neustart sofort wieder da sind.

## Hauptwerte

| Entität | Einheit | Quelle | Bedeutung |
|---|---|---|---|
| Battery | % | Status (Typ 3) | Ladestand des Gesamtsystems. Mit *Extended Range Charging* (Cypher-Store-Upgrade) bis ca. 110 % |
| Charging | an/aus | Status | Ladevorgang läuft |
| Plugged in | an/aus | Status | Ladekabel steckt, auch wenn gerade nicht geladen wird. Wie alle Werte der zuletzt vom Bike gemeldete Stand |
| Charge power | W | Status | vom Bike gemeldete Ladeleistung (Auflösung 100 W) |
| Battery power | kW | LiveData (Typ 22) | Leistung in die oder aus der Batterie in **ganzen kW**, **beim Laden negativ**. Grob: bei 2,1 kW Ladeleistung wechselt der Wert zwischen −1 und −2 |
| Charge time remaining | min | Status | vom Bike geschätzte Zeit bis zum **Ladeziel** – derselbe Wert wie in der Zero-App |
| Range | km | berechnet | geschätzte Restreichweite, aus dem Ladestand berechnet wie in der Zero-App (siehe [Reichweite](#reichweite)) |
| Charge target | % | Ladekonfig (Typ 21) | eingestelltes Ladeziel; nur mit Schalter **„Extended polling“** |
| Charge configuration | Text | Ladekonfig | Rohwerte (aktiv, Lagermodus, Ziel, Overcharge, wiederkehrend, Override) |
| Odometer | km | LiveData (Typ 22) | Odometer |
| Ready to ride | an/aus | Status | Bike ist eingeschaltet/fahrbereit (Byte aus ZeroBLE, Bedeutung noch nicht am Bike bestätigt) |
| Speed, Lean angle | km/h, ° | LiveData | nur sinnvoll während der Fahrt (Verbindung reißt dann meist ab) |
| Latitude/Longitude | ° | LiveData | GPS des Dash, standardmäßig deaktiviert |
| VIN, Model, Protocol version | Text | Status / Typ 1 | Stammdaten |
| Bike connected | an/aus | ESP | BLE-Verbindung steht und Terminal I/O ist bereit |
| Bike RSSI | dBm | Advertisements | Signalstärke, zum Platzieren des ESP |
| BLE status | Text | ESP | Disabled, No bike paired, Searching for bike, Connecting, GATT discovery, Encrypting/pairing, Waiting for pairing code, Terminal I/O setup, Connected, Error |
| Last event | Text | ESP | letzte wichtige Meldung (Pairing, Laden begonnen/beendet, Fehler) |

Werte mit **„(raw)“** (Energie verbraucht, Verbrauch, Drehmoment, Rekuperation) haben eine
unbestätigte Skalierung. Sie sind standardmäßig deaktiviert und dienen dem Reverse Engineering.

### Reichweite

Das Bike sendet über BLE keine Reichweite. Die Zero-App berechnet sie aus dem Ladestand und festen Faktoren
aus der Firmware des Bikes (Pakettyp 23, siehe [PROTOCOL.de.md](PROTOCOL.de.md#typ-23--rangeestimation-15-byte)):

`Reichweite = SoC/100 × Strecke × 100 % (neuer Akku) × Fahrstil × Temperatur × Gelände`

Der ESP rechnet genauso. Strecke, Fahrstil, Temperatur und Gelände sind Einstellungen in der App und hier
deshalb **Select**-Entitäten (Kategorie *Konfiguration*, bleiben über Neustarts erhalten):

| Entität | Optionen (Faktor) |
|---|---|
| Range route | City (179 mi), Highway (109 mi), **City/Highway (135 mi)**, Freeway (90 mi), City/Freeway (120 mi) |
| Range ride style | **Conservative (100 %)**, Aggressive (90 %) |
| Range temperature | Cold (90 %), **Mild (95 %)**, Warm (100 %) |
| Range terrain | **Flat (100 %)**, Hill (90 %) |

Fett = Voreinstellung. Beispiel: 80 % SoC, City/Highway, Conservative, Mild, Flat → 0,8 × 135 × 0,95 =
102,6 mi ≈ 165 km. Wie die App rundet der ESP die Meilen, schneidet bei den km die Nachkommastellen ab und
deckelt die Reichweite bei 100 % Ladestand. Die Voreinstellungen weichen von einer frisch installierten App ab
(City, Conservative, Cold, Flat). Die Reichweite wird in km gemeldet; Home Assistant rechnet bei Meilen-Einheiten um.

Die Faktoren sind fest eingebaut. Mit **„Extended polling“** liest der ESP sie zusätzlich vom Bike (Typ 23)
und verwendet diese; das Log zeigt, ob sie mit den eingebauten Werten übereinstimmen. Die Schätzung folgt dem
Ladestand des Gesamtsystems und schließt einen Power Tank also ein, kennt aber deine Fahrweise nicht – sie ist
so grob wie die Angabe in der App.

### Zwei Akkus (Power Tank)

Das Bike sendet über BLE nur zusammengefasste Werte. Die Firmware verwaltet intern bis zu 6 Akkupacks (der
Power Tank ist einer davon), fasst aber jeden gesendeten Wert über alle Packs zusammen. Die Pakete 4
(*PowerPack*) und 5 (*BatteryStatus*) sind bei Gen3 nicht implementiert (das Bike antwortet mit einer
Resend-Anforderung). Werte je Pack gibt es nur auf dem CAN-Bus.

## Bedienung

| Entität | Typ | Funktion |
|---|---|---|
| BLE connection allowed | Schalter | aus = trennen und Bike für das Handy freigeben |
| Learn mode (search for bike) | Schalter | Bike-Adresse lernen (5 min) |
| Pairing code | Text | 6-stelliger Passkey vom Dash |
| Confirm pairing (comparison code) | Button | Numeric Comparison bestätigen |
| Extended polling (charge target, range) | Schalter | zusätzlich Typ 21 und 23 abfragen (Ladeziel, Reichweitenfaktoren vom Bike) |
| Range route, Range ride style, Range temperature, Range terrain | Select | Einstellungen für die [Reichweite](#reichweite) |
| Status LED automatic | Schalter | aus = LED frei über `light.zero_srf_status_led` steuerbar |
| Reconnect | Button | Verbindung neu aufbauen, Pairing-Sperre aufheben |
| Delete bond | Button | Kopplungsschlüssel im ESP löschen (Adresse bleibt) |
| Forget bike | Button | Adresse **und** Bond löschen |
| Restart | Button | ESP neu starten |

## Diagnose

| Entität | Funktion |
|---|---|
| Debug Hex dump in log | jeder Frame komplett als Hex im Log |
| Debug Raw packets as HA event | jede Payload als Event `esphome.zero_srf_packet` |
| Debug Packet type + Debug Request packet type | einzelnes Lese-Paket anfordern |
| Debug Request all read packets | alle erlaubten Lese-Typen nacheinander anfordern |
| Debug Frames OK / CRC errors / Resyncs | Zustand des Transports |
| Debug Bike credits / ESP credits | Flusskontrolle Terminal I/O |
| Debug Last packet, Last packet age, Packet statistics | was zuletzt kam und wie oft |
| Debug Connections, Bonds on ESP, Bond active | Verbindungs-/Kopplungszähler |
| Debug Free heap / Largest heap block | Speicher (BLE + WLAN + API) |
| WiFi signal, Uptime, ESP temperature, IP address | Gerätezustand |

## Status-LED

Die LED ist optional; ohne sie funktioniert alles. Anschluss: [WIRING.de.md](WIRING.de.md).

| Farbe | Bedeutung |
|---|---|
| aus | kein Bike in Verbindung (normaler Ruhezustand) |
| cyan, langsam blinkend | Kopplungsmodus: sucht ein Bike zum Lernen |
| blau, pulsierend | Verbindungsaufbau / Verschlüsselung / Einrichtung |
| lila, blinkend | **Pairing-Code eingeben** |
| grün | verbunden |
| grün, pulsierend | verbunden und lädt |
| orange | verbunden, Ladestand unter `led_low_soc`, kein Ladestecker |
| rot, langsam blinkend | Fehler (Pairing gescheitert, Dienst nicht gefunden …) |
