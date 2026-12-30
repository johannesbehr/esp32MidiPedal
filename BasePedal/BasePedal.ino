#include "soc/gpio_struct.h"

const uint8_t inputPins[] = {19, 5, 12, 27, 4, 35, 34, 26, 18, 23, 13, 14, 25};
const uint8_t firstMidiNote = 36;
const uint8_t midiChannel = 1;
const uint8_t noteVelocity = 100;
const uint32_t debounceMs = 8; // Per-Taste Entprellzeit

const int pinCount = sizeof(inputPins) / sizeof(inputPins[0]);
bool rawState[pinCount];
bool stableState[pinCount];
uint32_t rawChangedAt[pinCount];

void sendMidiNote(uint8_t command, uint8_t note, uint8_t velocity) {
  uint8_t status = command | ((midiChannel - 1) & 0x0F);
  Serial2.write(status);
  Serial2.write(note & 0x7F);
  Serial2.write(velocity & 0x7F);
}

bool readPin(uint8_t pin) {
  if (pin < 32) return (GPIO.in & (1UL << pin)) != 0;
  return (GPIO.in1.data & (1UL << (pin - 32))) != 0;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nESP32 Wersi-Baspedal MIDI");

  for (int i = 0; i < pinCount; i++) {
    uint8_t pin = inputPins[i];
    pinMode(pin, pin >= 34 ? INPUT : INPUT_PULLUP);
  }

  Serial2.begin(31250, SERIAL_8N1, 16, 17);

  uint32_t now = millis();
  for (int i = 0; i < pinCount; i++) {
    rawState[i] = readPin(inputPins[i]);
    stableState[i] = rawState[i];
    rawChangedAt[i] = now;
  }
  Serial.println("MIDI gestartet. Pedal bereit.");
}

void loop() {
  uint32_t now = millis();

  // Nicht-blockierend und unabhängig je Taste:
  // Polyphone Tastendrücke werden parallel entprellt, ohne delay() pro Taste.
  for (int i = 0; i < pinCount; i++) {
    bool currentRaw = readPin(inputPins[i]);

    if (currentRaw != rawState[i]) {
      rawState[i] = currentRaw;
      rawChangedAt[i] = now;
    }

    if (rawState[i] != stableState[i] &&
        (uint32_t)(now - rawChangedAt[i]) >= debounceMs) {
      stableState[i] = rawState[i];
      uint8_t note = firstMidiNote + i;

      // Aktiv LOW: LOW = gedrückt, HIGH = losgelassen
      if (!stableState[i]) {
        sendMidiNote(0x90, note, noteVelocity);
        Serial.printf("GPIO %2d: Note On  %u (Velocity %u)\n",
                      inputPins[i], note, noteVelocity);
      } else {
        sendMidiNote(0x80, note, 0);
        Serial.printf("GPIO %2d: Note Off %u\n", inputPins[i], note);
      }
    }
  }
}
