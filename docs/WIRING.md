# Wiring the status LED (optional)

🇬🇧 English · 🇩🇪 [Deutsch](WIRING.de.md)

> **You do not need the LED.** Everything works without it: connecting, pairing, reading values and Home
> Assistant. You only lose the visual indication. No configuration change is needed, because the ESP cannot
> tell whether an LED is connected. The "Status LED" entities still show up in Home Assistant, they just have
> no visible effect.

Without the LED, Home Assistant gives you the same information:

| What the LED would show | Where to look instead |
|---|---|
| Learn mode | "Learn mode (search for bike)" switch |
| Connecting | "BLE status" |
| Enter the pairing code | "Pairing waiting for code" |
| Connected / charging | "Bike connected", "Charging" |
| Low state of charge | "Battery" |
| Error | "BLE status", "Last event" |

## Parts

| Part | Note |
|---|---|
| 1× WS2812B RGB LED | A ready-made board with a single LED is easiest. The first LED of a strip works too |
| 330 Ω resistor | Recommended, in the data line (220–470 Ω is fine) |
| 100 nF capacitor | Recommended, between VDD and GND close to the LED. Many LED boards already have one |
| 3 wires | Keep them short, especially the data wire |

## Wiring diagram

![Wiring diagram: ESP32 D1 Mini to one WS2812B LED](images/led-wiring.svg)

| ESP32 D1 Mini | Connection | LED |
|---|---|---|
| `5V` / `VCC` | direct | `VDD` (also labeled `5V`, `VCC`) |
| `GND` | direct | `GND` (also labeled `VSS`) |
| `IO16` | through 330 Ω | `DIN` (also labeled `DI`, `IN`) |
| – | not connected | `DOUT` |

* Disconnect the power before you wire anything.
* Connect the data line to the LED **input** (`DIN`), not the output. On a strip, the printed arrows point away
  from the input end.
* Go by the **GPIO number** printed on your board. On the D1 Mini ESP32, `IO16` is where `D4` sits on the
  classic D1 Mini. D1 Mini ESP32 boards have two pin rows per side, and layouts can differ between makers.
* Power: a single WS2812B draws at most about 60 mA (full white), and the configuration runs it at 45 %
  brightness. The `5V` pin of a USB-powered board is enough.

### 3.3 V data signal and 5 V LED

The ESP32 outputs 3.3 V. The classic WS2812B datasheet asks for at least 0.7 × VDD on `DIN`, which is 3.5 V at
a 5 V supply, so a direct connection is slightly outside the specification (the limit differs between LED
variants). It often works anyway. If the LED flickers, shows random colors or stays dark although the wiring is
correct, use one of these:

* **Diode in the supply line** (e.g. 1N4001): anode to `5V`, cathode (the end with the ring) to `VDD` of the
  LED. The LED then gets about 4.3 V, which lowers the limit to about 3.0 V. The capacitor stays on the LED
  side of the diode.
* **Level shifter** in the data line, e.g. a 74AHCT125 powered from 5 V.

### Wemos RGB LED shield

If you stack a Wemos RGB LED shield instead of wiring an LED, set `led_pin: GPIO21` (the `D2` position). Check
which pin your shield revision uses.

## Configuration

These values are in `substitutions` at the top of `zero-srf.yaml`:

| Value | Default | Meaning |
|---|---|---|
| `led_pin` | `GPIO16` | Data pin |
| `led_brightness` | `0.45` | Brightness (0.0 – 1.0) |
| `led_low_soc` | `20` | Below this state of charge (charger not plugged in) the LED turns orange |

Choosing a different pin: avoid GPIO34–39 (input only), GPIO6–11 (flash), GPIO1 and 3 (serial port) and the
strapping pins GPIO0, 2, 5, 12 and 15. On ESP32-WROVER modules, GPIO16 and 17 are used by the PSRAM.

The LED type is set in the `light:` section (`chipset: WS2812`, `channel_colors: GRB`). If red and green are
swapped, change `channel_colors` to `RGB`. For an SK6812, set `chipset: SK6812`; this is untested. Use an RGB
LED, as RGBW versions are untested with this configuration.

## Testing the LED

Without a bike, the LED is normally **off**, so a dark LED does not mean the wiring is wrong. To test it:

1. Turn off the **"Status LED automatic"** switch.
2. In Home Assistant, turn on the **"Status LED"** light and select red, green and blue one after another. This
   checks both the wiring and the color order.
3. Turn **"Status LED automatic"** on again. The automatic colors resume at the next change of state; restart
   the ESP to apply them immediately.

| Problem | Check |
|---|---|
| Stays dark during the test | `DIN` and not `DOUT`? Common ground? Does `led_pin` match the wiring? |
| Wrong colors | `channel_colors` |
| Flickering or random colors | [3.3 V data signal](#33-v-data-signal-and-5-v-led), shorter wires, capacitor |

What the colors mean: [ENTITIES.md](ENTITIES.md#status-led).
