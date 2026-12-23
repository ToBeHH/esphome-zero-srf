# Zero SR/F BLE Bridge for ESPHome / Home Assistant

🇬🇧 English · 🇩🇪 [Deutsch](README.de.md)

ESPHome component and device configuration that lets an **ESP32** (e.g. D1 Mini ESP32) read a **Zero
Motorcycles Gen3** bike (SR/F, SR/S from MY2020, SR from 2022, DSR/X from 2023, S/DS/DSR from 2024 –
"Cypher III") via **Bluetooth Low Energy** and deliver the values to **Home Assistant** through the native
ESPHome API.

Made for the garage: the ESP is permanently powered. As soon as the bike is in range and its Bluetooth is
active (ignition on or charging), the ESP connects, reads the state of charge and other values, and keeps the
connection while the bike is charging. An optional WS2812 LED shows the current state.

> **AI transparency notice (EU AI Act, Regulation (EU) 2024/1689):** This repository – code and documentation –
> was created mainly with the help of AI. It has been thoroughly reviewed by an experienced software developer.

> **Status: experimental.** Transport, framing and CRC are tested against references, and connecting and
> pairing work on an SR/F MY2024. Several packet layouts come from third-party sources and are only partly
> verified on the bike – see [docs/PROTOCOL.md](docs/PROTOCOL.md).

## Features

* State of charge (also above 100 % with *Extended Range Charging*), charger plug, charging, charge power,
  battery power, charge time remaining, charge target, odometer, ready to ride, VIN, model, protocol version
* Estimated remaining range, computed like the Zero app (route, ride style, temperature, terrain selectable
  in Home Assistant)
* Passkey pairing directly from Home Assistant (text field "Pairing code"), learn mode for the bike address
* **Read requests only**, from a fixed allow-list – the bike is never reconfigured
* Last values survive ESP restarts (flash)
* Optional status LED (WS2812) with color codes for connection, pairing, charging, errors, low state of charge
  ([wiring](docs/WIRING.md))
* Extensive diagnostics: GATT dump, hex dump, raw packets as HA event, packet statistics, CRC/resync counters
* No MQTT, no web interface, encrypted API and OTA

## Quick start

1. Copy the files to `/config/esphome/` (`zero-srf.yaml` + the `zero_srf/` folder)
2. Create the secrets (template: [`secrets.yaml.example`](secrets.yaml.example))
3. In the ESPHome Device Builder: `zero-srf` → *Install* (via USB the first time)
4. In Home Assistant, add the discovered ESPHome integration
5. Turn on learn mode, start pairing on the bike, type the code into "Pairing code"

In detail: **[docs/INSTALLATION.md](docs/INSTALLATION.md)** and **[docs/PAIRING.md](docs/PAIRING.md)**.

