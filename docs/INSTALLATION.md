# Installation

🇬🇧 English · 🇩🇪 [Deutsch](INSTALLATION.de.md)

## 1. Hardware

| Part | Note |
|---|---|
| ESP32 | D1 Mini ESP32 (WROOM-32). Other ESP32 boards with Bluetooth work too, adjust `board` |
| Power | 5 V power supply, permanently powered |
| LED (optional) | 1× WS2812/WS2812B as a status indicator. Everything works without it, see [WIRING.md](WIRING.md) |

**Placement:** In a garage, Bluetooth only reaches a few meters; metal and walls attenuate it strongly. Mount
the ESP with a line of sight to the dash/tank if possible. The **"Bike RSSI"** sensor helps with positioning:
better than −80 dBm is good, below −90 dBm the connection becomes unstable. If necessary, use an ESP32 with an
external antenna (e.g. WROOM-32U).

## 2. Copy the files to Home Assistant

The destination is the ESPHome folder, usually `/config/esphome/` (depending on the installation also
`/homeassistant/esphome/`).

```
/config/esphome/
├── zero-srf.yaml
├── secrets.yaml           ← usually exists already, add the entries
└── zero_srf/
    └── components/zero_ble/...
```

Ways to get them there:

* **Samba/File editor app:** copy the `zero_srf` folder and `zero-srf.yaml` into it.
* **SSH:** `tools/deploy-to-ha.sh` (expects an SSH alias `ha` in `~/.ssh/config`).
* **Git as external component:** instead of the local folder, the component can also be loaded directly from
  the repository:
  ```yaml
  external_components:
    - source: github://ToBeHH/esphome-zero-srf@v0.6.0
      components: [zero_ble]
      refresh: 1d
  ```
  For this, `zero_srf/components` has to be located at `components/` in the repository, or `path:` has to be
  specified:
  ```yaml
    - source:
        type: git
        url: https://github.com/ToBeHH/esphome-zero-srf
        ref: v0.6.0
        path: zero_srf/components
      components: [zero_ble]
  ```
  `v0.6.0` pins the current release; use `main` to follow the latest state.

> macOS: copying via Finder/Samba creates `._*` files. They break the ESPHome build (`._zero_ble.cpp`). Delete
> them first or use `COPYFILE_DISABLE=1` (the deploy script does this).

## 3. Secrets

Add to `/config/esphome/secrets.yaml` (template: `secrets.yaml.example`):

```yaml
wifi_ssid: "MyWiFi"
wifi_password: "..."
zero_srf_ap_password: "..."     # fallback hotspot, at least 8 characters
zero_srf_api_key: "..."         # 32 bytes Base64: openssl rand -base64 32
```

The API key encrypts the connection to Home Assistant **and** the OTA updates (`ota: encryption: {}`).

## 4. Customize

At the top of `zero-srf.yaml` under `substitutions`:

| Value | Default | Meaning |
|---|---|---|
| `name` / `friendly_name` | `zero-srf` / `Zero SRF` | Hostname and device name in HA |
| `led_pin` | `GPIO16` | Data pin of the WS2812 |
| `led_brightness` | `0.45` | Brightness of the status LED |
| `led_low_soc` | `20` | Below this state of charge (charger not plugged in) the LED turns orange |
| `poll_interval` | `5s` | Polling interval while connected |
| `bike_mac` | – | Optional fixed bike address (otherwise learn mode, see [PAIRING](PAIRING.md)) |

More options of the component: [CONFIGURATION.md](CONFIGURATION.md).

## 5. Flash

1. ESPHome Device Builder → `zero-srf` → **Install**.
2. First time: *Plug into this computer* (USB, in the browser) or *Manual download* and flash with
   [web.esphome.io](https://web.esphome.io).
3. After that, updates run encrypted over WiFi (*Wirelessly*).

The first build with ESP-IDF takes a few minutes (Bluetooth stack). Flash usage is about 73 %, RAM about 57 %.

## 6. Add to Home Assistant

Settings → Devices & services. *ESPHome: zero-srf* appears under **Discovered** → **Add**.
If you are asked for a key, enter the value of `zero_srf_api_key`.
If nothing is discovered: *Add integration* → ESPHome → Host = IP of the ESP, port `6053`.

Afterwards you find all entities under Devices & services → ESPHome → **Zero SRF**. You can assign an area
(e.g. "Garage") to the device; the entity IDs may then get the area as a prefix.

## 7. No web interface

The configuration deliberately contains **no** `web_server`. It would be reachable on the LAN without a
password and unencrypted. Logs are available through the encrypted API (Device Builder → *Logs*) and
`esphome logs zero-srf.yaml`.

Only if the ESP finds no WiFi does it open the hotspot **"zero-srf Fallback"** after about a minute (password
`zero_srf_ap_password`). There, `captive_portal` serves a page for entering the WiFi credentials and for a
firmware update. As soon as the WiFi works again, this page is gone too.

If you still need the web interface for debugging, you can add it temporarily:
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

Copy the new version (same ways as above), then *Install → Wirelessly*. The pairing with the bike is kept
(bonds are stored in the NVS of the ESP). So are the stored values.

## 9. Next

→ [PAIRING.md](PAIRING.md)
