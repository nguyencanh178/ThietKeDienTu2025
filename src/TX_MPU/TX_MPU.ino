#include <Wire.h>
#include <SPI.h>
#include <LoRa.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver board1 = Adafruit_PWMServoDriver(0x40);

// ===== LoRa config =====
#define LORA_SS   5
#define LORA_RST  14
#define LORA_DIO0 26
#define LORA_BAND 433E6  // MHz

// ===== Relay config =====
#define RELAY_LEFT  25
#define RELAY_RIGHT 32
#define RELAY_FLIP  33
#define RELAY_ON  HIGH
#define RELAY_OFF LOW

// ===== Servo config =====
#define SERVOMIN  325
#define SERVOMAX  650
int angleToPulse(int ang) { return map(ang, 0, 180, SERVOMIN, SERVOMAX); }

// ===== MPU6050 config =====
#define MPU_ADDR 0x68
#define RAD_TO_DEG (180.0 / 3.14159265359)
#define TILT_THRESHOLD 25.0

int16_t accX, accY, accZ;
double roll, pitch;

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  Wire.setClock(400000);

  // Relay
  pinMode(RELAY_LEFT, OUTPUT);
  pinMode(RELAY_RIGHT, OUTPUT);
  pinMode(RELAY_FLIP, OUTPUT);
  digitalWrite(RELAY_LEFT, RELAY_OFF);
  digitalWrite(RELAY_RIGHT, RELAY_OFF);
  digitalWrite(RELAY_FLIP, RELAY_OFF);

  // Servo
  board1.begin();
  board1.setPWMFreq(60);
  board1.setPWM(0, 0, angleToPulse(0));
  board1.setPWM(1, 0, angleToPulse(0));
  board1.setPWM(2, 0, angleToPulse(0));

  // MPU6050
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); Wire.write(0);
  Wire.endTransmission(true);
  delay(100);

  // LoRa
  SPI.begin(18, 19, 23, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_BAND)) {
    Serial.println("LoRa init failed!");
    while (1) delay(1000);
  }
  Serial.println("Sender ready!");
}

void readMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, 6, true);

  accX = Wire.read() << 8 | Wire.read();
  accY = Wire.read() << 8 | Wire.read();
  accZ = Wire.read() << 8 | Wire.read();

  roll  = atan2(accY, accZ) * RAD_TO_DEG;
  pitch = atan(-accX / sqrt((accY * accY) + (accZ * accZ))) * RAD_TO_DEG;
}

void servoLeft()  { board1.setPWM(3, 0, angleToPulse(180)); }
void servoRight() { board1.setPWM(1, 0, angleToPulse(-90)); }
void servoFlip()  { board1.setPWM(2, 0, angleToPulse(180)); }
void servoReset() {
  board1.setPWM(3, 0, angleToPulse(0));
  board1.setPWM(1, 0, angleToPulse(0));
  board1.setPWM(2, 0, angleToPulse(0));
}

void loop() {
  readMPU();

  bool rl = false, rr = false, rf = false;

  if (roll >  TILT_THRESHOLD) rr = true;
  else if (roll < -TILT_THRESHOLD) rl = true;
  if (pitch >  TILT_THRESHOLD) rf = true;

  // Relay control (local)
  digitalWrite(RELAY_LEFT,  rl ? RELAY_ON : RELAY_OFF);
  digitalWrite(RELAY_RIGHT, rr ? RELAY_ON : RELAY_OFF);
  digitalWrite(RELAY_FLIP,  rf ? RELAY_ON : RELAY_OFF);

  // Servo control
  if (rr) servoRight();
  else if (rl) servoLeft();
  else if (rf) servoFlip();
  else servoReset();

  // Send via LoRa: roll,pitch,rl,rr,rf
  LoRa.beginPacket();
  LoRa.print(roll, 2); LoRa.print(",");
  LoRa.print(pitch, 2); LoRa.print(",");
  LoRa.print(rl); LoRa.print(",");
  LoRa.print(rr); LoRa.print(",");
  LoRa.print(rf);
  LoRa.endPacket();

  Serial.print("Sent => Roll: ");
  Serial.print(roll, 2);
  Serial.print(" Pitch: ");
  Serial.print(pitch, 2);
  Serial.print(" RL=");
  Serial.print(rl);
  Serial.print(" RR=");
  Serial.print(rr);
  Serial.print(" RF=");
  Serial.println(rf);

  delay(250);
}
