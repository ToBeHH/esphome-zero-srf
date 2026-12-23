# Changelog

## 0.6.0 – 2026-12-23
* New sensor **"Range"** (km): estimated remaining range, computed from the state of charge like the Zero app
  does. Route, ride style, temperature and terrain are new select entities ("Range route" etc.). The factors
  are built in; with "Extended polling" they are also read from the bike (type 23) and compared
  ([#2](https://github.com/ToBeHH/esphome-zero-srf/issues/2)).
* Protocol notes from [#2](https://github.com/ToBeHH/esphome-zero-srf/issues/2): layout of type 23, types 4/5
  are not implemented on Gen3, no separate Power Tank values over BLE, LiveData bytes 16–17 are battery power
  in whole kW.
* Protocol notes from a charge recorded on a 2024 SR/F: battery power is negative while charging, types 6 and
  10 are not implemented either, structure of the replies to types 11–13, 16, 18 and 32.
* New sensor **"Battery power"** (kW, whole kW, negative while charging). **Breaking:** it replaces
  "Power (raw)" (`power_raw` → `battery_power`); that sensor was disabled by default.
* **Fixed:** the charge configuration is packet type **21**, not 27 (which is the Starcom registration), thanks
  to atomicdog. "Request packet type" and "Extended polling" use 21 now. Confirmed on a 2024 SR/F, so
  "Charge target" works there.
* "Range" now rounds like the app and is capped at 100 % state of charge.
* A packet type the bike declines (only RESEND, even after two resends) is no longer polled again until the
  next connection.
* Confirmed on a 2024 SR/F (protocol 29.0.0): it sends the same type 23 factors as firmware r30/r46. A
  sanitized packet capture of a charge is in [docs/captures](docs/captures/README.md).
* Fixed: in 0.5.0, `zero-srf.yaml` still reported project version 0.4.0 to Home Assistant.

## 0.5.0 – 2026-12-01
* CI now also builds the firmware on pull requests, not only after a merge to `main`. Pushes to other branches
  are checked once a pull request is open. Removed a cache step that never saved anything.
* Added a wiring guide with diagram for the optional status LED, an AI transparency notice and contribution
  notes.
* Documented as confirmed on the bike that it holds only one pairing at a time.
* Translated documentation, code comments, log and event messages, entity names, examples, scripts, CI and
  issue templates to English. German documentation is kept as `*.de.md`.
* **Breaking:** the entity names, and therefore the default Home Assistant entity IDs, are now English (e.g.
  `sensor.zero_srf_batterie` → `sensor.zero_srf_battery`). Update dashboards, automations and scripts that use
  the old IDs.
* **Breaking:** the values of the "BLE status" sensor are now English (e.g. `Verbunden` → `Connected`), as are
  the keys in the charge configuration text (e.g. `ziel` → `target`) and the LED effect names (e.g.
  `Pulsieren` → `Pulse`).
* **After flashing:** ESPHome stores switch states under a key derived from the entity name, so the renamed
  switches start with their defaults once: "BLE connection allowed" and "Status LED automatic" on; "Extended
  polling", "Debug Hex dump in log" and "Debug Raw packets as HA event" off. The bike pairing, the bike address
  and the stored bike values are not affected by the rename.

## 0.4.0 – 2026-11-30
* **Security:** removed `web_server`. Logs are now only available through the encrypted API; in fallback AP
  mode, the captive portal page (WiFi setup, update) is still available.
* State of charge up to 120 % is accepted (*Extended Range Charging* reports up to about 110 %); previously,
  values > 100 % were discarded.
* ESP-IDF options from the boot log: `flash_chip: generic`, `minimum_chip_revision: "3.1"`,
  `sram1_as_iram: true`.
* Split the documentation into `docs/`, added CI, an issue template and example automations.

## 0.3.0 – 2026-11-30
* Fixed bike address via `bike_mac`, case-insensitive name comparison (`ZERO_…`).
* `write_mtu_char` (off by default) – setup order like the ZeroLogs app, verified on the bike.
* Last values in flash (`restore_values`).
* Pairing block with increasing intervals, entering the code in advance, numeric comparison.

## 0.2.0 – 2026-11-29
* Native ESPHome API instead of MQTT, API and OTA encryption.

## 0.1.0 – 2026-11-29
* First version: Terminal I/O client, framing/CRC, decoders for Status, LiveData, ChargeConfig,
  ProtocolVersion, status LED, diagnostic entities, host unit test.
