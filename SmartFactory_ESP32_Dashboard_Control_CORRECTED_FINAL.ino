/*
  SMART FACTORY — ESP32 DASHBOARD + PHYSICAL JOYSTICK FIRMWARE
  Board: ESP32 Dev Module | Serial: 115200 baud

  Servos: S1 Base=13, S2 Shoulder=14, S3 Elbow=18, S4 Gripper=19
  Joysticks: J1 X/Y=32/33, J2 X/Y=34/35, SW=25/26
  DS18B20 DATA=4 | MPU6050 SDA=21 SCL=22

  Control modes: MODE:DASHBOARD | MODE:VIRTUAL | MODE:JOYSTICK
  Servo commands: SET:S1:90 ... SET:S4:180 (S4: 180=open, 0=close)
  E-stop: ESTOP:1 / ESTOP:0 (software command lock only)

  Behaviour:
  - Joystick centre/release holds the current target. No automatic HOME.
  - Physical joystick centres are calibrated at boot; leave both sticks centred.
  - Physical joystick movement is rate-limited to about 12 degrees/second max.
  - Servo outputs are attached only when a servo receives its first command.
    The first command can still move a servo from its unknown physical
    position; support the arm.
  - Gripper travel is limited to the measured range: OPEN=70, CLOSE=44.

  Prototype software lock only. NOT a safety-rated E-stop.
*/
#include <ESP32Servo.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

#define SERVO1_PIN 13
#define SERVO2_PIN 14
#define SERVO3_PIN 18
#define SERVO4_PIN 19
#define J1_X 32
#define J1_Y 33
#define J1_SW 25
#define J2_X 34
#define J2_Y 35
#define J2_SW 26
#define DS18B20_PIN 4
#define MPU_ADDR 0x68

const int GRIP_OPEN = 76;
const int GRIP_CLOSE = 44;

const int SERVO_PINS[4] = {SERVO1_PIN, SERVO2_PIN, SERVO3_PIN, SERVO4_PIN};
Servo s1, s2, s3, s4;
Servo* servo[4] = {&s1, &s2, &s3, &s4};
bool servoAttached[4] = {false, false, false, false};
int currentAngle[4] = {90, 75, 70, GRIP_OPEN};
int targetAngle[4]  = {90, 75, 70, GRIP_OPEN};

const int SERVO_MIN[4] = {0, 0, 0, GRIP_CLOSE};
const int SERVO_MAX[4] = {180, 180, 180, GRIP_OPEN};

OneWire oneWire(DS18B20_PIN);
DallasTemperature tempSensor(&oneWire);
String rxLine;

enum ControlMode { MODE_DASHBOARD, MODE_VIRTUAL, MODE_PHYSICAL };
ControlMode controlMode = MODE_DASHBOARD;
bool emergencyLocked = false;

unsigned long lastServoUpdate = 0;
unsigned long lastPhysicalUpdate = 0;
unsigned long lastTelemetry = 0;
unsigned long lastTempRequest = 0;
float temperatureC = DEVICE_DISCONNECTED_C;
int16_t axRaw = 0, ayRaw = 0, azRaw = 0;
float ax = 0, ay = 0, az = 0, vibrationG = 0;

const int JOY_PINS[4] = {J1_X, J1_Y, J2_X, J2_Y};
const int JOY_DIRECTION[4] = {1, -1, 1, -1};
int joystickCenter[4] = {2048, 2048, 2048, 2048};
float physicalRateRemainder[4] = {0, 0, 0, 0};
const int JOYSTICK_DEADZONE = 320;
const float MAX_PHYSICAL_DEG_PER_SECOND = 12.0f;

void writeMPU(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission(true);
}

void readMPU() {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)6, (uint8_t)true) != 6) return;
  axRaw = (int16_t)((Wire.read() << 8) | Wire.read());
  ayRaw = (int16_t)((Wire.read() << 8) | Wire.read());
  azRaw = (int16_t)((Wire.read() << 8) | Wire.read());
  ax = axRaw / 16384.0f;
  ay = ayRaw / 16384.0f;
  az = azRaw / 16384.0f;
  vibrationG = sqrtf(ax * ax + ay * ay + az * az); // Includes gravity; not RMS.
}

