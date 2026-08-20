# GD-805 Hardware Reference

Reverse-engineering notes for a generic Chinese spa/hot-tub control system
built around the **GD-805** panel and **GD-805A2** mainboard. No published
protocol exists for these boards; everything here was determined empirically.

## Boards

- **Control panel:** GD-805 / silkscreen GD-805B, dated 2017-04-19.
  Front: ~8 spiral/coil membrane touch pads (MEM, TUN, filtration, jets,
  light, ozone, temp), an IR receiver (3-pin, through-hole), LCD glass.
  Rear: own 64-pin QFP MCU, a 74HC165 parallel-in/serial-out shift register
  (button scanner), 8050 transistor, HYDZ buzzer, one white 6-pin connector.
- **Mainboard:** GD-805A2, dated 2020-02-26. ATmega QFP. Silkscreen O3, LI,
  HEAT SW 5K, TV, MP3/BT.
- **Transformer:** Bestking W4080ET / GD1001, 230V primary, 12V + 2x10.5V
  secondaries.
- **Audio daughterboard:** Bluetooth + IR, 24.000MHz crystal — spa "entertainment"
  pack, not relevant to control.

## The panel cable (the key discovery)

Only ONE cable leaves the panel, into the mainboard. Front-panel silkscreen
gives the pinout:

```
GND  IR  CS  DATA  WR  +5V
```

This proves the cable is an **HT1621-style LCD driver interface plus an IR
line** — NOT an inter-MCU command bus. Buttons are read *locally* by the panel
MCU via the 74HC165 and are not present on this cable. Logic-analyser mapping:
`D3 = WR`, `D2 = DATA`, `D1 = CS`.

Powered readings on the interposer (inline pass-through cable, non-destructive):
Black=GND, Blue=5.05V, Green=4.0V, White=2.42V, Yellow=2.8V, Red=2.8V.

## Control method: IR injection

Because the panel has an IR receiver whose demodulated output runs on the
cable's **IR** line, every remote function has an IR code. Injecting those
codes onto that line is far simpler than bus injection, button-pad soldering,
or LCD-segment decoding.

### Confirmed working injection

- **Direct-drive:** ESP32 **GPIO25 -> panel S pad** (where the IR receiver
  output sits). IR receiver removed. No transistor needed.
- **Polarity:** `inverted: true` (matches the receiver's active-low,
  idle-high output). `inverted: false` does NOT trigger the MCU — this was the
  cause of all early failures.
- **Level safety:** the S pad idles at ~3.3V (measured 3.51V), pulled up by
  the panel, so a direct GPIO connection is safe for the ESP32.
- **Carrier:** the line carries the *demodulated* signal, so no 38kHz carrier
  is wanted. (The panel MCU reads the mark/space envelope, so a residual
  carrier is harmless, but the working config sends none.)
- **Ground:** ESP32 GND must be common with the panel's low-voltage GND.

## State feedback

Two independent signals, serving different jobs:

1. **Mains power monitoring (state — what is on).** A clip-on CT + energy
   monitor (POFET/Tuya 80A, via LocalTuya) on the tub's main live. Loads are
   distinct: heater ~3kW, each pump ~2250W, so total draw decodes into
   off / pumping / heating. This is ground truth and immune to panel lock
   state. NOTE: a single aggregate CT cannot distinguish *which* of several
   similar ~2250W pumps is running when more than one is on.

2. **LCD backlight sense (lock/wake detection).** The backlight rail measures
   ~2.8V when the panel is awake and 0V when off — safe to read directly on a
   GPIO (no divider/opto needed). Primary use is knowing whether the panel
   will accept a non-Power IR command or needs an unlock press first.
   (Open question: does the backlight stay at 2.8V when the panel *auto-locks*
   but the tub keeps running? If so it distinguishes off vs on but not
   locked vs unlocked — the power sensor covers that gap.)

## Safety principles observed throughout

- Tub powered OFF at mains for any wiring.
- All signal work strictly on the low-voltage +5V/GND/IR/CS/DATA/WR side,
  never near the mains terminal block.
- ESP32 powered from its own USB supply, never the tub's 5V rail; always
  share a common ground.
- The ESP32 never drives the heater directly — the mainboard retains its own
  flow/heat safety interlocks.
- The CT-clamp install is the one mains-side task; recommended for an
  electrician.
