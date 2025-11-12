#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// =================== Cấu hình ===================
#define SS_PIN      5
#define RST_PIN     14
#define DIO0_PIN    26

#define LED_PIN     2
#define RELAY1_PIN  4
#define RELAY2_PIN  25
#define RELAY3_PIN  33
#define RELAY4_PIN  32

// LCD I2C địa chỉ 0x27 (nếu không hiện thì thử 0x3F)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// FreeRTOS task & queue
TaskHandle_t taskReceiveHandle;
TaskHandle_t taskLedHandle;
TaskHandle_t taskRelayHandle;

QueueHandle_t ledQueue;
QueueHandle_t relayQueue;

// =================== Task nhận LoRa ===================
void ReceiveTask(void *pvParameters) {
  for (;;) {
    int packetSize = LoRa.parsePacket();
    if (packetSize > 0) {
      String received = "";
      while (LoRa.available()) {
        received += (char)LoRa.read();
      }

      int rssi = LoRa.packetRssi();
      float snr = LoRa.packetSnr();

      Serial.print("Nhan duoc: ");
      Serial.print(received);
      Serial.print(" | RSSI: ");
      Serial.print(rssi);
      Serial.print(" dBm | SNR: ");
      Serial.println(snr);

      // ======= Hiển thị lên LCD =======
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Msg: ");
      lcd.print(received);
      lcd.setCursor(0, 1);
      lcd.print("RSSI:");
      lcd.print(rssi);
      lcd.print("dBm");

      // Gửi tín hiệu nháy LED
      int blinkType = 2;
      xQueueSend(ledQueue, &blinkType, 0);

      // Nếu nhận đúng "ALERT" → bật relay
      if (received == "ALERT") {
        bool relaySignal = true;
        xQueueSend(relayQueue, &relaySignal, 0);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// =================== Task LED ===================
void LedTask(void *pvParameters) {
  int blinkType = 0;
  for (;;) {
    if (xQueueReceive(ledQueue, &blinkType, portMAX_DELAY) == pdPASS) {
      if (blinkType == 2) {
        // Nháy 3 lần
        for (int i = 0; i < 3; i++) {
          digitalWrite(LED_PIN, HIGH);
          vTaskDelay(pdMS_TO_TICKS(150));
          digitalWrite(LED_PIN, LOW);
          vTaskDelay(pdMS_TO_TICKS(150));
        }
      }
    }
  }
}

// =================== Task Relay ===================
void RelayTask(void *pvParameters) {
  bool relaySignal = false;
  const TickType_t relayDuration = pdMS_TO_TICKS(3000);

  for (;;) {
    if (xQueueReceive(relayQueue, &relaySignal, portMAX_DELAY) == pdPASS) {
      if (relaySignal) {
        Serial.println("Bat tat ca relay");
        digitalWrite(RELAY1_PIN, HIGH);
        digitalWrite(RELAY2_PIN, HIGH);
        digitalWrite(RELAY3_PIN, HIGH);
        digitalWrite(RELAY4_PIN, HIGH);

        vTaskDelay(relayDuration);

        digitalWrite(RELAY1_PIN, LOW);
        digitalWrite(RELAY2_PIN, LOW);
        digitalWrite(RELAY3_PIN, LOW);
        digitalWrite(RELAY4_PIN, LOW);
        Serial.println("Tat tat ca relay");
      }
    }
  }
}

// =================== SETUP ===================
void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial.println("Khoi tao LoRa Receiver...");

  // Khởi tạo pin
  pinMode(LED_PIN, OUTPUT);
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  pinMode(RELAY3_PIN, OUTPUT);
  pinMode(RELAY4_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(RELAY1_PIN, LOW);
  digitalWrite(RELAY2_PIN, LOW);
  digitalWrite(RELAY3_PIN, LOW);
  digitalWrite(RELAY4_PIN, LOW);

  // Khởi tạo LCD
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("LoRa Receiver");
  lcd.setCursor(0, 1);
  lcd.print("Dang khoi tao...");

  // Khởi tạo LoRa
  SPI.begin(18, 19, 23, SS_PIN);
  LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
  if (!LoRa.begin(433E6)) {
    Serial.println("Loi: khong khoi tao duoc LoRa");
    lcd.clear();
    lcd.print("LORA ERROR!");
    while (true);
  }
  Serial.println("LoRa da san sang de nhan");

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("LoRa Ready!");
  lcd.setCursor(0, 1);
  lcd.print("Wating msg...");

  // Tạo hàng đợi
  ledQueue = xQueueCreate(5, sizeof(int));
  relayQueue = xQueueCreate(5, sizeof(bool));
  if (ledQueue == NULL || relayQueue == NULL) {
    Serial.println("Loi: khong tao duoc queue");
    lcd.clear();
    lcd.print("Queue ERROR!");
    while (true);
  }

  // Tạo task
  xTaskCreatePinnedToCore(ReceiveTask, "ReceiveTask", 4096, NULL, 2, &taskReceiveHandle, 1);
  xTaskCreatePinnedToCore(LedTask, "LedTask", 2048, NULL, 1, &taskLedHandle, 0);
  xTaskCreatePinnedToCore(RelayTask, "RelayTask", 2048, NULL, 1, &taskRelayHandle, 0);

  Serial.println("He thong da san sang");
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("He thong san sang");
}

// =================== LOOP ===================
void loop() {
  vTaskDelay(portMAX_DELAY);
}
