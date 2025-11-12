#include <SPI.h>
#include <LoRa.h>

// ==== LoRa ====
#define LORA_SS   5
#define LORA_RST  14
#define LORA_DIO0 26
#define LORA_BAND 433E6

// ==== Relay ====
#define RELAY_A 4
#define RELAY_B 25
#define RELAY_ON  HIGH
#define RELAY_OFF LOW

double roll = 0, pitch = 0;
int rl = 0, rr = 0, rf = 0;

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_A, OUTPUT);
  pinMode(RELAY_B, OUTPUT);
  digitalWrite(RELAY_A, RELAY_OFF);
  digitalWrite(RELAY_B, RELAY_OFF);

  SPI.begin(18, 19, 23, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_BAND)) {
    Serial.println("LoRa init failed!");
    while (1) delay(1000);
  }
  Serial.println("Receiver ready!");
}

void loop() {
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String data = LoRa.readString();
    data.trim();
    Serial.print("Received: ");
    Serial.println(data);

    // Parse format: roll,pitch,rl,rr,rf
    int p1 = data.indexOf(',');
    int p2 = data.indexOf(',', p1 + 1);
    int p3 = data.indexOf(',', p2 + 1);
    int p4 = data.indexOf(',', p3 + 1);

    if (p1 > 0 && p4 > 0) {
      roll = data.substring(0, p1).toFloat();
      pitch = data.substring(p1 + 1, p2).toFloat();
      rl = data.substring(p2 + 1, p3).toInt();
      rr = data.substring(p3 + 1, p4).toInt();
      rf = data.substring(p4 + 1).toInt();

      Serial.print("Roll="); Serial.print(roll);
      Serial.print(" Pitch="); Serial.print(pitch);
      Serial.print(" RL="); Serial.print(rl);
      Serial.print(" RR="); Serial.print(rr);
      Serial.print(" RF="); Serial.println(rf);

      // Relay logic: 
      // - Nếu nghiêng trái hoặc lật úp → bật RELAY_A
      // - Nếu nghiêng phải hoặc lật úp → bật RELAY_B
      if (rl || rf) digitalWrite(RELAY_B, RELAY_ON); else digitalWrite(RELAY_A, RELAY_OFF);
      if (rr || rf) digitalWrite(RELAY_B, RELAY_ON); else digitalWrite(RELAY_B, RELAY_OFF);
    }
  }
}
