
#include "soc/gpio_struct.h"

// UART0 (GPIO1/3), MIDI (GPIO16/17)
// und Flash-Pins (GPIO6-11) bleiben frei.

const uint8_t inputPins[] = {4, 5, 12, 13, 14, 18, 19, 23, 25, 26, 27, 34, 35 };

const int pinCount = sizeof(inputPins) / sizeof(inputPins[0]);

uint32_t previousLow;
uint32_t previousHigh;

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\nESP32 GPIO Monitor");
  Serial.println("------------------");

  // Alle verfügbaren Eingänge konfigurieren
  for (int i = 0; i < pinCount; i++) {
    uint8_t pin = inputPins[i];

    // GPIO34-39 haben keine internen Pull-ups!
    if (pin >= 34) {
      pinMode(pin, INPUT);
    } else {
      pinMode(pin, INPUT_PULLUP);
    }
  }

  // Ausgangszustand übernehmen
  previousLow  = GPIO.in;
  previousHigh = GPIO.in1.data;

  Serial.println("Monitoring gestartet.");
}

void loop() {

  // Beide Eingangsregister lesen
  uint32_t currentLow  = GPIO.in;
  uint32_t currentHigh = GPIO.in1.data;

  // Änderungen ermitteln
  uint32_t changedLow  = currentLow ^ previousLow;
  uint32_t changedHigh = currentHigh ^ previousHigh;

  // GPIO 0-31
  if (changedLow) {
    for (int i = 0; i < pinCount; i++) {
      uint8_t pin = inputPins[i];

      if (pin < 32 && (changedLow & (1UL << pin))) {
        Serial.printf(
          "GPIO %2d: %s\n",
          pin,
          (currentLow & (1UL << pin)) ? "HIGH" : "LOW"
        );
      }
    }
  }

  // GPIO 32-39 (Bit 0 entspricht GPIO32)
  if (changedHigh) {
    for (int i = 0; i < pinCount; i++) {
      uint8_t pin = inputPins[i];

      if (pin >= 32) {
        uint8_t bit = pin - 32;

        if (changedHigh & (1UL << bit)) {
          Serial.printf(
            "GPIO %2d: %s\n",
            pin,
            (currentHigh & (1UL << bit)) ? "HIGH" : "LOW"
          );
        }
      }
    }
  }

  // Letzten Zustand speichern
  previousLow  = currentLow;
  previousHigh = currentHigh;

  delay(5);
}
