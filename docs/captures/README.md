# Packet captures

## 2024-srf-charge.jsonl

A short AC charge of a 2024 SR/F (protocol version 29.0.0) at about 2.1 kW, from connect over charge start
(38 %) until the wallbox stopped it (50 %). Recorded with `zero-srf.yaml`, "Extended polling" on and "Debug Raw
packets as HA event" on. In addition, "Debug Request all read packets" was pressed every 5 minutes.

One JSON object per line, `t` is seconds since the start of the recording:

```json
{"t":211,"type":3,"hex":"35 33 38 ..."}
{"t":305,"ref":"wallbox_power_kw","value":"2.166"}
```

* `type` / `hex`: packet type and payload of every packet received from the bike (no header, CRC or end
  marker; the requests sent by the ESP are not included). Type 2 is RESEND, i.e. "request not understood".
* `ref` / `value`: reference readings of the wallbox (AC side) to compare with the values from the bike.

The poll cycle in this recording still asked for type 27, which was then believed to be the charge
configuration. It is the Starcom registration; the charge configuration is type 21 (see
[PROTOCOL.md](../PROTOCOL.md)).

Removed before publishing: the VIN (status bytes 0–16, replaced by `538` and `X`), the name of a custom ride
mode (type 18, replaced by `CUSTOM`), wall clock times and all other Home Assistant data. The passcode-like
status bytes and the GPS position are zero.
