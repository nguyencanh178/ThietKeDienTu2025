// ================= TX =================
// Chống dội công tắc NC + gửi LoRa + PCA9685 + Relay

#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

// ------- PCA9685 Servo Driver -------
Adafruit_PWMServoDriver board1 = Adafruit_PWMServoDriver(0x40);

// Servo config
#define SERVOMIN  325
#define SERVOMAX  650
#define SERVO_CH  0   // PCA9685 channel servo 0

// ------- LoRa chân kết nối -------
#define SS_PIN   5
#define RST_PIN  14
#define DIO0_PIN 26

// ------- Công tắc hành trình NC -------
#define LIMIT_SWITCH_PIN 27   // NC → bình thường LOW → nhấn thành HIGH

// ------- Relay -------
#define RELAY_PIN 4           // Relay tại TX

// chống dội
unsigned long lastDebounceTime = 0;
bool lastState = LOW;         // NC mặc định là LOW
bool sentFlag = false;

void setServoAngle(uint8_t ch, int angle) {
  int pulse = map(angle, 0, 180, SERVOMIN, SERVOMAX);
  board1.setPWM(ch, 0, pulse);
}

void setup() {
  Serial.begin(9600);

  pinMode(LIMIT_SWITCH_PIN, INPUT_PULLUP);

  // Relay init
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);  // Relay OFF ban đầu (HIGH = OFF tùy module)

  // PCA9685 init
  Wire.begin(21, 22);
  board1.begin();
  board1.setPWMFreq(60);

  // Servo ban đầu đóng
  setServoAngle(SERVO_CH, 0);

  // LoRa init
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
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > 50) {   // chống dội 50ms
    if (reading == HIGH && !sentFlag) {       // *** NC: chỉ kích khi chuyển sang HIGH ***
      sentFlag = true;

      Serial.println("NC SWITCH TRIGGERED! -> Servo mở + Relay ON + Gửi LoRa");

      setServoAngle(SERVO_CH, 90);     // mở servo
      digitalWrite(RELAY_PIN, HIGH);    // bật relay (LOW = ON)

      LoRa.beginPacket();
      LoRa.print("ON");
      LoRa.endPacket();
      Serial.println("Sent: ON");
    }
  }

  lastState = reading;
}
