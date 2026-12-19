#include <Servo.h>

// --- ცეცხლის 3 სენსორის პინები ---
const int FLAME_LEFT_PIN   = A0;
const int FLAME_CENTER_PIN = A1;
const int FLAME_RIGHT_PIN  = A2;

// --- დანარჩენი პინები ---
const int TRIG_PIN = 12;
const int ECHO_PIN = 13;

const int SERVO_PIN = 3;
const int PUMP_RELAY_PIN = 11;

// TB6612FNG პინები
const int PWMA = 5;
const int AIN1 = 7;
const int AIN2 = 8;

const int PWMB = 6;
const int BIN1 = 2;
const int BIN2 = 4;

// --- პარამეტრები ---
const int TARGET_DISTANCE_CM = 20;      // გაჩერების მანძილი
const int SERVO_REST_ANGLE = 0;         // საწყისი კუთხე
const int SERVO_SPRAY_ANGLE = 45;       // აწევის კუთხე
const unsigned long SPRAY_TIME_MS = 2000; // მიშხეფების დრო (მს)

const int DRIVE_SPEED = 160;            // წინ სვლის სიჩქარე (0-255)
const int TURN_SPEED = 140;             // მოხვევის სიჩქარე (0-255)
const bool RELAY_ACTIVE_HIGH = true;    // თუ რელე LOW-ზე ირთვება, შეცვალე false-ით

// ავტო-კალიბრაცია სტარტზე
int baseLeft = 500, baseCenter = 500, baseRight = 500;
const int FLAME_DELTA_TRIGGER = 150;    // რამდენით უნდა შეიცვალოს ფონისგან

Servo armServo;

void setup() {
  Serial.begin(9600);

  pinMode(FLAME_LEFT_PIN, INPUT);
  pinMode(FLAME_CENTER_PIN, INPUT);
  pinMode(FLAME_RIGHT_PIN, INPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(PUMP_RELAY_PIN, OUTPUT);

  pinMode(PWMA, OUTPUT);
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);

  pinMode(PWMB, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);

  setPump(false);

  armServo.attach(SERVO_PIN);
  armServo.write(SERVO_REST_ANGLE);
  stopMotors();

  delay(500);

  // საწყისი ფონის კალიბრაცია (ცეცხლის გარეშე)
  long sumL = 0, sumC = 0, sumR = 0;
  for (int i = 0; i < 20; i++) {
    sumL += analogRead(FLAME_LEFT_PIN);
    sumC += analogRead(FLAME_CENTER_PIN);
    sumR += analogRead(FLAME_RIGHT_PIN);
    delay(25);
  }
  baseLeft   = sumL / 20;
  baseCenter = sumC / 20;
  baseRight  = sumR / 20;

  Serial.print("Baseline L/C/R: ");
  Serial.print(baseLeft); Serial.print(" / ");
  Serial.print(baseCenter); Serial.print(" / ");
  Serial.println(baseRight);
  Serial.println("Ready. Waiting for fire...");
}

void loop() {
  int valL = analogRead(FLAME_LEFT_PIN);
  int valC = analogRead(FLAME_CENTER_PIN);
  int valR = analogRead(FLAME_RIGHT_PIN);

  int diffL = abs(valL - baseLeft);
  int diffC = abs(valC - baseCenter);
  int diffR = abs(valR - baseRight);

  bool fireL = diffL >= FLAME_DELTA_TRIGGER;
  bool fireC = diffC >= FLAME_DELTA_TRIGGER;
  bool fireR = diffR >= FLAME_DELTA_TRIGGER;

  long distCm = readDistanceCm();

  Serial.print("dL:"); Serial.print(diffL);
  Serial.print(" dC:"); Serial.print(diffC);
  Serial.print(" dR:"); Serial.print(diffR);
  Serial.print(" | Dist:"); Serial.print(distCm);
  Serial.println("cm");

  if (!fireL && !fireC && !fireR) {
    // ცეცხლი არ ჩანს
    stopMotors();
  } else if (fireC && diffC >= diffL && diffC >= diffR) {
    // ცეცხლი ცენტრშია (ან ყველაზე ძლიერია ცენტრში)
    if (distCm > 0 && distCm <= TARGET_DISTANCE_CM) {
      stopMotors();
      extinguishFire();
    } else {
      moveForward(DRIVE_SPEED);
    }
  } else if (diffL > diffR) {
    // ცეცხლი მარცხნივაა -> მოხვევა მარცხნივ
    turnLeft(TURN_SPEED);
  } else {
    // ცეცხლი მარჯვნივაა -> მოხვევა მარჯვნივ
    turnRight(TURN_SPEED);
  }

  delay(60);
}

