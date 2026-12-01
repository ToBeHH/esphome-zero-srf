# Status-LED anschließen (optional)

🇬🇧 [English](WIRING.md) · 🇩🇪 Deutsch

> **Die LED ist nicht nötig.** Auch ohne sie funktioniert alles: Verbinden, Pairing, Auslesen der Werte und
> Home Assistant. Es fehlt nur die optische Anzeige. An der Konfiguration muss nichts geändert werden, denn der
> ESP kann nicht erkennen, ob eine LED angeschlossen ist. Die Entitäten „Status LED“ erscheinen trotzdem in
> Home Assistant, haben aber keine sichtbare Wirkung.

Ohne LED liefert Home Assistant dieselben Informationen:

| Was die LED zeigen würde | Stattdessen hier nachsehen |
|---|---|
| Lernmodus | Schalter „Learn mode (search for bike)“ |
| Verbindungsaufbau | „BLE status“ |
| Pairing-Code eingeben | „Pairing waiting for code“ |
| Verbunden / lädt | „Bike connected“, „Charging“ |
| Niedriger Ladestand | „Battery“ |
| Fehler | „BLE status“, „Last event“ |

## Teile

| Teil | Hinweis |
|---|---|
| 1× WS2812B-RGB-LED | Am einfachsten ist eine fertige Platine mit einer LED. Die erste LED eines Streifens geht auch |
| Widerstand 330 Ω | empfohlen, in der Datenleitung (220–470 Ω sind in Ordnung) |
| Kondensator 100 nF | empfohlen, zwischen VDD und GND nahe an der LED. Viele LED-Platinen haben ihn schon |
| 3 Leitungen | kurz halten, vor allem die Datenleitung |

## Schaltplan

![Schaltplan: ESP32 D1 Mini mit einer WS2812B-LED](images/led-wiring.svg)

| ESP32 D1 Mini | Verbindung | LED |
|---|---|---|
| `5V` / `VCC` | direkt | `VDD` (auch `5V`, `VCC`) |
| `GND` | direkt | `GND` (auch `VSS`) |
| `IO16` | über 330 Ω | `DIN` (auch `DI`, `IN`) |
| – | nicht angeschlossen | `DOUT` |

* Vor dem Verdrahten die Stromversorgung trennen.
* Die Datenleitung an den **Eingang** der LED (`DIN`) anschließen, nicht an den Ausgang. Auf einem Streifen
  zeigen die aufgedruckten Pfeile vom Eingang weg.
* Maßgeblich ist die auf dem Board aufgedruckte **GPIO-Nummer**. Beim D1 Mini ESP32 liegt `IO16` dort, wo beim
  klassischen D1 Mini `D4` sitzt. D1-Mini-ESP32-Boards haben je Seite zwei Pinreihen, und die Belegung kann je
  nach Hersteller abweichen.
* Versorgung: Eine einzelne WS2812B zieht höchstens etwa 60 mA (volles Weiß), und die Konfiguration betreibt
  sie mit 45 % Helligkeit. Der `5V`-Pin eines per USB versorgten Boards reicht.

### 3,3-V-Datensignal und 5-V-LED

Der ESP32 gibt 3,3 V aus. Das Datenblatt der klassischen WS2812B verlangt an `DIN` mindestens 0,7 × VDD, bei
5 V Versorgung also 3,5 V. Der direkte Anschluss liegt damit knapp außerhalb der Spezifikation (die Grenze
unterscheidet sich je nach LED-Variante). Meist funktioniert es trotzdem. Flackert die LED, zeigt sie zufällige
Farben oder bleibt sie trotz richtiger Verdrahtung dunkel, hilft eines davon:

* **Diode in der Versorgung** (z. B. 1N4001): Anode an `5V`, Kathode (Seite mit dem Ring) an `VDD` der LED. Die
  LED bekommt dann etwa 4,3 V, wodurch die Grenze auf etwa 3,0 V sinkt. Der Kondensator bleibt auf der
  LED-Seite der Diode.
* **Pegelwandler** in der Datenleitung, z. B. ein 74AHCT125 mit 5-V-Versorgung.

### Wemos-RGB-LED-Shield

Wer statt einer verdrahteten LED ein Wemos-RGB-LED-Shield aufsteckt, setzt `led_pin: GPIO21` (Position `D2`).
Bitte prüfen, welchen Pin die eigene Shield-Revision verwendet.

## Konfiguration

Diese Werte stehen oben in `zero-srf.yaml` unter `substitutions`:

| Wert | Standard | Bedeutung |
|---|---|---|
| `led_pin` | `GPIO16` | Datenpin |
| `led_brightness` | `0.45` | Helligkeit (0.0 – 1.0) |
| `led_low_soc` | `20` | unter diesem Ladestand (ohne Ladestecker) leuchtet die LED orange |

Bei Wahl eines anderen Pins meiden: GPIO34–39 (nur Eingang), GPIO6–11 (Flash), GPIO1 und 3 (serielle
Schnittstelle) sowie die Strapping-Pins GPIO0, 2, 5, 12 und 15. Auf ESP32-WROVER-Modulen belegt das PSRAM
GPIO16 und 17.

Der LED-Typ wird im Abschnitt `light:` eingestellt (`chipset: WS2812`, `channel_colors: GRB`). Sind Rot und
Grün vertauscht, `channel_colors` auf `RGB` ändern. Für eine SK6812 `chipset: SK6812` setzen; das ist
ungetestet. Eine RGB-LED verwenden, denn RGBW-Varianten sind mit dieser Konfiguration ungetestet.

## LED testen

Ohne Bike ist die LED normalerweise **aus**. Eine dunkle LED heißt also nicht, dass die Verdrahtung falsch ist.
So testest du sie:

1. Den Schalter **„Status LED automatic“** ausschalten.
2. In Home Assistant das Licht **„Status LED“** einschalten und nacheinander Rot, Grün und Blau wählen. Das
   prüft Verdrahtung und Farbreihenfolge.
3. **„Status LED automatic“** wieder einschalten. Die automatischen Farben kommen beim nächsten
   Zustandswechsel zurück; ein Neustart des ESP wendet sie sofort an.

| Problem | Prüfen |
|---|---|
| Bleibt beim Test dunkel | `DIN` statt `DOUT`? Gemeinsame Masse? Passt `led_pin` zur Verdrahtung? |
| Falsche Farben | `channel_colors` |
| Flackern oder zufällige Farben | [3,3-V-Datensignal](#33-v-datensignal-und-5-v-led), kürzere Leitungen, Kondensator |

Bedeutung der Farben: [ENTITIES.de.md](ENTITIES.de.md#status-led).