void calibratePhysicalJoysticks() {
  const int samples = 80;
  long sums[4] = {0, 0, 0, 0};
  Serial.println("JOYSTICK CALIBRATION: keep both sticks centred...");
  for (int sample = 0; sample < samples; sample++) {
    for (int i = 0; i < 4; i++) sums[i] += analogRead(JOY_PINS[i]);
    delay(4);
  }
  for (int i = 0; i < 4; i++) joystickCenter[i] = (int)(sums[i] / samples);
  Serial.printf("JOY_CENTER:%d,%d,%d,%d\n", joystickCenter[0], joystickCenter[1], joystickCenter[2], joystickCenter[3]);
}

void attachServoAtCommandedPosition(int index, int firstAngle) {
  if (servoAttached[index]) return;
  servo[index]->setPeriodHertz(50);
  servo[index]->attach(SERVO_PINS[index], 500, 2400);
  servoAttached[index] = true;
  currentAngle[index] = constrain(firstAngle, SERVO_MIN[index], SERVO_MAX[index]);
  targetAngle[index] = currentAngle[index];
  servo[index]->write(currentAngle[index]);
}

void setTarget(int index, int angle) {
  if (index < 0 || index > 3) return;
  int safeAngle;
  if (index == 3) safeAngle = (angle >= 90) ? GRIP_OPEN : GRIP_CLOSE;
  else safeAngle = constrain(angle, SERVO_MIN[index], SERVO_MAX[index]);

  if (!servoAttached[index]) attachServoAtCommandedPosition(index, safeAngle);
  else targetAngle[index] = safeAngle;
}

void processCommand(String cmd) {
  cmd.trim();
  if (!cmd.length()) return;

  if (cmd == "ESTOP:1") {
    emergencyLocked = true;
    for (int i = 0; i < 4; i++) targetAngle[i] = currentAngle[i];
    Serial.println("ACK:ESTOP:1");
    return;
  }
  if (cmd == "ESTOP:0") {
    emergencyLocked = false;
    Serial.println("ACK:ESTOP:0");
    return;
  }
  if (cmd == "MODE:DASHBOARD" || cmd == "MODE:VIRTUAL" || cmd == "MODE:JOYSTICK") {
    if (emergencyLocked) { Serial.println("ESTOP:LOCKED"); return; }
    if (cmd == "MODE:DASHBOARD") controlMode = MODE_DASHBOARD;
    else if (cmd == "MODE:VIRTUAL") controlMode = MODE_VIRTUAL;
    else controlMode = MODE_PHYSICAL;
    for (int i = 0; i < 4; i++) physicalRateRemainder[i] = 0;
    Serial.print("ACK:"); Serial.println(cmd);
    return;
  }
  if (cmd.startsWith("SET:S")) {
    if (emergencyLocked) { Serial.println("ESTOP:LOCKED"); return; }
    if (controlMode != MODE_DASHBOARD && controlMode != MODE_VIRTUAL) {
      Serial.println("MODE:JOYSTICK"); return;
    }
    int separator = cmd.indexOf(':', 5);
    if (separator < 0) return;
    int servoNumber = cmd.substring(5, separator).toInt();
    int angle = cmd.substring(separator + 1).toInt();
    if (servoNumber < 1 || servoNumber > 4) return;
    setTarget(servoNumber - 1, angle);
    Serial.printf("ACK:SET:S%d:%d\n", servoNumber, targetAngle[servoNumber - 1]);
  }
}

void readSerialCommands() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (rxLine.length()) { processCommand(rxLine); rxLine = ""; }
    } else if (rxLine.length() < 80) rxLine += c;
    else rxLine = "";
  }
}

void updatePhysicalJoysticks() {
  if (controlMode != MODE_PHYSICAL || emergencyLocked) return;
  const unsigned long now = millis();
  if (now - lastPhysicalUpdate < 50) return;
  unsigned long elapsed = now - lastPhysicalUpdate;
  lastPhysicalUpdate = now;
  if (elapsed > 150) elapsed = 150; // Ignore long pauses after browser/serial stalls.

  for (int i = 0; i < 4; i++) {
    int delta = analogRead(JOY_PINS[i]) - joystickCenter[i];
    int magnitude = abs(delta);
    if (magnitude <= JOYSTICK_DEADZONE) {
      physicalRateRemainder[i] = 0;
      continue; // Centre means HOLD current target.
    }
    float normalized = (float)(magnitude - JOYSTICK_DEADZONE) / (2047.0f - JOYSTICK_DEADZONE);
    normalized = constrain(normalized, 0.0f, 1.0f);
    float degrees = normalized * MAX_PHYSICAL_DEG_PER_SECOND * ((float)elapsed / 1000.0f);
    physicalRateRemainder[i] += degrees;
    int wholeDegrees = (int)physicalRateRemainder[i];
    if (wholeDegrees < 1) continue;
    physicalRateRemainder[i] -= wholeDegrees;
    int direction = (delta > 0 ? 1 : -1) * JOY_DIRECTION[i];

    if (i == 3) {
      // Gripper is open/close only; use deliberate joystick travel to trigger.
      if (normalized >= 0.45f) {
        targetAngle[i] = (direction < 0) ? GRIP_CLOSE : GRIP_OPEN;
        if (!servoAttached[i]) attachServoAtCommandedPosition(i, targetAngle[i]);
      }
    } else {
      targetAngle[i] = constrain(targetAngle[i] + direction * wholeDegrees,
                                 SERVO_MIN[i], SERVO_MAX[i]);
      if (!servoAttached[i]) attachServoAtCommandedPosition(i, targetAngle[i]);
    }
  }
}