> ⚠️ The Zero can hold **only one paired device** (stated in the owner's manual and confirmed on the bike). If
> you pair the ESP, you have to pair the Zero app/ZeroNavBridge on your phone again afterwards.

## Documentation

| Document | Content |
|---|---|
| [docs/INSTALLATION.md](docs/INSTALLATION.md) | Hardware, secrets, flashing, adding to HA, updates |
| [docs/WIRING.md](docs/WIRING.md) | Connecting the optional status LED, with wiring diagram |
| [docs/PAIRING.md](docs/PAIRING.md) | Pairing procedure, pairing slot, automation for entering the code via push |
| [docs/ENTITIES.md](docs/ENTITIES.md) | All entities, LED colors, meaning of the values |
| [docs/DEBUGGING.md](docs/DEBUGGING.md) | Logs, debug switches, typical problems, what a bug report needs |
| [docs/PROTOCOL.md](docs/PROTOCOL.md) | What is known about the Gen3 BLE protocol and what is not |
| [docs/CONFIGURATION.md](docs/CONFIGURATION.md) | All options of the `zero_ble` component |
| [SECURITY.md](SECURITY.md) | Security model and reporting vulnerabilities |
| [CHANGELOG.md](CHANGELOG.md) | Versions |

The README, the documents in `docs/` and the security policy are also available in German (`*.de.md`). The
English versions are authoritative.

## Repository layout

```
zero-srf.yaml                        ESPHome device configuration (example, adjustable via substitutions)
secrets.yaml.example                 template for /config/esphome/secrets.yaml
zero_srf/components/zero_ble/        ESPHome external component (C++/Python)
  zero_protocol.h                    framing, CRC, decoders – no ESPHome dependencies, host-testable
  zero_ble.h / zero_ble.cpp          BLE client: pairing, Terminal I/O credits, polling, diagnostics
  __init__.py, sensor.py, ...        ESPHome code generation and schema
zero_srf/test/test_protocol.cpp      host unit test for the protocol
examples/home-assistant/             automations and dashboard card
tools/                               deploy script, log capture
docs/                                documentation
.github/                             CI (unit test, ESPHome config check, firmware build), issue templates
```

## Requirements

* ESPHome ≥ 2026.11 (ESP-IDF framework), Home Assistant with the ESPHome integration
* ESP32 with Bluetooth (tested: D1 Mini ESP32 / ESP32-D0WD-V3). ESP32-S3/C3 should work but are untested;
  adjust `board` and, if needed, `led_pin`.
* Zero with Gen3 electronics and Bluetooth. Gen2 bikes (up to MY2019, Classic SPP) are **not** supported.
* Optional: one WS2812B LED as a status indicator. Everything works without it, you only lose the visual
  indication ([wiring](docs/WIRING.md)).

## Contributing

**Contributions are very welcome!** Code, documentation, test results or just a hex dump – it all helps.

### What helps most

* **Hex dumps of unknown packets** (e.g. types 6, 10–13, 16, 18, 32) and of type 23, to confirm the range
  factors on more bikes. See
  [Raw data for unknown packets](docs/DEBUGGING.md#raw-data-for-unknown-packets) and use the *Packet layout /
  raw data* issue template.
* **Reports from other bikes** (model, model year, firmware) and other ESP32 boards, whether it works or not
* **Answers to the [open questions](docs/PROTOCOL.md#open-questions)** and checks of findings that are only
  taken from sources
* Bug reports (*Bug report* issue template), fixes, features and better documentation

### Pull requests

1. For larger changes, please open an issue first so we can agree on the approach.
2. Fork the repository, create a branch and open a pull request against `main`.
3. Run the same checks as CI, which runs all of them on every pull request. ESPHome needs a `secrets.yaml`:
   copy [`secrets.yaml.example`](secrets.yaml.example) and fill in a generated API key.
   ```bash
   (cd zero_srf/test && g++ -std=c++17 -Wall -Wextra -Werror -I../components/zero_ble test_protocol.cpp -o test_protocol && ./test_protocol)
   esphome config zero-srf.yaml
   esphome compile zero-srf.yaml
   ```
4. In the pull request, say what you tested, and on which bike and board.

### Guidelines

* Write code, comments, log messages and documentation in **English**. If you change a document that has a
  German version (`*.de.md`), update that too. If you don't speak German, just say so in the pull request.
* Add a case to `zero_srf/test/test_protocol.cpp` when you add or change a decoder.
* The component is **read-only**: it only sends read requests from an allow-list (see [SECURITY.md](SECURITY.md)).
  Please discuss any change to that in an issue first.
* **Never post** your VIN, bike MAC, GPS coordinates, WiFi password or API key in issues, pull requests or logs.
* Report vulnerabilities privately, as described in [SECURITY.md](SECURITY.md).
* Contributions are licensed under the [MIT License](LICENSE).

## Credits and sources

* [Belkaar/ZeroBLE](https://github.com/Belkaar/ZeroBLE) – Android library, basis of the packet layouts
* [zerologs.bike – Bluetooth protocol](https://zerologs.bike/learn/bluetooth-protocol)
* [simenhw/zero_esp32_protocol_explorer](https://github.com/simenhw/zero_esp32_protocol_explorer) (Gen2)
* [Unofficial Zero Manual](https://zeromanual.com)

## Disclaimer

Not an official Zero Motorcycles project. Use at your own risk. The component only sends read requests;
still, the bike's Bluetooth pairing and firmware versions are your responsibility. The bike should run
current firmware (MBB ≥ 45, see CVE-2026-1354).

## License

[MIT](LICENSE)
