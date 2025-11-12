#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

// =================== Cấu hình chân ===================
#define SS_PIN      5
#define RST_PIN     14
#define DIO0_PIN    26
#define LED_PIN     2   // Dùng cho LED 7 đoạn – segment A
#define SEG_B_PIN   15  // Segment B

#define RELAY1_PIN  4
#define RELAY2_PIN  25
#define RELAY3_PIN  33
#define RELAY4_PIN  32

#define EMERGENCY_BTN_PIN 27     // Nút khẩn cấp (NC)
#define LIMIT_SWITCH_PIN   35     // Công tắc hành trình (NC)

// =================== PCA9685 ===================
Adafruit_PWMServoDriver board1 = Adafruit_PWMServoDriver(0x40);
#define SERVOMIN  325
#define SERVOMAX  650

// =================== FreeRTOS CONFIG ===================
const TickType_t sendInterval = pdMS_TO_TICKS(10000);

TaskHandle_t taskLoRaHandle;
TaskHandle_t taskLedHandle;
TaskHandle_t taskRelayHandle;
TaskHandle_t taskReceiveHandle;
TaskHandle_t taskButtonHandle;

QueueHandle_t ledQueue;
QueueHandle_t relayQueue;

// =================== LED 7 đoạn ===================
// Anode chung => HIGH = tắt, LOW = sáng
void clear7Seg() {
  digitalWrite(LED_PIN, HIGH);   // segment A
  digitalWrite(SEG_B_PIN, HIGH); // segment B
}

void showDigit1() {
  // số 1 chỉ bật segment b và c, tạm dùng B để hiển thị
  digitalWrite(LED_PIN, HIGH);   // segment A tắt
  digitalWrite(SEG_B_PIN, LOW);  // segment B sáng
}

// =================== Hàm tiện ích ===================
int angleToPulse(int ang) {
  return map(ang, 0, 180, SERVOMIN, SERVOMAX);
}

// =================== TASK GỬI LORA ===================
void LoRaTask(void *pvParameters) {
  TickType_t lastWakeTime = xTaskGetTickCount();
  for (;;) {
    String msg = "ALERT";
    LoRa.beginPacket();
    LoRa.print(msg);
    LoRa.endPacket();
    Serial.println("Đã gửi cảnh báo: ALERT");

    int blinkType = 1;
    xQueueSend(ledQueue, &blinkType, 0);

    bool relaySignal = true;
    xQueueSend(relayQueue, &relaySignal, 0);

    // Hiển thị số 1 trên LED 7 đoạn
    showDigit1();

    vTaskDelayUntil(&lastWakeTime, sendInterval);
  }
}

