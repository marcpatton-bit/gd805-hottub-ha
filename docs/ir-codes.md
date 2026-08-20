# GD-805 Hot Tub — IR Code Map

All buttons are **NEC protocol**, sharing a single address. Captured from the
original handset with a KY-022 IR receiver into ESPHome `remote_receiver`
(`dump: all`), decoded cleanly as NEC.

| Function          | NEC address | NEC command | Notes                                    |
|-------------------|-------------|-------------|------------------------------------------|
| Power             | `0xF708`    | `0xBD42`    | Context-dependent — see lock behaviour   |
| Heater            | `0xF708`    | `0xB14E`    | Auto-starts circulation pump (flow interlock) |
| Circulation Pump  | `0xF708`    | `0xEC13`    |                                          |
| Light             | `0xF708`    | `0xE817`    |                                          |
| Air Jets          | `0xF708`    | `0xE01F`    |                                          |
| Bottom Jets       | `0xF708`    | `0xA15E`    |                                          |

## Alternate decodings (same waveforms, other protocol lenses)

The receiver's `dump: all` also reports these — they are the **same signals**,
not different codes. Recorded here only to avoid future confusion, since an
earlier capture read the LG form and mislabelled the rest as "UNKNOWN, 34 bits".

| Function | LG (32-bit) form |
|----------|------------------|
| Power    | `0x10EF42BD`     |
| Heater   | `0x10EF728D`     |
| Circ Pump| `0x10EFC837`     |
| Light    | `0x10EFE817`     |
| Air Jets | `0x10EFF807`     |
| Bottom Jets | `0x10EF7A85`  |

## Behavioural notes (firmware quirks that affect automation)

1. **Power is context-dependent.** When the panel has auto-locked, the first
   Power press *unlocks only* (does not power down). A second press, while
   unlocked, actually toggles power. Automations must know the lock state
   before sending Power, or they risk powering the tub down when they meant
   to wake it.

2. **Heater implies pump.** Pressing Heater auto-starts the circulation pump
   if it isn't already running (heater-without-flow interlock in the tub's own
   firmware). Automations never need to sequence pump-then-heater themselves.

3. **When locked, only Power is accepted.** Other buttons are ignored until an
   unlock press. Wake-then-act: if panel is locked, send Power (unlock), wait
   the settle time, then send the real command.

## Address byte order

`0xF708` is the 16-bit form the NEC decoder reported and is the **confirmed
working** value. (If ever porting to a different library that wants the
reversed order, the byte-swapped form would be `0x08F7` — not needed here.)
