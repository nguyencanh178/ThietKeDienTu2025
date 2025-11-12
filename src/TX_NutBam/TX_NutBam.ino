#include <Wire.h>
#include <SPI.h>
#include <LoRa.h>
#include <Adafruit_PWMServoDriver.h>

// ===== PCA9685 Servo Driver =====
Adafruit_PWMServoDriver board1 = Adafruit_PWMServoDriver(0x40); // địa chỉ mặc định PCA9685

#define SERVOMIN  325
#define SERVOMAX  650

// ===== Chân kết nối =====
const int BUTTON_PIN = 27;   // Nút bấm (NO)
const int RELAY_PIN  = 4;    // Relay module (active HIGH)

// ===== LoRa Pins =====
#define LORA_SS   5
#define LORA_RST  14
#define LORA_DIO0 26

// ===== Relay logic =====
const bool RELAY_ACTIVE_HIGH = true;   // HIGH = bật
const float LORA_FREQ = 433E6;         // Tần số 433 MHz (tuỳ module)

// ===== Biến trạng thái =====
bool relayState = false;
bool buttonPressed = false;

// ===== Hàm hỗ trợ =====
int relayOnLevel()  { return RELAY_ACTIVE_HIGH ? HIGH : LOW; }
int relayOffLevel() { return RELAY_ACTIVE_HIGH ? LOW  : HIGH; }

int angleToPulse(int ang) {
  return map(ang, 0, 180, SERVOMIN, SERVOMAX);
}

// =====================================================
void setup() {
  Serial.begin(115200);
  delay(10);
  Serial.println("\n=== ESP32: LoRa PHÁT - Servo + Relay + Nút bấm ===");

  // --- Relay ---
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, relayOffLevel());   // OFF ban đầu

  // --- Nút bấm ---
  pinMode(BUTTON_PIN, INPUT_PULLUP);  // NO: bấm -> LOW

  // --- Servo ---
  Wire.begin(21, 22); // SDA, SCL
  board1.begin();
  board1.setPWMFreq(60);
  board1.setPWM(0, 0, angleToPulse(0)); // servo về 0°
  Serial.println("Servo về vị trí 0°, relay OFF.\n");

  // --- LoRa ---
  Serial.println("Khởi tạo LoRa...");
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) {
    Serial.println("❌ Lỗi khởi tạo LoRa. Kiểm tra dây!");
    while (true);
  }
  Serial.println("✅ LoRa sẵn sàng để gửi lệnh.");
  Serial.println("Chờ bấm nút để phát lệnh...\n");
}

// =====================================================
void loop() {
  bool buttonState = digitalRead(BUTTON_PIN);

  // Khi nút được bấm (NO -> LOW)
  if (buttonState == LOW && !buttonPressed) {
    buttonPressed = true;

    Serial.println("🚦 Nút bấm -> Servo xoay 0° → 180°...");
    board1.setPWM(0, 0, angleToPulse(180));
    delay(1500); // thời gian servo xoay (1.5s tuỳ loại servo)

    // Sau khi servo quay xong → bật relay cục bộ
    Serial.println("✅ Servo xong -> Bật relay & gửi lệnh OPEN qua LoRa");
    setRelay(true);
    relayState = true;

    // Gửi tín hiệu OPEN qua LoRa
    sendLoRaCommand("OPEN");
  }

  // Khi thả nút ra, reset trạng thái để bấm lại được
  if (buttonState == HIGH && buttonPressed) {
    buttonPressed = false;
  }

  delay(10);
}

// =====================================================
void setRelay(bool on) {
  digitalWrite(RELAY_PIN, on ? relayOnLevel() : relayOffLevel());
}

// =====================================================
void sendLoRaCommand(const String &cmd) {
  Serial.print("📡 Đang gửi lệnh: ");
  Serial.println(cmd);
  LoRa.beginPacket();
  LoRa.print(cmd);
  LoRa.endPacket();
  Serial.println("➡️  Lệnh đã gửi đi.\n");
}
