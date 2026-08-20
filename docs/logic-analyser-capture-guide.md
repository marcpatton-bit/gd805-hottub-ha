# Sniffing the Hot Tub Panel Bus with PulseView

A step-by-step for capturing and decoding the GD-805 panel ↔ GD-805A2 main-board
bus using the Youmile 24MHz 8-channel logic analyser.

---

## What you've already established

The 6-wire panel connector on the main board (measured with the multimeter):

| Wire   | Reading | Best guess            |
|--------|---------|-----------------------|
| Blue   | 5.05V   | **+5V rail** (leave)  |
| Black  | 0V / rings to chassis | **GND** |
| Green  | 4.0V (idles high)     | **CLK** (strong candidate) |
| White  | 2.42V   | DATA candidate        |
| Yellow | 2.8V    | DATA candidate        |
| Red    | 2.8V    | DATA candidate        |

Goal tomorrow: confirm which line is the clock, which is data, and capture
a button press as decoded bytes.

No level shifter needed for sniffing — the analyser is 5V tolerant. Clip
straight onto the bus.

---

## Step 1 — Install PulseView

1. Go to **sigrok.org** → Downloads → PulseView.
2. Install the Windows build (includes the sigrok libraries).
3. Don't open it yet — do the driver step first.

## Step 2 — Driver setup with Zadig (Windows)

The FX2 analyser needs the WinUSB driver or PulseView won't see it.

1. Download **Zadig** from zadig.akeo.ie.
2. Plug the analyser into USB.
3. Run Zadig. **Options → List All Devices.**
4. In the dropdown find the device — it shows as something like
   **"Unknown Device"**, **"USB Analyzer"**, or **"fx2lafw"**.
   (If unsure: unplug, note which entries vanish, replug.)
5. In the driver box to the right of the green arrow, select **WinUSB**.
6. Click **Replace Driver** (or Install Driver). Wait for success.
7. Done. This is a one-time setup.

## Step 3 — First launch

1. Open PulseView.
2. Top-left device dropdown → select **"fx2lafw (generic driver)"**.
   If it's not there, click the dropdown → **Scan for devices**.
   If still absent, re-check the Zadig step.
3. You should see channels D0–D7 (some builds label them CH0–CH7).

---

## Step 4 — Clip onto the bus

Tub powered ON (it's safe — passive listening can't disturb anything).

Clip the hooks onto the panel connector pins (or the exposed pins of your
Y-cable break-out). Suggested map — write down what you actually use:

| Analyser | Clip to | Signal          |
|----------|---------|-----------------|
| CH1 (D0) | Green   | CLK candidate   |
| CH2 (D1) | White   | DATA candidate  |
| CH3 (D2) | Yellow  | DATA candidate  |
| CH4 (D3) | Red     | DATA candidate  |
| GND      | Black   | Ground (essential) |

Leave Blue (+5V) unclipped — you don't need it.

**Tip:** clip GND first and make sure it's solid. A floating ground gives you
garbage on every channel.

---

## Step 5 — Capture settings

1. **Sample rate:** set to **1 MHz** to start. (Plenty for a slow panel bus;
   avoids the USB lock-ups these clones get at 24MHz.)
2. **Sample count / depth:** set to **1 M samples** → that's ~1 second of capture
   at 1MHz. Enough to catch a button press.
3. No trigger for the first run — just free-run capture.

## Step 6 — First capture (find the clock)

1. Click **Run**.
2. While it's capturing, **press one panel button** (e.g. jets).
3. Look at the traces:
   - The line that shows a **steady, regular square wave** = **CLK**.
     (Likely Green, confirming your guess.)
   - A line that **toggles in bursts, changing around the clock activity** = **DATA**.
   - Lines that sit flat = not the bus (backlight, enable, present, etc.).
4. Note which channel is CLK and which is DATA.

If the bus only comes alive briefly when you press a button, use a trigger:
set the DATA (or CLK) channel to trigger on a **falling edge**, hit Run, then
press the button — PulseView captures around the event.

---

## Step 7 — Decode to bytes

1. Click the **green "Add protocol decoder"** icon (top toolbar).
2. Search and add **SPI**. (It's a clocked CLK+DATA bus, so the SPI decoder
   fits even though it's not "real" SPI.)
3. Click the decoder's name in the trace area to open its options and set:
   - **Clock (CLK):** the channel you found = clock
   - **MOSI:** the DATA channel (panel → board). Try this first.
   - **MISO:** leave unset for now (or assign a second data line if one exists)
   - **CS#:** leave as "unassigned" to start
   - **Bit order:** try **MSB-first** first
   - **CLK edge / SPI mode:** try **rising** first; if bytes look wrong, cycle
     through the 4 modes (CPOL/CPHA) until frames look clean and consistent
4. You should now see **hex bytes** decoded above the waveform.

---

## Step 8 — Decode the buttons

This is the fun part — building the command map.

1. Capture with **no button** pressed → note the idle/background bytes
   (there's often a repeating "heartbeat" frame).
2. Capture each button **one at a time**: jets, filtration, light, ozone,
   temp up, temp down, etc.
3. For each, note **which byte(s) change** vs idle. That difference is the
   command for that button.
4. Also watch the **board → panel** direction (the other data line, if there is
   one) — that carries **status**: current temperature, pump/heater on/off.
   Those become your Home Assistant sensors.

Write it up as a table:

| Button      | Frame (hex)              | Changing byte |
|-------------|--------------------------|---------------|
| idle        | e.g. `A5 00 00 5A`       | —             |
| jets        | e.g. `A5 01 00 5B`       | byte 2 = 01   |
| light       | ...                      | ...           |

Once you have that table, we know the protocol and can move to making the
ESP32 replay these frames — that's the jump from monitoring to control.

---

## Step 9 — Save your work

- **File → Save** saves the capture as a `.sr` file. Save each button capture
  with a clear name (`jets.sr`, `light.sr`, `idle.sr`).
- Even better: export the decoded output, or just screenshot the decoded row.
- Send me the hex — idle frame plus a few button frames — and I'll help you
  crack the structure (identify command bytes, any checksum, frame framing).

---

## Troubleshooting

- **All channels garbage / noise:** ground not connected properly. Re-seat the
  Black GND clip.
- **PulseView doesn't see the device:** redo Zadig (WinUSB), replug, Scan for
  devices.
- **Bytes look scrambled but there IS a clock+data:** wrong SPI mode or bit
  order. Cycle CPOL/CPHA (4 combos) and toggle MSB/LSB-first.
- **Software locks up:** lower the sample rate (1MHz is fine; don't use 24MHz).
- **Clock found but no data line responds to buttons:** the panel→board data
  may be on a line you haven't clipped. Move a spare clip to another candidate
  and re-capture.

---

## After the capture

Once we have the command map and status frames decoded, the plan is:
1. ESP32 + ESPHome emulates the panel (parallel inject first, MITM if needed).
2. Expose a `climate` entity + pump/light switches + temperature sensor to
   Home Assistant.
3. Keep the mainboard in charge of heater/flow safety — ESP32 only sends the
   same button/command frames the panel would.

The level shifter you bought comes back into play at that stage, when the ESP32
is the permanent device driving the bus at 3.3V.
