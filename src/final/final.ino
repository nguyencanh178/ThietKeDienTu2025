#include <Wire.h>
#include <Arduino.h>

// ====================== CHÂN RELAY ======================
#define RELAY_MUL   4
#define RELAY_RIGHT 25
#define RELAY_LEFT  33
#define RELAY_LIFT  32
#define RELAY_ON    HIGH
#define RELAY_OFF   LOW

// ====================== NÚT NO ======================
#define BUTTON_PIN 27

// ====================== MPU ======================
#define MPU_ADDR 0x68
#define RAD_TO_DEG 57.2957795
#define TILT_ROLL 25.0
#define TILT_PITCH 30.0

// ====================== KALMAN ======================
typedef struct {
  double Q_angle, Q_bias, R_measure;
  double angle, bias, rate;
  double P[2][2];
} Kalman;

Kalman kalmanX, kalmanY;

int16_t accX, accY, accZ, gyroX, gyroY, gyroZ;
double kalXAngle = 0, kalYAngle = 0;
uint32_t lastTime;

// ====================== FreeRTOS ======================
TaskHandle_t taskButton;
TaskHandle_t taskMPU;
TaskHandle_t taskRelay;

QueueHandle_t relayQueue;

struct RelayCmd {
  int pin;
  bool state;
};

// ====================== KALMAN INIT ======================
void KalmanInit(Kalman *k) {
  k->Q_angle = 0.001;
  k->Q_bias = 0.003;
  k->R_measure = 0.03;
  k->angle = 0;
  k->bias = 0;
  k->P[0][0] = k->P[0][1] = k->P[1][0] = k->P[1][1] = 0;
}

double KalmanFilter(Kalman *k, double newAngle, double newRate, double dt) {
  k->rate = newRate - k->bias;
  k->angle += dt * k->rate;

  k->P[0][0] += dt * (dt*k->P[1][1] - k->P[0][1] - k->P[1][0] + k->Q_angle);
  k->P[0][1] -= dt * k->P[1][1];
  k->P[1][0] -= dt * k->P[1][1];
  k->P[1][1] += k->Q_bias * dt;

  double S = k->P[0][0] + k->R_measure;
  double K0 = k->P[0][0] / S;
  double K1 = k->P[1][0] / S;

  double y = newAngle - k->angle;
  k->angle += K0 * y;
  k->bias += K1 * y;

  double P00 = k->P[0][0];
  double P01 = k->P[0][1];

  k->P[0][0] -= K0 * P00;
  k->P[0][1] -= K0 * P01;
  k->P[1][0] -= K1 * P00;
  k->P[1][1] -= K1 * P01;

  return k->angle;
}

// ====================== MPU READ ======================
void readMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDR, 14, true);

  accX = (Wire.read() << 8 | Wire.read());
  accY = (Wire.read() << 8 | Wire.read());
  accZ = (Wire.read() << 8 | Wire.read());

  Wire.read(); Wire.read();  

  gyroX = (Wire.read() << 8 | Wire.read());
  gyroY = (Wire.read() << 8 | Wire.read());
  gyroZ = (Wire.read() << 8 | Wire.read());
}

void getAccelRP(double *roll, double *pitch) {
  *roll  = atan2(accY, accZ) * RAD_TO_DEG;
  *pitch = atan(-accX / sqrt(accY * accY + accZ * accZ)) * RAD_TO_DEG;
}

// ====================== TASK: Nút NO ======================
void ButtonTask(void *p) {
  bool last = HIGH;

  for (;;) {
    bool st = digitalRead(BUTTON_PIN);

    if (st != last) {
      last = st;

      RelayCmd cmd;
      cmd.pin = RELAY_MUL;
      cmd.state = (st == LOW);

      xQueueSend(relayQueue, &cmd, 0);

      Serial.println(cmd.state ? "BTN→MUL ON" : "BTN→MUL OFF");
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ====================== TASK: MPU + Kalman ======================
void MpuTask(void *p) {
  for (;;) {
    readMPU();

    double dt = (micros() - lastTime) / 1e6;
    lastTime = micros();

    double roll, pitch;
    getAccelRP(&roll, &pitch);

    double gx = gyroX / 131.0;
    double gy = gyroY / 131.0;

    kalXAngle = KalmanFilter(&kalmanX, roll, gx, dt);
    kalYAngle = KalmanFilter(&kalmanY, pitch, gy, dt);

    // ===== NGHIÊNG PHẢI =====
    RelayCmd cmd;

    cmd.pin = RELAY_RIGHT;
    cmd.state = (kalXAngle > TILT_ROLL);
    xQueueSend(relayQueue, &cmd, 0);

    // ===== NGHIÊNG TRÁI =====
    cmd.pin = RELAY_LEFT;
    cmd.state = (kalXAngle < -TILT_ROLL);
    xQueueSend(relayQueue, &cmd, 0);

    // ===== LẬT =====
    cmd.pin = RELAY_LIFT;
    cmd.state = (abs(kalYAngle) > TILT_PITCH);
    xQueueSend(relayQueue, &cmd, 0);

    Serial.printf("ROLL: %.2f | PITCH: %.2f\n", kalXAngle, kalYAngle);

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ====================== TASK: Relay Control ======================
void RelayTask(void *p) {
  RelayCmd cmd;

  for (;;) {
    if (xQueueReceive(relayQueue, &cmd, portMAX_DELAY)) {
      digitalWrite(cmd.pin, cmd.state ? RELAY_ON : RELAY_OFF);
    }
  }
}

// ====================== SETUP ======================
void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  pinMode(RELAY_MUL, OUTPUT);
  pinMode(RELAY_LEFT, OUTPUT);
  pinMode(RELAY_RIGHT, OUTPUT);
  pinMode(RELAY_LIFT, OUTPUT);

  digitalWrite(RELAY_MUL, RELAY_OFF);
  digitalWrite(RELAY_LEFT, RELAY_OFF);
  digitalWrite(RELAY_RIGHT, RELAY_OFF);
  digitalWrite(RELAY_LIFT, RELAY_OFF);

  Wire.begin(21, 22);
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0);
  Wire.endTransmission(true);

  KalmanInit(&kalmanX);
  KalmanInit(&kalmanY);

  readMPU();
  double r, p;
  getAccelRP(&r, &p);
  kalmanX.angle = r;
  kalmanY.angle = p;
  lastTime = micros();

  relayQueue = xQueueCreate(10, sizeof(RelayCmd));

  xTaskCreatePinnedToCore(ButtonTask, "Button", 2048, NULL, 2, &taskButton, 1);
  xTaskCreatePinnedToCore(MpuTask, "MPU", 4096, NULL, 2, &taskMPU, 1);
  xTaskCreatePinnedToCore(RelayTask, "Relay", 2048, NULL, 3, &taskRelay, 0);

  Serial.println("SYSTEM READY");
}

void loop() {
  vTaskDelay(portMAX_DELAY);
}
