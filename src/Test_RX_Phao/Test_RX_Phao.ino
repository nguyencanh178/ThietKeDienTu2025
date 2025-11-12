// ================= RX =================
// Nhận LoRa + bật Relay

#include <SPI.h>
#include <LoRa.h>

#define SS_PIN   5
#define RST_PIN  14
#define DIO0_PIN 26

#define RELAY_PIN 25

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);  // Relay OFF (tùy module, HIGH là OFF)

  LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
  if (!LoRa.begin(433E6)) {
    Serial.println("LoRa init failed!");
    while (1);
  }
  Serial.println("RX Ready");
}

void loop() {
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String data = LoRa.readString();
    Serial.print("Received: ");
    Serial.println(data);

    if (data == "ON") {
      Serial.println("Relay ON");
      digitalWrite(RELAY_PIN, HIGH);   // bật relay (LOW = ON)
    }
  }
}
