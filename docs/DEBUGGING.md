# Debugging

🇬🇧 English · 🇩🇪 [Deutsch](DEBUGGING.de.md)

## Where to find the logs

| Method | Command / location |
|---|---|
| ESPHome Device Builder | Device `zero-srf` → **Logs** → *Wirelessly* |
| Command line | `esphome logs zero-srf.yaml --device <IP>` |
| Capture to a file | `tools/capture-log.sh <IP> [seconds]` → `zero-srf-<timestamp>.log` |
| USB (boot log, crash) | `esphome logs zero-srf.yaml --device /dev/ttyUSB0` |

The component logs under the tag **`zero_ble`** at DEBUG level. `esp32_ble_client` and `ble_client` are also
set to DEBUG, the rest to INFO so that the log stays readable (`logger: logs:` in `zero-srf.yaml`).

There is no web interface – logs are only available through the encrypted API.

## Debug switches in Home Assistant

| Entity | When to use it |
|---|---|
| **Debug Hex dump in log** | Values are missing/wrong, or you are investigating new packet layouts. Logs every frame (TX and RX) completely as hex |
| **Debug Raw packets as HA event** | Collect data in HA over a longer period. Developer tools → Events → listen to `esphome.zero_srf_packet` |
| **Debug Packet type** + **Debug Request packet type** | Request one specific packet (e.g. 6 MainBoard, 23 RangeEstimation) |
| **Debug Request all read packets** | Request every known read type once |
| **Extended polling (charge target, range)** | Also read charge target (27) and range (23) cyclically |

The debug sensors (Frames OK, CRC errors, resyncs, credits, connections, bonds, heap, packet statistics) show
the state without a log. They are categorized as *diagnostic*, and some are disabled by default.

## What a successful connection looks like in the log

```
[zero_ble] Bike found: 00:80:25:xx:xx:xx 'ZERO_xxxxx' (RSSI -71) - address saved, connecting...   (learn mode)
[zero_ble] ATT MTU 158 -> TX chunk ...
[zero_ble] ---- GATT dump ... ----                        (first connection only)
[zero_ble] Link encrypted (auth_mode 0x.., stored bonds: 1)   (preceded by a passkey request the first time)
[zero_ble] GATT op ... subscribe MTU TX (0A) / Remote Credits (04) / UART RX (02), grant initial credits (03)
[zero_ble] Terminal I/O ready (ATT MTU 158, chunk ..., credits local 32 / remote ...)
[zero_ble] >> Request type 1 (ProtocolVersion) ...
[zero_ble] << Packet type 1 (ProtocolVersion), counter 0, payload .. bytes
[zero_ble] Status: SoC 75 %, plugged in YES, charging YES, ready NO, charge power 3300 W, time remaining 95 min [b51=.. b52=.. b56=..]
```

## Typical problems

| Message / symptom | Cause | Fix |
|---|---|---|
| BLE status stays "Searching for bike" | Bike Bluetooth is off (ignition off, not charging) or out of range | Turn the ignition on / plug in the charging cable, check "Bike RSSI", mount the ESP closer |
| "No bike paired" | No address stored | Learn mode ([PAIRING.md](PAIRING.md)) or set `bike_mac` |
| Auth fail `0x06` / *ENC_FAIL* | The bike no longer has the bond | **Delete bond**, pair again |
| Pairing fails immediately | MITM is not supported | `security_level: no_mitm` |
| "Terminal I/O service 0xFEFB incomplete" | Different dash/different firmware | Post the GATT dump from the log in an issue |
| CCCD … status `0x05`/`0x0F` | Encryption is missing | Pair again |
| "No response to type 3 … remote credits 0" | The bike does not grant send credits | Check the "GATT op …" log lines, try `write_mtu_char: true` if needed |
| CRC error with "end marker comes BEFORE the CRC" | Gen2 layout instead of Gen3 | Post a hex dump in an issue |
| "SoC … implausible" | Value > 120 % → the layout does not fit | Post a hex dump in an issue |
| Connection drops every few minutes | Radio link, WiFi coexistence | Check the RSSI, move the ESP; watch "Debug Free heap" |
| ESP reboots | Heap/watchdog | Boot log via USB, "Debug Largest heap block" |

## Raw data for unknown packets

This is how to collect useful data, e.g. to decode the separate battery values (types 4/5):

1. Wait until **Bike connected** is on.
2. Turn on **Debug Hex dump in log** and capture the log (`tools/capture-log.sh`).
3. Set **Debug Packet type** to the desired type and press **Debug Request packet type**. Do this 2–3 times
   per type.
4. Repeat in a **different state** (different state of charge, charging/not charging, ignition on/off) –
   only the comparison shows which byte means what.
5. Note the state of charge shown by the Zero app/dash at the same time.

The passcode field of the status packet is always masked (`mask_sensitive: true`). **Still, check before
publishing:** redact VIN, GPS coordinates (LiveData offsets 30–37) and bike MAC.

## Bug reports

Please use the template under *Issues → Bug report*. The following is needed:

* ESPHome version, board, version of this component (`project.version`)
* Bike model, model year, firmware (MBB/BMS) and protocol version (sensor)
* Values of the debug sensors (Frames OK, CRC errors, resyncs, connections, packet statistics)
* Log starting at the connection setup, with hex dump, sensitive data redacted

## Unit test

The protocol part (`zero_protocol.h`) has no ESPHome dependencies:

```bash
cd zero_srf/test
g++ -std=c++17 -Wall -Wextra -I../components/zero_ble test_protocol.cpp -o test_protocol && ./test_protocol
```

On every pull request and every push to `main`, CI (`.github/workflows/ci.yml`) runs the test, validates
`zero-srf.yaml` with `esphome config` and builds the firmware with `esphome compile`.

## Capturing Bluetooth traffic on the phone (advanced)

To capture the communication of the official app (Android):

1. Developer options → **Enable Bluetooth HCI snoop log** (set to "Enabled", not "Filtered").
2. Turn Bluetooth off and on, connect the Zero app, open the view you are interested in.
3. Create a bug report (`adb bugreport`). Open the file `FS/data/misc/bluetooth/logs/btsnoop_hci.log` inside
   it with Wireshark.

Samsung sometimes only stores a summary without payload data (`BTSNOOP_LOG_SUMMARY` in the dumpstate). In that
case, turn off socket mode in the Samsung developer options or use the hex dump of the ESP.
A bug report contains a lot of personal data – **never publish it in full**.
