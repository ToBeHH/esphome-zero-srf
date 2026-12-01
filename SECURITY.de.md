# Sicherheit

🇬🇧 [English](SECURITY.md) · 🇩🇪 Deutsch

## Modell

* **Nur lesen:** Die Komponente sendet ausschließlich leere Lese-Anfragen aus einer festen Allow-List
  (Typen 1, 3, 4, 5, 6, 10, 11, 12, 13, 16, 18, 22, 23, 27, 32). Schreibkommandos sind nicht implementiert
  und über `request_packet()` nicht erreichbar.
* **Bluetooth:** Pairing mit Passkey (MITM-geschützt), Bond im NVS des ESP. Der Code wird nur über die
  verschlüsselte API eingegeben und nicht geloggt.
* **Netzwerk:** Native API mit Noise-Verschlüsselung (`api: encryption`), OTA mit demselben Schlüssel.
  **Kein** Web-Interface, kein MQTT. Der Fallback-Hotspot ist passwortgeschützt und nur aktiv, wenn das
  WLAN fehlt.
* **Daten:** Das Passcode-ähnliche Feld im Statuspaket wird maskiert (`mask_sensitive`). VIN, Bike-MAC
  und GPS werden an Home Assistant gemeldet – wer Logs oder Hex-Dumps teilt, sollte sie schwärzen.

## Empfehlungen

* Bike-Firmware aktuell halten (MBB ≥ 45 wegen CVE-2026-1354 / ICSA-26-111-06, erzwungenes Pairing).
* Den ESP in ein IoT-VLAN ohne Internetzugang stellen; er braucht nur Home Assistant.
* `zero_srf_api_key` pro Gerät neu erzeugen, nie aus Beispielen übernehmen.

## Schwachstellen melden

Bitte nicht als öffentliches Issue, sondern über *Security → Report a vulnerability* (GitHub Private
Vulnerability Reporting) dieses Repositorys.
