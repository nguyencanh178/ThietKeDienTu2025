#include <HardwareSerial.h>

#define simSerial               Serial2
#define MCU_SIM_BAUDRATE        115200
#define MCU_SIM_TX_PIN          17
#define MCU_SIM_RX_PIN          16
#define MCU_SIM_EN_PIN          15

#define PHONE_NUMBER "+84392193617"

void sim_at_wait(uint32_t timeout = 2000) {
    unsigned long start = millis();
    while (millis() - start < timeout) {
        while (simSerial.available()) {
            char c = simSerial.read();
            Serial.write(c);
        }
    }
}

void sim_at_cmd(String cmd, uint32_t wait = 1000) {
    simSerial.println(cmd);
    Serial.print(">> "); Serial.println(cmd);
    sim_at_wait(wait);
}

// Gửi SMS (đã sửa)
void send_sms(const String &message) {
    sim_at_cmd("AT+CMGF=1"); // Chế độ text

    String cmd = "AT+CMGS=\"" + String(PHONE_NUMBER) + "\"";
    simSerial.println(cmd);
    Serial.print(">> "); 
    Serial.println(cmd);

    unsigned long start = millis();
    bool promptFound = false;
    while (millis() - start < 5000) {
        if (simSerial.available()) {
            char c = simSerial.read();
            Serial.write(c);
            if (c == '>') {
                promptFound = true;
                break;
            }
        }
    }

    if (!promptFound) {
      return;
    }

    // Gửi nội dung tin nhắn
    simSerial.print(message);
    delay(100);

    // Gửi ký tự kết thúc Ctrl+Z (0x1A)
    simSerial.write(0x1A);

    sim_at_wait(10000);
}

// Gọi điện (OK)
void make_call() {
    String cmd = "ATD" + String(PHONE_NUMBER) + ";";
    sim_at_cmd(cmd);
    delay(20000);  // Gọi 20s
    sim_at_cmd("ATH"); // Ngắt cuộc gọi
}

void setup() {
    pinMode(MCU_SIM_EN_PIN, OUTPUT);
    digitalWrite(MCU_SIM_EN_PIN, LOW);

    Serial.begin(115200);
    delay(200);
    Serial.println("\n\nSystem started!");

    delay(8000); // Đợi module khởi động
    simSerial.begin(MCU_SIM_BAUDRATE, SERIAL_8N1, MCU_SIM_RX_PIN, MCU_SIM_TX_PIN);

    sim_at_cmd("AT");
    sim_at_cmd("ATI");
    sim_at_cmd("AT+CPIN?");
    sim_at_cmd("AT+CSQ");
    sim_at_cmd("AT+CIMI");

    pinMode(13, OUTPUT);
    digitalWrite(13, HIGH);

    send_sms("OPEN WORKSHOP FEE1 MODULE SIM A7860C Day di em Quy oi, Tron Luong");
    delay(5000);
    make_call();
}

void loop() {
    // Chuyển dữ liệu từ Serial PC xuống module và ngược lại
    if (Serial.available()) simSerial.write(Serial.read());
    if (simSerial.available()) Serial.write(simSerial.read());
}
