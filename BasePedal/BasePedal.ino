#include "soc/gpio_struct.h"

const uint8_t inputPins[] = {19, 5, 12, 27, 4, 35, 34, 26, 18, 23, 13, 14, 25};
const uint8_t firstMidiNote = 36;
const uint8_t midiChannel = 1;
uint8_t noteVelocity = 100;
const uint32_t debounceMs = 8;

const int pinCount = sizeof(inputPins) / sizeof(inputPins[0]);
bool rawState[pinCount];
bool stableState[pinCount];
uint32_t rawChangedAt[pinCount];

// Freie GPIOs zum Testen (GPIO1/3 für USB-Serial, 16/17 für MIDI,
// 6-11 für Flash sowie bereits verwendete Pedal-GPIOs sind ausgeschlossen).
// GPIO0, 2 und 15 sind Boot-Strapping-Pins: externe Beschaltung kann
// den ESP32-Start beeinflussen. GPIO34-39 sind nur Eingänge.
const uint8_t testDigitalPins[] = {0, 2, 15, 21, 22, 32, 33, 36, 39};
const int testDigitalCount =
    sizeof(testDigitalPins) / sizeof(testDigitalPins[0]);

// ADC-fähige, aktuell freie Pins: Messung alle 5 Sekunden
const uint8_t testAnalogPins[] = {32, 33, 36, 39};
const int testAnalogCount =
    sizeof(testAnalogPins) / sizeof(testAnalogPins[0]);

bool testDigitalState[testDigitalCount];
uint32_t lastAnalogReadAt = 0;
const uint32_t analogIntervalMs = 330;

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
  Serial.println("\nESP32 Wersi-Baspedal MIDI + GPIO-Test");

  // Pedal-Eingänge
  for (int i = 0; i < pinCount; i++) {
    uint8_t pin = inputPins[i];
    pinMode(pin, pin >= 34 ? INPUT : INPUT_PULLUP);
  }

  // Freie digitale Testpins als Eingänge konfigurieren.
  // INPUT ohne Pull-up: externe Signale bzw. Pull-ups/Pull-downs verwenden.
  for (int i = 0; i < testDigitalCount; i++) {
    pinMode(testDigitalPins[i], INPUT);
    testDigitalState[i] = readPin(testDigitalPins[i]);
  }

  Serial2.begin(31250, SERIAL_8N1, 16, 17);

  uint32_t now = millis();
  for (int i = 0; i < pinCount; i++) {
    rawState[i] = readPin(inputPins[i]);
    stableState[i] = rawState[i];
    rawChangedAt[i] = now;
  }

  Serial.println("MIDI gestartet. Pedal bereit.");
  Serial.println("GPIO-Test: digitale Zustandsaenderungen werden gemeldet.");
  Serial.println("ADC-Test: freie Analogeingaenge alle 5 Sekunden.");
  Serial.println("Hinweis: GPIO0, GPIO2 und GPIO15 sind Boot-Strapping-Pins.");
}

void testFreeDigitalPins() {
  for (int i = 0; i < testDigitalCount; i++) {
    bool state = readPin(testDigitalPins[i]);
    if (state != testDigitalState[i]) {
      testDigitalState[i] = state;
      Serial.printf("GPIO %2u digital: %s\n",
                    testDigitalPins[i], state ? "HIGH" : "LOW");
    }
  }
}

void testFreeAnalogPins(uint32_t now) {
  if ((uint32_t)(now - lastAnalogReadAt) < analogIntervalMs) return;
  lastAnalogReadAt = now;

  //Serial.println("--- Analogeingangstest ---");
  for (int i = 3; i < testAnalogCount; i++) {
    uint8_t pin = testAnalogPins[i];
    int value = analogRead(pin);
    Serial.printf("GPIO %2u ADC: %d\n", pin, value);
  }
}

/*
void readVolume(uint32_t now){
  if ((uint32_t)(now - lastAnalogReadAt) < analogIntervalMs) return;
  lastAnalogReadAt = now;
  int value = analogRead(39);
  Serial.printf("ADC: %d\n", value);
  noteVelocity = (value * 4) / 25; 

  if(noteVelocity>127){
    noteVelocity = 127;
  }

}*/

void readVolume(uint32_t now){
  if ((uint32_t)(now - lastAnalogReadAt) < analogIntervalMs) return;
  lastAnalogReadAt = now;

  int value = analogRead(39);
 // Serial.printf("ADC: %d\n", value);

  // ADC 0..800 auf MIDI 0..127 abbilden
  float normalized = (float)value / 800.0f;

  // Nichtlineare Kennlinie korrigieren
  normalized = sqrtf(normalized);

  noteVelocity = (int)(normalized * 127.0f);

  if(noteVelocity > 127) noteVelocity = 127;
  if(noteVelocity < 0) noteVelocity = 0;
}



void loop() {
  uint32_t now = millis();

  // MIDI-Pedal: nicht-blockierende, individuelle Entprellung pro Taste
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

  // Freie GPIOs nebenbei testen; blockiert die MIDI-Abfrage nicht.
 // testFreeDigitalPins();
 // testFreeAnalogPins(now);
 readVolume(now);
}
