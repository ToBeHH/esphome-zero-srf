# Pairing

🇬🇧 English · 🇩🇪 [Deutsch](PAIRING.de.md)

## Good to know first: only one pairing slot

The Zero can have **only one device paired at a time**. The owner's manual says so ("To pair a different
phone, you must first unpair the current one"), and this has been confirmed on the bike. If you pair the ESP32,
your phone loses its pairing – and with it the Zero app and ZeroNavBridge.

Independently of that, there is only **one active BLE connection**. While the ESP is connected, the phone cannot
get through. For this there are:

* the **"BLE connection allowed"** switch: off = the ESP disconnects and frees the bike
* the `idle_release` option (e.g. `15min`): if the bike is not charging, the ESP disconnects after this time
  and waits for `reconnect_holdoff` before trying again
* when you ride off, the connection drops anyway

## Procedure

Have your phone with Home Assistant at hand and open the *Zero SRF* device.

1. Turn on **"Learn mode (search for bike)"**. The LED blinks slowly in cyan.
   (With a fixed `bike_mac` you can skip this step.)
2. On the bike: ignition on, side stand down → hold **MODE** for 1 s → *Preferences* → go right to
   *Bluetooth* → **Pairing: Yes**. The dash shows the Bluetooth name `ZERO_xxxxx`.
3. The ESP finds the bike (the name starts with `name_prefix`, set to `ZERO_` in `zero-srf.yaml`), stores the
   address and connects. The LED pulses blue.
4. The dash shows a **6-digit code**. The LED blinks purple and **"Pairing waiting for code"** is on.
   Type the code into the **"Pairing code"** text field within **~30 s** and confirm.
5. The **"Last event"** sensor shows *Link encrypted* → *Terminal I/O ready* → *Protocol version* →
   *Bike: …* one after another. The LED lights up green (pulsing while charging).

From then on, the ESP connects automatically as soon as the bike is in range and its Bluetooth is active.

### Variant: comparison code

If the bike instead shows a code to be **confirmed** (numeric comparison), it appears in the log and in
"Last event". If it matches the dash: press the **"Confirm pairing (comparison code)"** button.

### Entering the code in advance

The code can also be typed in before the ESP asks for it (it is kept for 3 min).

## Failed attempts

A failed pairing blocks new attempts for 1 → 2 → 4 → 8 → 16 min so that the bike is not flooded with requests.
**"Reconnect"** lifts the block immediately.

| Symptom | Solution |
|---|---|
| Auth error `0x06` / *ENC_FAIL* after a previously working connection | The bike has forgotten the bond (e.g. because the phone was paired again). **"Delete bond"**, then pair again |
| Pairing fails immediately with MITM | Try `security_level: no_mitm` (see [CONFIGURATION](CONFIGURATION.md)) |
| ESP does not find the bike | Is pairing active on the dash? Is the name in the log under advertisements? Check "Bike RSSI" |
| A different bike is paired | **"Forget bike"** deletes the address and bond, then use learn mode |

## Entering the code via push notification (optional)

With the Companion app, HA can ask for the code; template:
[`examples/home-assistant/pairing-code-automation.yaml`](../examples/home-assistant/pairing-code-automation.yaml).
Adjust the entity IDs and the `notify` service.