void extinguishFire() {
  Serial.println("Target reached! Lifting servo 45 deg and spraying...");
  armServo.write(SERVO_SPRAY_ANGLE);
  delay(400);

  setPump(true);
  delay(SPRAY_TIME_MS);
  setPump(false);

  delay(300);
  armServo.write(SERVO_REST_ANGLE);
  delay(400);
  Serial.println("Extinguish cycle complete.");
}

void setPump(bool on) {
  if (RELAY_ACTIVE_HIGH) {
    digitalWrite(PUMP_RELAY_PIN, on ? HIGH : LOW);
  } else {
    digitalWrite(PUMP_RELAY_PIN, on ? LOW : HIGH);
  }
}

void moveForward(int speedVal) {
  digitalWrite(AIN1, HIGH);
  digitalWrite(AIN2, LOW);
  analogWrite(PWMA, speedVal);

  digitalWrite(BIN1, HIGH);
  digitalWrite(BIN2, LOW);
  analogWrite(PWMB, speedVal);
}

void turnLeft(int speedVal) {
  digitalWrite(AIN1, LOW);
  digitalWrite(AIN2, HIGH);
  analogWrite(PWMA, speedVal);

  digitalWrite(BIN1, HIGH);
  digitalWrite(BIN2, LOW);
  analogWrite(PWMB, speedVal);
}

void turnRight(int speedVal) {
  digitalWrite(AIN1, HIGH);
  digitalWrite(AIN2, LOW);
  analogWrite(PWMA, speedVal);

  digitalWrite(BIN1, LOW);
  digitalWrite(BIN2, HIGH);
  analogWrite(PWMB, speedVal);
}

void stopMotors() {
  analogWrite(PWMA, 0);
  analogWrite(PWMB, 0);
  digitalWrite(AIN1, LOW);
  digitalWrite(AIN2, LOW);
  digitalWrite(BIN1, LOW);
  digitalWrite(BIN2, LOW);
}

long readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1;

  return duration * 0.034 / 2;
}
// #include <Servo.h>
// #include <SPI.h>
// #include <nRF24L01.h>
// #include <RF24.h>

// // --- ცეცხლის 3 სენსორის პინები ---
// const int FLAME_LEFT_PIN   = A0;
// const int FLAME_CENTER_PIN = A1;
// const int FLAME_RIGHT_PIN  = A2;

// // --- დანარჩენი პინები ---
// const int TRIG_PIN = 0;
// const int ECHO_PIN = 1;

// const int SERVO_PIN = A5;
// const int PUMP_RELAY_PIN = 2;

// // TB6612FNG პინები
// const int PWMA = 5;
// const int AIN1 = 7;
// const int AIN2 = 8;

// const int PWMB = 6;
// const int BIN1 = 3;
// const int BIN2 = 4;

// // --- nRF24L01 პინები თავისუფალ პინებზე (0, 1, A5 + A3, A4) ---
// const int NRF_CE_PIN   = A3;
// const int NRF_CSN_PIN  = A4;
// const int NRF_MOSI_PIN = 11;
// const int NRF_MISO_PIN = 12;
// const int NRF_SCK_PIN  = 13;

// RF24 radio(NRF_CE_PIN, NRF_CSN_PIN);
// const byte address[6] = "00001";

// struct ControlPacket {
//   int16_t x; // -255..255
//   int16_t y; // -255..255
// };

// // --- პარამეტრები ---
// const int TARGET_DISTANCE_CM = 20;      // გაჩერების მანძილი
// const int SERVO_REST_ANGLE = 0;         // საწყისი კუთხე
// const int SERVO_SPRAY_ANGLE = 45;       // აწევის კუთხე
// const unsigned long SPRAY_TIME_MS = 2000; // მიშხეფების დრო (მს)

