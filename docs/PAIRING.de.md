# Pairing

🇬🇧 [English](PAIRING.md) · 🇩🇪 Deutsch

## Vorher wissen: nur ein Pairing-Slot

Die Zero kann **nur ein Gerät gleichzeitig gekoppelt** haben. So steht es im Owner's Manual („To pair a
different phone, you must first unpair the current one“), und das ist am Bike bestätigt. Koppelst du den
ESP32, verliert das Handy die Kopplung – also auch Zero-App und ZeroNavBridge.

Unabhängig davon gibt es nur **eine aktive BLE-Verbindung**. Solange der ESP verbunden ist, kommt das Handy
nicht dran. Dafür gibt es:

* Schalter **„BLE connection allowed“**: aus = der ESP trennt und gibt das Bike frei
* Option `idle_release` (z. B. `15min`): lädt das Bike nicht, trennt der ESP nach dieser Zeit und wartet
  `reconnect_holdoff`, bevor er es erneut versucht
* Beim Wegfahren reißt die Verbindung ohnehin ab

## Ablauf

Handy mit Home Assistant dabei haben, Gerät *Zero SRF* öffnen.

1. **„Learn mode (search for bike)“** einschalten. Die LED blinkt langsam cyan.
   (Mit fester `bike_mac` kann dieser Schritt entfallen.)
2. Am Bike: Zündung an, Seitenständer raus → **MODE** 1 s halten → *Preferences* → rechts bis
   *Bluetooth* → **Pairing: Yes**. Das Dash zeigt den Bluetooth-Namen `ZERO_xxxxx`.
3. Der ESP findet das Bike (Name beginnt mit `name_prefix`, Standard `ZERO_`), speichert die Adresse und
   verbindet sich. Die LED pulsiert blau.
4. Das Dash zeigt einen **6-stelligen Code**. Die LED blinkt lila, **„Pairing waiting for code“** ist an.
   Den Code innerhalb von **~30 s** in das Textfeld **„Pairing code“** eintippen und bestätigen.
5. Im Sensor **„Last event“** erscheinen nacheinander *Link encrypted* → *Terminal I/O ready* →
   *Protocol version* → *Bike: …*. Die LED leuchtet grün (pulsierend, wenn geladen wird).

Danach verbindet sich der ESP automatisch, sobald das Bike in Reichweite ist und Bluetooth aktiv ist.

### Variante Vergleichscode

Zeigt das Bike stattdessen einen Code zum **Bestätigen** (Numeric Comparison), erscheint er im Log und in
„Last event“. Stimmt er mit dem Dash überein: Button **„Confirm pairing (comparison code)“**.

### Code schon vorher eingeben

Der Code kann auch eingetippt werden, bevor der ESP danach fragt (er wird 3 min vorgehalten).

## Fehlversuche

Ein fehlgeschlagenes Pairing sperrt neue Versuche für 1 → 2 → 4 → 8 → 16 min, damit das Bike nicht mit
Anfragen geflutet wird. **„Reconnect“** hebt die Sperre sofort auf.

| Symptom | Lösung |
|---|---|
| Auth-Fehler `0x06` / *ENC_FAIL* nach vorher funktionierender Verbindung | Das Bike hat den Bond vergessen (z. B. weil das Handy neu gekoppelt wurde). **„Delete bond“**, dann neu koppeln |
| Pairing scheitert sofort mit MITM | `security_level: no_mitm` testen (siehe [CONFIGURATION](CONFIGURATION.de.md)) |
| ESP findet das Bike nicht | Pairing am Dash aktiv? Name im Log unter Advertisements? „Bike RSSI“ prüfen |
| Anderes Bike gekoppelt | **„Forget bike“** löscht Adresse und Bond, danach Kopplungsmodus |

## Code per Push eingeben (optional)

Mit der Companion-App kann HA nach dem Code fragen; Vorlage:
[`examples/home-assistant/pairing-code-automation.yaml`](../examples/home-assistant/pairing-code-automation.yaml).
Entity-IDs und `notify`-Dienst anpassen.
