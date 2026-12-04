# Configuration of the `zero_ble` component

🇬🇧 English · 🇩🇪 [Deutsch](CONFIGURATION.de.md)

```yaml
external_components:
  - source: { type: local, path: zero_srf/components }
    components: [zero_ble]

esp32_ble:
  io_capability: keyboard_only   # the ESP can "type in" a passkey (via HA)
  auth_req_mode: sc_mitm_bond
  max_connections: 1

esp32_ble_tracker:
  scan_parameters: { active: true, continuous: true }   # the scan response provides the name

ble_client:
  - id: zero_client
    mac_address: "00:00:00:00:00:00"   # placeholder, the component sets the address itself
    auto_connect: true

zero_ble:
  id: zero
  ble_client_id: zero_client
  # all following options are optional
```

| Option | Default | Meaning |
|---|---|---|
| `poll_interval` | `5s` | Time between two polling cycles (status + live data, plus charge config + range if enabled) |
| `request_timeout` | `4s` | How long to wait for a response; after that, the next request is sent |
| `initial_credits` | `32` | Terminal I/O credits the ESP grants the bike at the start (4–255) |
| `chunk_delay` | `30ms` | Pause between partial writes when a frame is larger than the MTU |
| `security_level` | `mitm` | `none`, `encrypt`, `no_mitm`, `mitm` – how encryption is requested |
| `security_timeout` | `45s` | Time for encryption/pairing, including code entry |
| `setup_step_timeout` | `6s` | Time per GATT step during the Terminal I/O setup |
| `name_prefix` | `Zero` | Start of the name used to recognize the bike in learn mode (case-insensitive) |
| `bike_mac` | – | Fixed address; learn mode is then not needed |
| `learn_timeout` | `5min` | Duration of learn mode |
| `mask_sensitive` | `true` | Never log/publish the passcode field of the status packet (bytes 58–65) |
| `idle_release` | `0s` | > 0: disconnect when the bike has not been charging for this long (so the phone can connect again) |
| `reconnect_holdoff` | `10min` | Waiting time after `idle_release` |
| `gatt_dump` | `true` | Log all services/characteristics on the first connection |
| `restore_values` | `true` | Store the last values in flash and publish them at startup |
| `write_mtu_char` | `false` | Write char 09 (MTU); the ZeroLogs app does not do this |
| `on_packet` | – | Automation with `type` (uint16) and `payload` (`std::vector<uint8_t>`) for every received packet |

## Sensor platforms

`sensor`, `binary_sensor` and `text_sensor` with `platform: zero_ble` and `zero_ble_id`. The available keys
are listed in `zero_srf/components/zero_ble/sensor.py`, `binary_sensor.py` and `text_sensor.py`;
`zero-srf.yaml` shows a complete usage example.

## Methods for lambdas

| Call | Effect |
|---|---|
| `id(zero).set_enabled(bool)` | Allow/drop the connection |
| `id(zero).set_learn_mode(bool)` | Learn mode |
| `id(zero).submit_passkey(std::string)` | Pairing code |
| `id(zero).confirm_numeric_comparison(bool)` | Confirm (`true`) or reject the comparison code |
| `id(zero).request_packet(uint16_t)` | Request one read packet from the allow-list |
| `id(zero).probe_all()` | Request all read packets |
| `id(zero).set_extended_polling(bool)` | Also poll charge config + range factors |
| `id(zero).set_range_route(i)` / `set_range_ride_style(i)` / `set_range_temperature(i)` / `set_range_terrain(i)` | Range settings by index, in the order of the selects in `zero-srf.yaml` (e.g. route 0 = City … 4 = City/Freeway) |
| `id(zero).set_hex_dump(bool)` | Hex dump on/off |
| `id(zero).reconnect()` / `remove_bond()` / `forget_bike()` | See [ENTITIES](ENTITIES.md#controls) |
| `get_link_state()`, `is_ready()`, `has_data()`, `get_soc()`, `get_range_km()`, `is_charging()`, `is_plugged_in()`, `is_learn_mode()` | Query the state |
