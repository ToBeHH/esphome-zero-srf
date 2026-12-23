# Zero Gen3 – Bluetooth protocol

🇬🇧 English · 🇩🇪 [Deutsch](PROTOCOL.de.md)

Summary of what this component uses, with source and verification status.
**V** = verified on the author's own bike (SR/F MY2024), **T** = checked against a reference by a unit test,
**S** = only taken from sources.

## Radio and GATT

| Topic | Finding | Source | Status |
|---|---|---|---|
| Radio | BLE (not Classic SPP like Gen2) | ZeroLogs | V |
| Name | `ZERO_` + number (uppercase), public address with Telit OUI `00:80:25` | Android HCI log | V |
| Pairing | Legacy pairing (no LE Secure Connections), passkey: the dash shows 6 digits, the peer enters them | HCI log, manual | V |
| Pairing slot | The bike holds only one pairing at a time | Owner's manual, test on the bike | V |
| Service | `0xFEFB` (Telit/Stollmann *Terminal I/O*) | ZeroBLE, ZeroLogs | V |
| Characteristics | `0000000x-0000-1000-8000-008025000000`: **01** TX (write w/o resp), **02** RX (notify), **03** credits to bike (write), **04** credits from bike (indicate), **09** MTU RX (write), **0A** MTU TX (indicate) | ZeroBLE `Connection.kt` | V |
| ATT MTU | The phone requests 247, the bike answers **158** | HCI log | V |
| Setup order (ZeroLogs app) | MTU → CCCD 0A → CCCD 04 → CCCD 02 → credits on 03. **Char 09 is not written** | HCI log | V |
| Encryption | CCCD writes without encryption are rejected (Insufficient Authentication) | ZeroLogs | S |

## Flow control (Terminal I/O)

Credit-based. Each side grants the other credits (1 byte via char 03 or 04). Every notification on 02 consumes
a credit of the ESP, every write on 01 a credit of the bike. The component grants `initial_credits` and tops
up to this value again once at most a quarter is left.

## Frame format

```
F1 F2 F4 F8 | u32 blocks | u16 type | u16 counter | payload (padded to 4 bytes) | u32 CRC | F8 F4 F2 F1
```

* Little endian. "blocks" = payload length / 4.
* CRC: standard CRC-32 (zlib) from the start marker to the end of the payload. **T** against the ZeroLogs
  example `f1f2f4f8 00000000 0100 0000 bd9067f9 f8f4f2f1` (request type 1).
* Read request = frame with an empty payload and the desired type. Counter 0.
* A frame can be spread over several notifications; the parser reassembles it and, on garbage,
  resynchronizes on the start marker ("Resyncs" counter).

## Packet types