// const int DRIVE_SPEED = 160;            // წინ სვლის სიჩქარე (0-255)
// const int TURN_SPEED = 140;             // მოხვევის სიჩქარე (0-255)
// const bool RELAY_ACTIVE_HIGH = true;    // თუ რელე LOW-ზე ირთვება, შეცვალე false-ით

// // ავტო-კალიბრაცია სტარტზე
// int baseLeft = 500, baseCenter = 500, baseRight = 500;
// const int FLAME_DELTA_TRIGGER = 150;    // რამდენით უნდა შეიცვალოს ფონისგან

// unsigned long lastRemoteActiveMs = 0;
// const unsigned long REMOTE_HOLD_MS = 300;

// Servo armServo;

// void setup() {
//   Serial.begin(9600);

//   pinMode(FLAME_LEFT_PIN, INPUT);
//   pinMode(FLAME_CENTER_PIN, INPUT);
//   pinMode(FLAME_RIGHT_PIN, INPUT);

//   pinMode(TRIG_PIN, OUTPUT);
//   pinMode(ECHO_PIN, INPUT);
//   pinMode(PUMP_RELAY_PIN, OUTPUT);

//   pinMode(PWMA, OUTPUT);
//   pinMode(AIN1, OUTPUT);
//   pinMode(AIN2, OUTPUT);

//   pinMode(PWMB, OUTPUT);
//   pinMode(BIN1, OUTPUT);
//   pinMode(BIN2, OUTPUT);

//   setPump(false);

//   armServo.attach(SERVO_PIN);
//   armServo.write(SERVO_REST_ANGLE);
//   stopMotors();

//   if (radio.begin()) {
//     radio.setPALevel(RF24_PA_LOW);
//     radio.setDataRate(RF24_1MBPS);
//     radio.openReadingPipe(0, address);
//     radio.startListening();
//   }

//   delay(500);

//   // საწყისი ფონის კალიბრაცია (ცეცხლის გარეშე)
//   long sumL = 0, sumC = 0, sumR = 0;
//   for (int i = 0; i < 20; i++) {
//     sumL += analogRead(FLAME_LEFT_PIN);
//     sumC += analogRead(FLAME_CENTER_PIN);
//     sumR += analogRead(FLAME_RIGHT_PIN);
//     delay(25);
//   }
//   baseLeft   = sumL / 20;
//   baseCenter = sumC / 20;
//   baseRight  = sumR / 20;

//   Serial.print("Baseline L/C/R: ");
//   Serial.print(baseLeft); Serial.print(" / ");
//   Serial.print(baseCenter); Serial.print(" / ");
//   Serial.println(baseRight);
//   Serial.println("Ready. Waiting for fire or remote...");
// }

// void loop() {
//   ControlPacket pkt = {0, 0};
//   bool gotPacket = false;

//   while (radio.available()) {
//     radio.read(&pkt, sizeof(pkt));
//     gotPacket = true;
//   }

//   if (gotPacket && (abs(pkt.x) > 10 || abs(pkt.y) > 10)) {
//     lastRemoteActiveMs = millis();
//   }

//   // პულტით მართვა ნებისმიერ მხარეს (აქტიური სიგნალისას)
//   if (millis() - lastRemoteActiveMs <= REMOTE_HOLD_MS) {
//     driveFromJoystick(pkt.x, pkt.y);
//     return;
//   }

//   int valL = analogRead(FLAME_LEFT_PIN);
//   int valC = analogRead(FLAME_CENTER_PIN);
//   int valR = analogRead(FLAME_RIGHT_PIN);

//   int diffL = abs(valL - baseLeft);
//   int diffC = abs(valC - baseCenter);
//   int diffR = abs(valR - baseRight);

//   bool fireL = diffL >= FLAME_DELTA_TRIGGER;
//   bool fireC = diffC >= FLAME_DELTA_TRIGGER;
//   bool fireR = diffR >= FLAME_DELTA_TRIGGER;

//   long distCm = readDistanceCm();

