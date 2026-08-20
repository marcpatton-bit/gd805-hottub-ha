/*
 * Hot Tub Panel Bus Capture Sketch
 * ---------------------------------
 * Passive, read-only listener for the synchronous (clocked) serial bus
 * between the GD-805 control panel and the GD-805A2 main board.
 *
 * Bus: CLK + DATA (like SPI / shift register). We sample DATA on each
 * CLK edge, assemble bytes, and print raw frames as hex over USB serial.
 *
 * WIRING (through your level shifter, 5V bus side -> 3.3V ESP32 side):
 *   Green  (CLK)  -> ESP32 GPIO 25
 *   White  (DATA) -> ESP32 GPIO 26     <-- first candidate; try Yellow then Red if silent
 *   Black  (GND)  -> ESP32 GND         AND level shifter GND (common ground - essential)
 *   Blue   (+5V)  -> leave unconnected. ESP32 powered from its own USB.
 *
 *   Level shifter: HV = tub 5V rail is NOT needed for power, but the shifter's
 *   HV reference pin must see 5V. Take HV from the Blue pin (+5V), LV from ESP32 3V3.
 *   Signals: CLK and DATA go in on the HV side, come out on the LV side to the GPIOs.
 *   Tie all grounds together (tub GND, shifter GND, ESP32 GND).
 *
 * This sketch NEVER drives the bus. Both GPIOs are inputs. It cannot disturb
 * the tub. Safe to run with the tub powered on and working normally.
 *
 * HOW TO USE:
 *   1. Flash. Open Serial Monitor at 115200 baud.
 *   2. Leave the tub idle a few seconds - watch for any steady/background frames.
 *   3. Press ONE panel button. Watch the hex. If bytes appear and CHANGE with
 *      button presses, White is your DATA line. Note which bytes move for which button.
 *   4. If nothing/garbage: move the DATA tap to Yellow (then Red), re-run.
 *
 * TUNING (if output looks misaligned):
 *   - Flip SAMPLE_ON_RISING if bytes look shifted/garbled.
 *   - Change BITS_MSB_FIRST if bit order looks reversed.
 *   - IDLE_GAP_US: gap that marks the end of a frame. Widen if frames run together,
 *     narrow if single frames get split.
 */

// ---------------- Config ----------------
const int PIN_CLK  = 25;   // Green
const int PIN_DATA = 26;   // White (candidate) -> try Yellow, then Red

const bool SAMPLE_ON_RISING = true;   // sample DATA on rising CLK edge
const bool BITS_MSB_FIRST    = true;  // first bit received is MSB of the byte

const uint32_t IDLE_GAP_US = 2000;    // >2ms of no clock = end of frame
const size_t   MAX_FRAME   = 64;      // max bytes buffered per frame
// ----------------------------------------

volatile uint8_t  bitBuf     = 0;
volatile uint8_t  bitCount   = 0;
volatile uint8_t  frame[MAX_FRAME];
volatile size_t   frameLen   = 0;
volatile uint32_t lastEdgeUs = 0;
volatile bool     overflow   = false;

void IRAM_ATTR onClockEdge() {
  uint32_t now = micros();
  lastEdgeUs = now;

  int bit = digitalRead(PIN_DATA) ? 1 : 0;

  if (BITS_MSB_FIRST) {
    bitBuf = (bitBuf << 1) | bit;
  } else {
    bitBuf = (bitBuf >> 1) | (bit << 7);
  }
  bitCount++;

  if (bitCount == 8) {
    if (frameLen < MAX_FRAME) {
      frame[frameLen++] = bitBuf;
    } else {
      overflow = true;
    }
    bitBuf = 0;
    bitCount = 0;
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("=== Hot Tub Bus Capture (read-only) ===");
  Serial.print("CLK=GPIO"); Serial.print(PIN_CLK);
  Serial.print("  DATA=GPIO"); Serial.println(PIN_DATA);
  Serial.print("Sampling on ");
  Serial.print(SAMPLE_ON_RISING ? "RISING" : "FALLING");
  Serial.print(" edge, ");
  Serial.println(BITS_MSB_FIRST ? "MSB first" : "LSB first");
  Serial.println("Press panel buttons and watch for frames that change.");
  Serial.println("----------------------------------------");

  pinMode(PIN_CLK, INPUT);
  pinMode(PIN_DATA, INPUT);

  lastEdgeUs = micros();
  attachInterrupt(digitalPinToInterrupt(PIN_CLK), onClockEdge,
                  SAMPLE_ON_RISING ? RISING : FALLING);
}

void printFrame() {
  noInterrupts();
  size_t n = frameLen;
  uint8_t tmp[MAX_FRAME];
  for (size_t i = 0; i < n && i < MAX_FRAME; i++) tmp[i] = frame[i];
  bool ov = overflow;
  // reset for next frame
  frameLen = 0;
  bitBuf = 0;
  bitCount = 0;
  overflow = false;
  interrupts();

  if (n == 0) return;

  Serial.print(millis());
  Serial.print("  [");
  Serial.print(n);
  Serial.print("B] ");
  for (size_t i = 0; i < n; i++) {
    if (tmp[i] < 0x10) Serial.print('0');
    Serial.print(tmp[i], HEX);
    Serial.print(' ');
  }
  if (ov) Serial.print(" <OVERFLOW>");
  Serial.println();
}

void loop() {
  // End-of-frame detection: if the clock has been quiet for IDLE_GAP_US
  // and we have buffered bits/bytes, flush the frame.
  uint32_t now = micros();
  noInterrupts();
  uint32_t last = lastEdgeUs;
  size_t   len  = frameLen;
  uint8_t  bc   = bitCount;
  interrupts();

  if ((len > 0 || bc > 0) && (now - last) > IDLE_GAP_US) {
    // flush any dangling partial byte into the frame so we don't lose it
    if (bc > 0) {
      noInterrupts();
      if (frameLen < MAX_FRAME) frame[frameLen++] = bitBuf;
      bitBuf = 0;
      bitCount = 0;
      interrupts();
    }
    printFrame();
  }
}
