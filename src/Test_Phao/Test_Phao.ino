#include <SPI.h>
#include <LoRa.h>

#define SS_PIN   5
#define RST_PIN  14
#define DIO0_PIN 26
#define LIMIT_SWITCH_PIN 27   // Công tắc hành trình (NO -> GND)

unsigned long lastDebounce = 0;
bool lastState = HIGH;

void setup() {
  Serial.begin(9600);
  pinMode(LIMIT_SWITCH_PIN, INPUT_PULLUP);

  LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
  if (!LoRa.begin(433E6)) {
    Serial.println("LoRa init failed!");
    while (1);
  }
  Serial.println("TX Ready");
}

void loop() {
  bool reading = digitalRead(LIMIT_SWITCH_PIN);

  if (reading != lastState) {
    lastDebounce = millis();
  }

  if ((millis() - lastDebounce) > 50) {  // chống dội 50ms
    if (reading == LOW) {  // nhấn công tắc
      LoRa.beginPacket();
      LoRa.print("ALERT");
      LoRa.endPacket();
      Serial.println("Sent: ALERT");
    }
  }

  lastState = reading;
}