//   Serial.print("dL:"); Serial.print(diffL);
//   Serial.print(" dC:"); Serial.print(diffC);
//   Serial.print(" dR:"); Serial.print(diffR);
//   Serial.print(" | Dist:"); Serial.print(distCm);
//   Serial.println("cm");

//   if (!fireL && !fireC && !fireR) {
//     // ცეცხლი არ ჩანს
//     stopMotors();
//   } else if (fireC && diffC >= diffL && diffC >= diffR) {
//     // ცეცხლი ცენტრშია (ან ყველაზე ძლიერია ცენტრში)
//     if (distCm > 0 && distCm <= TARGET_DISTANCE_CM) {
//       stopMotors();
//       extinguishFire();
//     } else {
//       moveForward(DRIVE_SPEED);
//     }
//   } else if (diffL > diffR) {
//     // ცეცხლი მარცხნივაა -> მოხვევა მარცხნივ
//     turnLeft(TURN_SPEED);
//   } else {
//     // ცეცხლი მარჯვნივაა -> მოხვევა მარჯვნივ
//     turnRight(TURN_SPEED);
//   }

//   delay(60);
// }

// void driveFromJoystick(int x, int y) {
//   int leftSpeed  = constrain(y + x, -255, 255);
//   int rightSpeed = constrain(y - x, -255, 255);

//   setMotorA(leftSpeed);
//   setMotorB(rightSpeed);
// }

// void setMotorA(int spd) {
//   if (spd > 0) {
//     digitalWrite(AIN1, HIGH);
//     digitalWrite(AIN2, LOW);
//     analogWrite(PWMA, spd);
//   } else if (spd < 0) {
//     digitalWrite(AIN1, LOW);
//     digitalWrite(AIN2, HIGH);
//     analogWrite(PWMA, -spd);
//   } else {
//     analogWrite(PWMA, 0);
//     digitalWrite(AIN1, LOW);
//     digitalWrite(AIN2, LOW);
//   }
// }

// void setMotorB(int spd) {
//   if (spd > 0) {
//     digitalWrite(BIN1, HIGH);
//     digitalWrite(BIN2, LOW);
//     analogWrite(PWMB, spd);
//   } else if (spd < 0) {
//     digitalWrite(BIN1, LOW);
//     digitalWrite(BIN2, HIGH);
//     analogWrite(PWMB, -spd);
//   } else {
//     analogWrite(PWMB, 0);
//     digitalWrite(BIN1, LOW);
//     digitalWrite(BIN2, LOW);
//   }
// }

// void extinguishFire() {
//   Serial.println("Target reached! Lifting servo 45 deg and spraying...");
//   armServo.write(SERVO_SPRAY_ANGLE);
//   delay(400);

//   setPump(true);
//   delay(SPRAY_TIME_MS);
//   setPump(false);

//   delay(300);
//   armServo.write(SERVO_REST_ANGLE);
//   delay(400);
//   Serial.println("Extinguish cycle complete.");
// }

// void setPump(bool on) {
//   if (RELAY_ACTIVE_HIGH) {
//     digitalWrite(PUMP_RELAY_PIN, on ? HIGH : LOW);
//   } else {
//     digitalWrite(PUMP_RELAY_PIN, on ? LOW : HIGH);
//   }
// }

// void moveForward(int speedVal) {
//   setMotorA(speedVal);
//   setMotorB(speedVal);
// }

// void turnLeft(int speedVal) {
//   setMotorA(-speedVal);
//   setMotorB(speedVal);
// }

// void turnRight(int speedVal) {
//   setMotorA(speedVal);
//   setMotorB(-speedVal);
// }

// void stopMotors() {
//   setMotorA(0);
//   setMotorB(0);
// }

// long readDistanceCm() {
//   digitalWrite(TRIG_PIN, LOW);
//   delayMicroseconds(2);
//   digitalWrite(TRIG_PIN, HIGH);
//   delayMicroseconds(10);
//   digitalWrite(TRIG_PIN, LOW);

//   long duration = pulseIn(ECHO_PIN, HIGH, 30000);
//   if (duration == 0) return -1;

//   return duration * 0.034 / 2;
// }