# Security

🇬🇧 English · 🇩🇪 [Deutsch](SECURITY.de.md)

## Model

* **Read-only:** The component only sends empty read requests from a fixed allow-list
  (types 1, 3, 4, 5, 6, 10, 11, 12, 13, 16, 18, 22, 23, 27, 32). Write commands are not implemented and are not
  reachable through `request_packet()`.
* **Bluetooth:** Passkey pairing (MITM-protected), bond in the NVS of the ESP. The code is only entered through
  the encrypted API and is not logged.
* **Network:** Native API with Noise encryption (`api: encryption`), OTA with the same key.
  **No** web interface, no MQTT. The fallback hotspot is password-protected and only active when the WiFi is
  missing.
* **Data:** The passcode-like field in the status packet is masked (`mask_sensitive`). VIN, bike MAC and GPS
  are reported to Home Assistant – if you share logs or hex dumps, you should redact them.

## Recommendations

* Keep the bike firmware up to date (MBB ≥ 45 because of CVE-2026-1354 / ICSA-26-111-06, forced pairing).
* Put the ESP into an IoT VLAN without internet access; it only needs Home Assistant.
* Generate a new `zero_srf_api_key` for each device, never copy one from examples.

## Reporting vulnerabilities

Please do not open a public issue. Use *Security → Report a vulnerability* (GitHub Private Vulnerability
Reporting) of this repository instead.
