#include <SPI.h>
#include <LoRa.h>

// ==== Cấu hình LoRa ====
#define SS      5     // NSS
#define RST     14    // RESET
#define DIO0    26    // DIO0

// ==== Relay ====
const int RELAY1_PIN = 4;
const int RELAY2_PIN = 25;

// Relay logic
const bool RELAY_ACTIVE_HIGH = true; // true = HIGH bật

// ==== Hàm hỗ trợ ====
int relayOnLevel()  { return RELAY_ACTIVE_HIGH ? HIGH : LOW; }
int relayOffLevel() { return RELAY_ACTIVE_HIGH ? LOW  : HIGH; }

// =====================================================
void setup() {
  Serial.begin(115200);
  delay(500); // đợi ổn định nguồn
  Serial.println("\n=== ESP32 LoRa RECEIVER (ỔN ĐỊNH) ===");

  // --- Relay ---
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, relayOffLevel());
  digitalWrite(RELAY2_PIN, relayOffLevel());

  // --- Thiết lập LoRa ---
  Serial.println("Khởi tạo LoRa...");
  LoRa.setPins(SS, RST, DIO0);    // ⚠️ PHẢI đặt trước begin()
  delay(200);

  if (!LoRa.begin(433E6)) {       // Tần số 433 MHz
    Serial.println("❌ Lỗi khởi tạo LoRa. Kiểm tra dây và nguồn!");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("✅ LoRa sẵn sàng, chờ nhận dữ liệu...\n");
}

// =====================================================
void loop() {
  int packetSize = LoRa.parsePacket();
  if (packetSize) {
    String received = "";
    while (LoRa.available()) {
      received += (char)LoRa.read();
    }

    received.trim();
    Serial.print("📩 Nhận được: ");
    Serial.println(received);

    if (received.equalsIgnoreCase("OPEN")) {
      Serial.println("➡️  Lệnh OPEN nhận được -> bật 2 relay");
      setRelay(true);
    } 
    else if (received.equalsIgnoreCase("CLOSE")) {
      Serial.println("⬅️  Lệnh CLOSE nhận được -> tắt 2 relay");
      setRelay(false);
    }
  }

  delay(5); // tránh watchdog
}

// =====================================================
void setRelay(bool on) {
  digitalWrite(RELAY1_PIN, on ? relayOnLevel() : relayOffLevel());
  digitalWrite(RELAY2_PIN, on ? relayOnLevel() : relayOffLevel());
}