| Type | Name | Direction | Decoder | Status |
|---|---|---|---|---|
| 1 | ProtocolVersion | read | major/minor/patch | S (ZeroNavBridge requires major ≥ 29) |
| 3 | Status | read | yes, see below | V (VIN, model, SoC, charging plausible) |
| 4 | PowerPack | read | – | not implemented on Gen3: the bike replies with type 2 (RESEND), empty body (Gen2 only) |
| 5 | BatteryStatus | read | – | not implemented on Gen3, as type 4 |
| 6 | MainBoard | read | hex only | the 2024 SR/F (protocol 29.0.0) replies with type 2 (RESEND) only |
| 10 | DashStats | read | hex only | the 2024 SR/F replies with type 2 (RESEND) only |
| 11–13 | ControlUnits, ErrorCodes, FactoryModes | read | hex only | answered, see [below](#other-types-answered-by-the-2024-srf) |
| 16, 18 | DisplayConfig, ModeConfig | read | hex only | answered, see below |
| 21 | ChargeConfig | read | yes, see below | V (2024 SR/F; number from the app source, [#3](https://github.com/ToBeHH/esphome-zero-srf/pull/3)) |
| 22 | LiveData | read | yes | V (odometer plausible) |
| 23 | RangeEstimation | read | yes, see below | V (2024 SR/F, protocol 29.0.0: same factors as firmware r30/r46) |
| 32 | FeatureConfig | read | hex only | answered, see below |

All other types (writing modes, charge schedule, time, navigation, firmware …) are **not reachable** in the
code: `request_packet()` rejects everything outside this list.

### Type 3 – Status (≥ 70 bytes)

| Offset | Length | Content |
|---|---|---|
| 0 | 18 | VIN (ASCII, null-terminated) |
| 18 | 17 | Manufacturer |
| 35 | 16 | Model |
| 51, 52 | 1 | unknown (logged as `b51`, `b52`) |
| 53 | 1 | Charger plug (≠ 0) |
| 54 | 1 | charging (≠ 0) |
| 55 | 1 | SoC in % (up to about 110 with Extended Range) |
| 56 | 1 | unknown (`b56`) |
| 57 | 1 | ready to ride (≠ 0) |
| 58–65 | 8 | **passcode-like field – is masked** |
| 66 | 2 | Charge power, s16 × 100 W |
| 68 | 2 | Charge time remaining in min |
| 70 | 2 | unknown; 2024 SR/F: `A5 A5` before charging started, `0B 00` while and right after charging |

During a charge on a 2024 SR/F (AC, about 2.1 kW) `b51` = `01`, `b52` = `0B` and `b56` = `01` did not change.
The plug flag (53) is set as soon as the cable is connected and stays set when the wallbox pauses the session.
About 10 s after charging ends the bike drops the BLE connection.

### Type 22 – LiveData (≥ 39 bytes)

| Offset | Type | Content |
|---|---|---|
| 0 | u32 | Odometer × 100 m |
| 4 | s32 | consumed energy (scale unclear) |
| 8 | s16 | consumption (scale unclear) |
| 10 | s16 | speed km/h × 100 |
| 12 | s32 | lean angle ° × 10 (left negative) |
| 16 | s16 | battery power in **whole kW**, summed over all packs; **negative while charging** (−1/−2 at 2.1 kW charge power, 0 when charging has stopped) |
| 18, 22, 26 | s32 | torque, regen, brake regen (scale unclear) |
| 30, 34 | s32 | longitude, latitude in rad × 1e8 |
| 38 | u8 | SoC % |

### Type 23 – RangeEstimation (15 bytes)

Not a range reading, but 15 fixed factors built into the MBB firmware (the same in firmware r30 and r46):
`B3 6D 87 5A 78 64 5A 50 64 5A 5A 5F 64 64 5A`

A 2024 SR/F with protocol 29.0.0 sends exactly these bytes, followed by one padding byte with an arbitrary value
(seen `FF`, `00`, `02`, `30`; 16 bytes in the frame).

| Byte | Content |
|---|---|
| 0–4 | route range in miles: city 179, highway 109, city/highway 135, freeway 90, city/freeway 120 |
| 5–7 | capacity new / midlife / old: 100 / 90 / 80 % |
| 8–9 | ride style conservative / aggressive: 100 / 90 % |
| 10–12 | temperature cold / mild / warm: 90 / 95 / 100 % |
| 13–14 | terrain flat / hill: 100 / 90 % |

The app computes the range itself:
`range = SoC/100 × route × cap_new/100 × ride_style/100 × temp/100 × terrain/100`.
Route, ride style, temperature and terrain are app settings; only `cap_new` is used. The ESP does the same
(sensor "Range", see [ENTITIES.md](ENTITIES.md#range)). The unit is miles (confirmed from the app source,
[#3](https://github.com/ToBeHH/esphome-zero-srf/pull/3)). In km mode the app rounds the miles and shows
`(int)(miles × 1.60934)`, capped at the value for 100 % SoC.

### Type 21 – ChargeConfig (≥ 6 bytes)

`[0]` enabled · `[1]` storage mode · `[2]` charge target % · `[3]` overcharge · `[4]` recurring · `[5]` override

The Zero app calls these fields `enabled, inStorageMode, socCalcValue, hardTarget, recurringCharge,
chargingOverride`; the names used here are those of ZeroBLE.

A 2024 SR/F (protocol 29.0.0) replies `01 00 55 00 00 00 00 00`: enabled, target 85 %, everything else off
(the last two bytes are padding).

ZeroBLE uses type 27 for this packet. In the app's packet list 27 is the Starcom registration, and a 2024
SR/F answers it with type 2 (RESEND) only. The ESP does not request it any more.

A polled type that the bike answers only with RESEND (after the request and two resends) is left out of the
poll cycle until the next connection.

### Other types answered by the 2024 SR/F

Read once each during a charge (protocol 29.0.0). Only the structure that is visible in the data is listed;
the meaning of the values is unknown, and nothing is decoded.

| Type | Length | Observation |
|---|---|---|
| 11 | 120 | entries with two ASCII part numbers each (control units) |
| 12 | 68 | 4 zero bytes (no error codes?), then what looks like leftover buffer content of the type 11 reply |
| 13 | 112 | 5 ride mode records of 22 bytes (12-byte ASCII name + 10 bytes of settings) + 2 bytes |
| 18 | 112 | same layout as type 13, with the modes as configured on this bike (including custom mode names) |
| 16 | 8 | `02 09 05 06 00 00 00 00` |
| 32 | 96 | u32 count (15), 15 records of 6 bytes starting with the index 0–14, 2 bytes |

Types 4, 5, 6, 10 and 27 (Starcom registration) are answered with type 2 (RESEND) only. A recording with the
payloads of a whole charge is in [captures/](captures/README.md).

## Open questions

* ~~Separate values for the main battery and the Power Tank~~ – not available over BLE, only on the CAN bus
  ([#2](https://github.com/ToBeHH/esphome-zero-srf/issues/2))
* Meaning of `b51`, `b52`, `b56` in the status packet
* Scale of the "(raw)" values in LiveData (except battery power: whole kW)
* ~~Whether the 2024 SR/F sends the same RangeEstimation (23) factors as firmware r30/r46~~ – yes, identical
* ~~Sign of the battery power in LiveData~~ – negative while charging

Contributions with hex dumps are welcome, see
[DEBUGGING.md](DEBUGGING.md#raw-data-for-unknown-packets).

## Sources

* [Belkaar/ZeroBLE](https://github.com/Belkaar/ZeroBLE) (`Connection.kt`, `BasePacket.kt`, `StatusPacket.kt`, `LiveDataPacket.kt`, `ChargeConfigPacket.kt`)
* [zerologs.bike/learn/bluetooth-protocol](https://zerologs.bike/learn/bluetooth-protocol)
* [zerologs.bike/learn/gen3-log-format](https://zerologs.bike/learn/gen3-log-format)
* Telit Terminal I/O Profile Specification
* CVE-2026-1354 / ICSA-26-111-06 (forced pairing up to firmware 44)