// =================== TASK NHẬN LORA ===================
void ReceiveTask(void *pvParameters) {
  for (;;) {
    int packetSize = LoRa.parsePacket();
    if (packetSize > 0) {
      String received = "";
      while (LoRa.available()) {
        received += (char)LoRa.read();
      }
      int rssi = LoRa.packetRssi();

      Serial.print("Nhận: ");
      Serial.print(received);
      Serial.print(" | RSSI: ");
      Serial.println(rssi);

      int blinkType = 2;
      xQueueSend(ledQueue, &blinkType, 0);

      if (received == "ALERT") {
        bool relaySignal = true;
        xQueueSend(relayQueue, &relaySignal, 0);

        // Khi nhận ALERT, hiển thị số 1
        showDigit1();
      } else {
        // Không có ALERT → tắt
        clear7Seg();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// =================== TASK LED ===================
void LedTask(void *pvParameters) {
  int blinkType = 0;
  for (;;) {
    if (xQueueReceive(ledQueue, &blinkType, portMAX_DELAY) == pdPASS) {
      if (blinkType == 1) {
        for (int i = 0; i < 2; i++) {
          digitalWrite(LED_PIN, LOW); // anode chung -> LOW sáng
          vTaskDelay(pdMS_TO_TICKS(100));
          digitalWrite(LED_PIN, HIGH);
          vTaskDelay(pdMS_TO_TICKS(100));
        }
      } else if (blinkType == 2) {
        for (int i = 0; i < 3; i++) {
          digitalWrite(LED_PIN, LOW);
          vTaskDelay(pdMS_TO_TICKS(200));
          digitalWrite(LED_PIN, HIGH);
          vTaskDelay(pdMS_TO_TICKS(200));
        }
      }
    }
  }
}

// =================== TASK RELAY (Servo + Relay) ===================
void RelayTask(void *pvParameters) {
  bool relaySignal = false;
  const TickType_t relayOnDuration = pdMS_TO_TICKS(10000); // 10s

  for (;;) {
    if (xQueueReceive(relayQueue, &relaySignal, portMAX_DELAY) == pdPASS) {
      if (relaySignal) {
        Serial.println("Kích hoạt cảnh báo - Bật Servo & Relay!");

        board1.setPWM(0, 0, angleToPulse(0));
        board1.setPWM(1, 0, angleToPulse(180));
        vTaskDelay(pdMS_TO_TICKS(10000));
        board1.setPWM(0, 0, angleToPulse(180));
        board1.setPWM(1, 0, angleToPulse(0));

        digitalWrite(RELAY1_PIN, HIGH);
        digitalWrite(RELAY2_PIN, HIGH);
        digitalWrite(RELAY3_PIN, HIGH);
        digitalWrite(RELAY4_PIN, HIGH);
        vTaskDelay(relayOnDuration);

        digitalWrite(RELAY1_PIN, LOW);
        digitalWrite(RELAY2_PIN, LOW);
        digitalWrite(RELAY3_PIN, LOW);
        digitalWrite(RELAY4_PIN, LOW);

        clear7Seg(); // relay xong thì tắt hiển thị
        Serial.println("Tắt relay - Hoàn tất chu kỳ cảnh báo.");
      }
    }
  }
}

// =================== TASK NÚT & CÔNG TẮC (NC) ===================
void ButtonTask(void *pvParameters) {
  bool lastEmergencyState = LOW;
  bool lastLimitState = LOW;
  unsigned long lastDebounceTime1 = 0;
  unsigned long lastDebounceTime2 = 0;
  const unsigned long debounceDelay = 50;

  for (;;) {
    bool emergencyState = digitalRead(EMERGENCY_BTN_PIN);
    bool limitState = digitalRead(LIMIT_SWITCH_PIN);
    unsigned long currentTime = millis();

    if (emergencyState != lastEmergencyState && (currentTime - lastDebounceTime1) > debounceDelay) {
      lastDebounceTime1 = currentTime;
      if (emergencyState == HIGH) {
        Serial.println("Nút KHẨN CẤP (NC) được nhấn! -> Bật Relay ngay!");
        bool relaySignal = true;
        xQueueSend(relayQueue, &relaySignal, 0);
        showDigit1();
      }
      lastEmergencyState = emergencyState;
    }

    if (limitState != lastLimitState && (currentTime - lastDebounceTime2) > debounceDelay) {
      lastDebounceTime2 = currentTime;
      if (limitState == HIGH) {
        Serial.println("Công tắc hành trình (NC) kích hoạt! -> Bật Relay!");
        bool relaySignal = true;
        xQueueSend(relayQueue, &relaySignal, 0);
        showDigit1();
      }
      lastLimitState = limitState;
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// =================== SETUP ===================
void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(LED_PIN, OUTPUT);
  pinMode(SEG_B_PIN, OUTPUT);
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  pinMode(RELAY3_PIN, OUTPUT);
  pinMode(RELAY4_PIN, OUTPUT);
  pinMode(EMERGENCY_BTN_PIN, INPUT_PULLUP);
  pinMode(LIMIT_SWITCH_PIN, INPUT_PULLUP);

  clear7Seg();
  digitalWrite(RELAY1_PIN, LOW);
  digitalWrite(RELAY2_PIN, LOW);
  digitalWrite(RELAY3_PIN, LOW);
  digitalWrite(RELAY4_PIN, LOW);

  SPI.begin(18, 19, 23, SS_PIN);
  LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
  if (!LoRa.begin(433E6)) {
    Serial.println("[ERROR] Không khởi tạo được LoRa!");
    while (true);
  }

  Wire.begin(21, 22);
  board1.begin();
  board1.setPWMFreq(60);
  for (int i = 0; i < 4; i++) {
    board1.setPWM(i, 0, angleToPulse(0));
  }

  ledQueue = xQueueCreate(5, sizeof(int));
  relayQueue = xQueueCreate(5, sizeof(bool));

  xTaskCreatePinnedToCore(LoRaTask, "LoRaTask", 4096, NULL, 2, &taskLoRaHandle, 1);
  xTaskCreatePinnedToCore(LedTask, "LedTask", 2048, NULL, 1, &taskLedHandle, 0);
  xTaskCreatePinnedToCore(RelayTask, "RelayTask", 4096, NULL, 2, &taskRelayHandle, 0);
  xTaskCreatePinnedToCore(ReceiveTask, "ReceiveTask", 4096, NULL, 2, &taskReceiveHandle, 1);
  xTaskCreatePinnedToCore(ButtonTask, "ButtonTask", 2048, NULL, 3, &taskButtonHandle, 1);
}

void loop() {
  vTaskDelay(portMAX_DELAY);
}
