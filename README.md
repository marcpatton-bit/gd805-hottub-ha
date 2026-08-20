# GD-805 Hot Tub → Home Assistant

Full Home Assistant control of a generic Chinese spa / hot tub built around the
**GD-805** control panel and **GD-805A2** mainboard — a sealed unit with no
published protocol — via IR-code injection from an ESP32 running ESPHome, with
state feedback from mains power monitoring.

If you have one of these tubs (they're sold under many brands with an identical
GD-805 panel), this repo should save you the reverse-engineering.

## What works

- On/off, heater, circulation pump, light, air jets, bottom jets — all
  controllable from Home Assistant.
- Panel power-state feedback (LCD backlight sense).
- Mains power monitoring for true state decode *(in progress — see roadmap)*.

## How it works (short version)

The panel talks to the mainboard over a single cable whose silkscreen pinout
(`GND IR CS DATA WR +5V`) revealed it to be an LCD-driver interface plus an IR
line — not a command bus. The panel has an IR receiver, so every function has
an IR code. We capture those codes off the original handset, then have an ESP32
replay them electrically onto the panel's IR line. State that IR can't tell us
(the tub gives no feedback) comes from watching the mains current draw.

The full story — including the wrong turns — is in [`docs/hardware.md`](docs/hardware.md).

## Repo layout

```
esphome/
  hot-tub.yaml            <- CANONICAL. Flash this. Confirmed-working config.
home-assistant/
  state_sensors.yaml      <- Template sensors: decode power draw -> tub state.
docs/
  hardware.md             <- Board/panel teardown, cable pinout, tap points.
  ir-codes.md             <- The NEC code map + firmware behaviour quirks.
  logic-analyser-capture-guide.md  <- PulseView/Zadig walkthrough (how the
                             bus was captured and analysed).
archive/                  <- Superseded approaches, kept for reference:
  hottub_ir_direct_raw.yaml     raw-array direct-drive (pre-NEC)
  hottub_ir_transistor-led.yaml transistor open-collector route
  hottub_ir_led.yaml            over-the-air 38kHz IR-LED route
  hottub_capture.ino            early ESP32 read-only bus-capture sketch
```

## Quick start

1. Wire an ESP32: **GPIO25 → panel IR "S" pad** (IR receiver removed),
   **GND → panel low-voltage GND** (common). The S pad idles ~3.3V, safe for
   a direct GPIO connection. See [`docs/hardware.md`](docs/hardware.md).
2. Put your WiFi/API/OTA secrets in ESPHome `secrets.yaml`.
3. Flash [`esphome/hot-tub.yaml`](esphome/hot-tub.yaml). The six buttons appear
   in Home Assistant.
4. Press **Hot Tub Power**. It works. (If porting to a differently-behaving
   board and it doesn't: the only likely variables are polarity — flip
   `inverted` — and NEC address byte order. See ir-codes.md.)

### Key gotcha: `inverted: true`

The panel's IR line idles high and pulses low (active-low, like the receiver's
own output). The ESP32 must match that — `inverted: true`. `inverted: false`
produces a clean-looking signal on a scope that the panel simply ignores. This
one setting was the difference between "nothing works" and "everything works".

### Optional: panel power-state sensor

The LCD backlight rail reads ~2.8V (on) / 0V (off) and is safe to read on a
GPIO directly — wire the +2.8V wire to **GPIO27**, black to common GND. The
binary sensor is already in `hot-tub.yaml`.

## Roadmap

- [ ] Fit CT clamp + energy monitor (POFET/Tuya 80A via LocalTuya) on the tub
      main live. *Measure the supply cable OD first — the CT jaw is 10mm.*
- [ ] Calibration pass: note the watt draw for each function (off / pump /
      heater / jets). Those readings become the decoder thresholds in
      `state_sensors.yaml`.
- [ ] Draw-to-state template sensor + a verify-and-retry automation
      (send IR → confirm draw changed → if not, unlock and resend).
- [ ] Lock-aware Power toggle: only send Power to change running state when
      the panel is unlocked; otherwise unlock first.
- [ ] HA climate entity once heater-state feedback is proven reliable.
- [ ] Tidy the ESP32 out to a permanent connector outside the tub cabinet.

## Safety

Mains work (the CT install) is the one part to hand to an electrician.
Everything else is low-voltage. Tub off at the mains for any wiring; ESP32 on
its own USB supply with a common ground; never let the ESP32 drive the heater
directly — the mainboard keeps its own flow/heat interlocks. See the safety
section in [`docs/hardware.md`](docs/hardware.md).

## Status

Core build working as of 2026-08. IR control + power-state feedback live;
mains power decode pending hardware.

---
*Reverse-engineered the hard way so you don't have to. No affiliation with the
board manufacturer; "GD-805" names are from the boards' own silkscreen.*
