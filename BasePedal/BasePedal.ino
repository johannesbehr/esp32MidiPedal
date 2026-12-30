#include "soc/gpio_struct.h"

// UART0 (GPIO1/3), MIDI (GPIO16/17)
// und Flash-Pins (GPIO6-11) bleiben frei.

// Wersi-Baspedal: Tasten von tief nach hoch
const uint8_t inputPins[] = {19, 5, 12, 27, 4, 35, 34, 26, 18, 23, 13, 14, 25};

// MIDI-Noten: C2 bis C3 (MIDI 36 bis 48)
const uint8_t firstMidiNote = 36;
const uint8_t midiChannel = 1;      // MIDI-Kanal 1 (1-16)
const uint8_t noteVelocity = 100;   // Lautstärke/Anschlagstärke (0-127)

const int pinCount = sizeof(inputPins) / sizeof(inputPins[0]);

uint32_t previousLow;
uint32_t previousHigh;

// Sendet eine einfache MIDI-Note über UART2.
// MIDI besteht hier aus drei Bytes: Status, Notennummer, Anschlagstärke.
void sendMidiNote(uint8_t command, uint8_t note, uint8_t velocity) {
  uint8_t status = command | ((midiChannel - 1) & 0x0F);
  Serial2.write(status);
  Serial2.write(note & 0x7F);
  Serial2.write(velocity & 0x7F);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\nESP32 Wersi-Baspedal MIDI");
  Serial.println("------------------------");

  // Eingänge konfigurieren
  for (int i = 0; i < pinCount; i++) {
    uint8_t pin = inputPins[i];

    // GPIO34-39 haben keine internen Pull-ups!
    if (pin >= 34) {
      pinMode(pin, INPUT);
    } else {
      pinMode(pin, INPUT_PULLUP);
    }
  }

  // MIDI-UART mit Standard-MIDI-Baudrate starten (31250 Baud)
  Serial2.begin(31250, SERIAL_8N1, 16, 17);

  // Ausgangszustand übernehmen, damit beim Start keine Note ausgelöst wird
  previousLow  = GPIO.in;
  previousHigh = GPIO.in1.data;

  Serial.println("MIDI gestartet. Pedal bereit.");
}

void loop() {
  // Beide Eingangsregister lesen
  uint32_t currentLow  = GPIO.in;
  uint32_t currentHigh = GPIO.in1.data;

  // Änderungen ermitteln
  uint32_t changedLow  = currentLow ^ previousLow;
  uint32_t changedHigh = currentHigh ^ previousHigh;

  for (int i = 0; i < pinCount; i++) {
    uint8_t pin = inputPins[i];
    bool changed = false;
    bool currentHighState = true;

    if (pin < 32) {
      uint32_t mask = 1UL << pin;
      changed = (changedLow & mask) != 0;
      currentHighState = (currentLow & mask) != 0;
    } else {
      uint8_t bit = pin - 32;
      uint32_t mask = 1UL << bit;
      changed = (changedHigh & mask) != 0;
      currentHighState = (currentHigh & mask) != 0;
    }

    if (!changed) {
      continue;
    }

    // Pedal-Taster sind aktiv LOW: LOW = gedrückt, HIGH = losgelassen
    uint8_t note = firstMidiNote + i;

    if (!currentHighState) {
      sendMidiNote(0x90, note, noteVelocity); // Note On
      Serial.printf("GPIO %2d: Note On  %u (Velocity %u)\n",
                    pin, note, noteVelocity);
    } else {
      sendMidiNote(0x80, note, 0); // Note Off
      Serial.printf("GPIO %2d: Note Off %u\n", pin, note);
    }
  }

  // Letzten Zustand speichern
  previousLow  = currentLow;
  previousHigh = currentHigh;

  delay(5);
}
