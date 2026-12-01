# Entities

🇬🇧 English · 🇩🇪 [Deutsch](ENTITIES.de.md)

Entity IDs are built from the device name (`Zero SRF`) and the entity name, e.g. `sensor.zero_srf_battery`.
If an area is assigned to the device, it may be added as a prefix (`sensor.garage_zero_srf_battery`).

Values stay in HA when the bike is gone. **"Bike connected"** shows whether they are current. The ESP also
stores battery, odometer, charge target, VIN and model in flash (at most every 5 min and on disconnect), so
that they are available again immediately after an ESP restart.

## Main values

| Entity | Unit | Source | Meaning |
|---|---|---|---|
| Battery | % | Status (type 3) | State of charge of the whole system. Up to about 110 % with *Extended Range Charging* (Cypher Store upgrade) |
| Charging | on/off | Status | Charging is in progress |
| Plugged in | on/off | Status | The charging cable is plugged in |
| Charge power | W | Status | Charge power reported by the bike (resolution 100 W) |
| Charge time remaining | min | Status | Time to the **charge target** as estimated by the bike – the same value as in the Zero app |
| Charge target | % | Charge config (type 27) | Configured charge target; only with the **"Extended polling"** switch |
| Charge configuration | text | Charge config | Raw values (active, storage mode, target, overcharge, recurring, override) |
| Odometer | km | LiveData (type 22) | Odometer |
| Ready to ride | on/off | Status | The bike is switched on/ready to ride (byte from ZeroBLE, meaning not yet confirmed on the bike) |
| Speed, Lean angle | km/h, ° | LiveData | Only meaningful while riding (the connection usually drops then) |
| Latitude/Longitude | ° | LiveData | GPS of the dash, disabled by default |
| VIN, Model, Protocol version | text | Status / type 1 | Master data |
| Bike connected | on/off | ESP | The BLE connection is up and Terminal I/O is ready |
| Bike RSSI | dBm | Advertisements | Signal strength, for placing the ESP |
| BLE status | text | ESP | Disabled, No bike paired, Searching for bike, Connecting, GATT discovery, Encrypting/pairing, Waiting for pairing code, Terminal I/O setup, Connected, Error |
| Last event | text | ESP | Last important message (pairing, charging started/finished, errors) |

Values marked **"(raw)"** (energy consumed, consumption, power, torque, regen, brake regen) have an
unconfirmed scale. They are disabled by default and serve reverse engineering.

### Two batteries (Power Tank)

The status packet contains **one** state of charge for the whole system. Separate values for the main battery
and the Power Tank are probably in packets 4 (*PowerPack*) and 5 (*BatteryStatus*), whose structure is still
unknown. Hex dumps of these help – see [DEBUGGING.md](DEBUGGING.md).

## Controls

| Entity | Type | Function |
|---|---|---|
| BLE connection allowed | switch | off = disconnect and free the bike for the phone |
| Learn mode (search for bike) | switch | Learn the bike address (5 min) |
| Pairing code | text | 6-digit passkey from the dash |
| Confirm pairing (comparison code) | button | Confirm a numeric comparison |
| Extended polling (charge target, range) | switch | Also poll types 27 and 23 |
| Status LED automatic | switch | off = LED can be controlled freely via `light.zero_srf_status_led` |
| Reconnect | button | Re-establish the connection, lift the pairing block |
| Delete bond | button | Delete the pairing keys in the ESP (the address is kept) |
| Forget bike | button | Delete the address **and** the bond |
| Restart | button | Restart the ESP |

## Diagnostics

| Entity | Function |
|---|---|
| Debug Hex dump in log | Every frame completely as hex in the log |
| Debug Raw packets as HA event | Every payload as event `esphome.zero_srf_packet` |
| Debug Packet type + Debug Request packet type | Request a single read packet |
| Debug Request all read packets | Request all allowed read types one after another |
| Debug Frames OK / CRC errors / Resyncs | State of the transport |
| Debug Bike credits / ESP credits | Terminal I/O flow control |
| Debug Last packet, Last packet age, Packet statistics | What arrived last and how often |
| Debug Connections, Bonds on ESP, Bond active | Connection/pairing counters |
| Debug Free heap / Largest heap block | Memory (BLE + WiFi + API) |
| WiFi signal, Uptime, ESP temperature, IP address | Device state |

## Status LED

The LED is optional; everything works without it. Wiring: [WIRING.md](WIRING.md).

| Color | Meaning |
|---|---|
| off | No bike connected (normal idle state) |
| cyan, blinking slowly | Learn mode: searching for a bike to learn |
| blue, pulsing | Connecting / encrypting / setting up |
| purple, blinking | **Enter the pairing code** |
| green | Connected |
| green, pulsing | Connected and charging |
| orange | Connected, state of charge below `led_low_soc`, charger not plugged in |
| red, blinking slowly | Error (pairing failed, service not found …) |