void updateServos() {
  const unsigned long now = millis();
  if (now - lastServoUpdate < 25) return;
  lastServoUpdate = now;
  if (emergencyLocked) return;
  for (int i = 0; i < 4; i++) {
    if (!servoAttached[i]) continue;
    if (currentAngle[i] < targetAngle[i]) currentAngle[i]++;
    else if (currentAngle[i] > targetAngle[i]) currentAngle[i]--;
    servo[i]->write(currentAngle[i]);
  }
}

void updateTemperature() {
  if (millis() - lastTempRequest >= 1000) {
    lastTempRequest = millis();
    float t = tempSensor.getTempCByIndex(0);
    if (t != DEVICE_DISCONNECTED_C && t > -40 && t < 125) temperatureC = t;
    tempSensor.requestTemperatures();
  }
}

void sendTelemetry() {
  if (millis() - lastTelemetry < 150) return;
  lastTelemetry = millis();
  readMPU();
  Serial.printf("TEMP:%.2f\n", temperatureC);
  Serial.printf("VIB:%.2f\n", vibrationG);
  Serial.printf("AX:%.2f\n", ax);
  Serial.printf("AY:%.2f\n", ay);
  Serial.printf("AZ:%.2f\n", az);
  Serial.printf("J1X:%d\n", analogRead(J1_X));
  Serial.printf("J1Y:%d\n", analogRead(J1_Y));
  Serial.printf("J2X:%d\n", analogRead(J2_X));
  Serial.printf("J2Y:%d\n", analogRead(J2_Y));
  for (int i = 0; i < 3; i++) Serial.printf("S%d:%d\n", i + 1, currentAngle[i]);
  // Dashboard expects 180 = open, 0 = closed.
  Serial.printf("S4:%d\n", currentAngle[3] >= (GRIP_OPEN + GRIP_CLOSE) / 2 ? 180 : 0);
  Serial.printf("J1SW:%s\n", digitalRead(J1_SW) == LOW ? "PRESSED" : "RELEASED");
  Serial.printf("J2SW:%s\n", digitalRead(J2_SW) == LOW ? "PRESSED" : "RELEASED");
  Serial.printf("MODE:%s\n", controlMode == MODE_DASHBOARD ? "DASHBOARD" : controlMode == MODE_VIRTUAL ? "VIRTUAL" : "JOYSTICK");
  Serial.printf("ESTOP:%s\n", emergencyLocked ? "LOCKED" : "CLEAR");
  Serial.println("-----------------------------");
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(J1_SW, INPUT_PULLUP);
  pinMode(J2_SW, INPUT_PULLUP);
  for (int i = 0; i < 4; i++) pinMode(JOY_PINS[i], INPUT);

  // Calibrate joystick electrical centres while both sticks are untouched.
  calibratePhysicalJoysticks();

  // Deliberately do not attach/write servos at boot: no forced HOME/90 command.
  tempSensor.begin();
  tempSensor.setWaitForConversion(false);
  tempSensor.requestTemperatures();
  Wire.begin(21, 22);
  delay(100);
  writeMPU(0x6B, 0x00);
  writeMPU(0x1C, 0x00);
  writeMPU(0x1B, 0x00);

  Serial.println("SMART FACTORY DASHBOARD FIRMWARE READY");
  Serial.println("MODE:DASHBOARD");
  Serial.println("SERVO OUTPUTS DISARMED UNTIL FIRST SET COMMAND");
}

void loop() {
  readSerialCommands();
  updatePhysicalJoysticks();
  updateServos();
  updateTemperature();
  sendTelemetry();
}