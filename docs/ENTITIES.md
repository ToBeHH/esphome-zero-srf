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
| Plugged in | on/off | Status | The charging cable is connected, also when the bike is not charging. Like all values it shows the last state the bike reported |
| Charge power | W | Status | Charge power reported by the bike (resolution 100 W) |
| Battery power | kW | LiveData (type 22) | Power into or out of the battery in **whole kW**, **negative while charging**. Coarse: at 2.1 kW charge power it alternates between −1 and −2 |
| Charge time remaining | min | Status | Time to the **charge target** as estimated by the bike – the same value as in the Zero app |
| Range | km | computed | Estimated remaining range, computed from the state of charge the same way as the Zero app (see [Range](#range)) |
| Charge target | % | Charge config (type 21) | Configured charge target; only with the **"Extended polling"** switch |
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

Values marked **"(raw)"** (energy consumed, consumption, torque, regen, brake regen) have an
unconfirmed scale. They are disabled by default and serve reverse engineering.

### Range

The bike does not send a range over BLE. The Zero app computes it from the state of charge and fixed factors
built into the bike's firmware (packet type 23, see [PROTOCOL.md](PROTOCOL.md#type-23--rangeestimation-15-bytes)):

`range = SoC/100 × route × 100 % (new battery) × ride style × temperature × terrain`

The ESP does the same. Route, ride style, temperature and terrain are settings in the app, so they are
**select** entities here (category *config*, kept across restarts):

| Entity | Options (factor) |
|---|---|
| Range route | City (179 mi), Highway (109 mi), **City/Highway (135 mi)**, Freeway (90 mi), City/Freeway (120 mi) |
| Range ride style | **Conservative (100 %)**, Aggressive (90 %) |
| Range temperature | Cold (90 %), **Mild (95 %)**, Warm (100 %) |
| Range terrain | **Flat (100 %)**, Hill (90 %) |

Defaults in bold. Example: 80 % SoC, City/Highway, Conservative, Mild, Flat → 0.8 × 135 × 0.95 = 102.6 mi ≈
165 km. Like the app, the ESP rounds the miles and cuts off the km decimals, and caps the range at 100 % SoC.
The defaults differ from a freshly installed app (City, Conservative, Cold, Flat). The range is published in km; Home Assistant converts it if your unit system uses miles.

The factors are built in. With **"Extended polling"** on, the ESP also reads them from the bike (type 23) and
uses those; the log says whether they match the built-in values. The estimate follows the state of charge
of the whole system, so it includes a Power Tank, but it does not know your riding history – treat it as
the same rough guide the app gives.

### Two batteries (Power Tank)

The bike sends only combined values over BLE. Its firmware keeps up to 6 battery packs internally (the Power
Tank is one of them), but every value it sends combines all packs. Packets 4 (*PowerPack*) and 5
(*BatteryStatus*) are not implemented on Gen3 (the bike replies with a resend request). Values per pack exist
only on the CAN bus.

## Controls

| Entity | Type | Function |
|---|---|---|
| BLE connection allowed | switch | off = disconnect and free the bike for the phone |
| Learn mode (search for bike) | switch | Learn the bike address (5 min) |
| Pairing code | text | 6-digit passkey from the dash |
| Confirm pairing (comparison code) | button | Confirm a numeric comparison |
| Extended polling (charge target, range) | switch | Also poll types 21 and 23 (charge target, range factors from the bike) |
| Range route, Range ride style, Range temperature, Range terrain | select | Settings for the [range](#range) estimate |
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
