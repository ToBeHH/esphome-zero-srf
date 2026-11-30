# Entitäten

Entity-IDs entstehen aus dem Gerätenamen (`Zero SRF`) und dem Entitätsnamen, z. B.
`sensor.zero_srf_batterie`. Ist am Gerät ein Bereich gesetzt, kann er als Präfix dazukommen
(`sensor.garage_zero_srf_batterie`).

Werte bleiben in HA stehen, wenn das Bike weg ist. **„Bike verbunden“** zeigt, ob sie aktuell sind.
Batterie, Kilometerstand, Ladeziel, VIN und Modell speichert der ESP zusätzlich im Flash (höchstens alle
5 min und beim Trennen), damit sie nach einem ESP-Neustart sofort wieder da sind.

## Hauptwerte

| Entität | Einheit | Quelle | Bedeutung |
|---|---|---|---|
| Batterie | % | Status (Typ 3) | Ladestand des Gesamtsystems. Mit *Extended Range Charging* (Cypher-Store-Upgrade) bis ca. 110 % |
| Lädt | an/aus | Status | Ladevorgang läuft |
| Ladestecker | an/aus | Status | Ladekabel steckt |
| Ladeleistung | W | Status | vom Bike gemeldete Ladeleistung (Auflösung 100 W) |
| Restladezeit | min | Status | vom Bike geschätzte Zeit bis zum **Ladeziel** – derselbe Wert wie in der Zero-App |
| Ladeziel | % | Ladekonfig (Typ 27) | eingestelltes Ladeziel; nur mit Schalter **„Erweitertes Polling“** |
| Ladekonfiguration | Text | Ladekonfig | Rohwerte (aktiv, Lagermodus, Ziel, Overcharge, wiederkehrend, Override) |
| Kilometerstand | km | LiveData (Typ 22) | Odometer |
| Fahrbereit | an/aus | Status | Bike ist eingeschaltet/fahrbereit (Byte aus ZeroBLE, Bedeutung noch nicht am Bike bestätigt) |
| Geschwindigkeit, Neigung | km/h, ° | LiveData | nur sinnvoll während der Fahrt (Verbindung reißt dann meist ab) |
| Breiten-/Längengrad | ° | LiveData | GPS des Dash, standardmäßig deaktiviert |
| VIN, Modell, Protokollversion | Text | Status / Typ 1 | Stammdaten |
| Bike verbunden | an/aus | ESP | BLE-Verbindung steht und Terminal I/O ist bereit |
| Bike RSSI | dBm | Advertisements | Signalstärke, zum Platzieren des ESP |
| BLE Status | Text | ESP | Deaktiviert, Kein Bike gekoppelt, Suche Bike, Verbinde, GATT-Discovery, Verschluesselung/Pairing, Warte auf Pairing-Code, Terminal-I/O-Setup, Verbunden, Fehler |
| Letztes Ereignis | Text | ESP | letzte wichtige Meldung (Pairing, Laden begonnen/beendet, Fehler) |

Werte mit **„(roh)“** (Energie verbraucht, Verbrauch, Leistung, Drehmoment, Rekuperation) haben eine
unbestätigte Skalierung. Sie sind standardmäßig deaktiviert und dienen dem Reverse Engineering.

### Zwei Akkus (Power Tank)

Das Statuspaket enthält **einen** Ladestand für das ganze System. Getrennte Werte für Hauptakku und
Power Tank stecken vermutlich in den Paketen 4 (*PowerPack*) und 5 (*BatteryStatus*), deren Aufbau noch
unbekannt ist. Hex-Dumps davon helfen – siehe [DEBUGGING.md](DEBUGGING.md).

## Bedienung

| Entität | Typ | Funktion |
|---|---|---|
| BLE-Verbindung erlaubt | Schalter | aus = trennen und Bike für das Handy freigeben |
| Kopplungsmodus (Bike suchen) | Schalter | Bike-Adresse lernen (5 min) |
| Pairing-Code | Text | 6-stelliger Passkey vom Dash |
| Pairing bestätigen (Vergleichscode) | Button | Numeric Comparison bestätigen |
| Erweitertes Polling (Ladeziel, Reichweite) | Schalter | zusätzlich Typ 27 und 23 abfragen |
| Status-LED automatisch | Schalter | aus = LED frei über `light.zero_srf_status_led` steuerbar |
| Neu verbinden | Button | Verbindung neu aufbauen, Pairing-Sperre aufheben |
| Bond löschen | Button | Kopplungsschlüssel im ESP löschen (Adresse bleibt) |
| Bike vergessen | Button | Adresse **und** Bond löschen |
| Neustart | Button | ESP neu starten |

## Diagnose

| Entität | Funktion |
|---|---|
| Debug Hex-Dump im Log | jeder Frame komplett als Hex im Log |
| Debug Rohpakete als HA-Event | jede Payload als Event `esphome.zero_srf_packet` |
| Debug Pakettyp + Debug Pakettyp abfragen | einzelnes Lese-Paket anfordern |
| Debug Alle Lese-Pakete abfragen | alle erlaubten Lese-Typen nacheinander anfordern |
| Debug Frames OK / CRC-Fehler / Resyncs | Zustand des Transports |
| Debug Credits Bike / ESP | Flusskontrolle Terminal I/O |
| Debug Letztes Paket, Letztes Paket vor, Paketstatistik | was zuletzt kam und wie oft |
| Debug Verbindungen, Bonds im ESP, Bond aktiv | Verbindungs-/Kopplungszähler |
| Debug Freier Heap / Größter Heap-Block | Speicher (BLE + WLAN + API) |
| WLAN Signal, Laufzeit, ESP Temperatur, IP-Adresse | Gerätezustand |

## Status-LED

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
