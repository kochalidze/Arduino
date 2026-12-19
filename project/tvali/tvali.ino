// #include <Stepper.h>

// // 28BYJ-48 ძრავის სრული ბრუნის რაოდენობა (360° = 2048 ბიჯი)
// const int STEPS_PER_REV = 2048;

// // 60 გრადუსის შესაბამისი ბიჯები: 2048 * (60 / 360) ≈ 341
// const int STEPS_60_DEG = 341;

// // ULN2003-ის IN1, IN2, IN3, IN4 პინების მიერთება Arduino-სთან
// // ყურადღება: Stepper ბიბლიოთეკაში თანმიმდევრობა ხშირად IN1, IN3, IN2, IN4 არის
// const int IN1 = 8;
// const int IN2 = 9;
// const int IN3 = 10;
// const int IN4 = 11;

// Stepper myStepper(STEPS_PER_REV, IN1, IN3, IN2, IN4);

// void setup() {
//   // ძრავის სიჩქარე (RPM). 28BYJ-48-ისთვის 10–15 RPM უსაფრთხო და სტაბილურია
//   myStepper.setSpeed(10);
// }

// void loop() {
//   // 1. მობრუნება 60°-ით ერთ მხარეს
//   myStepper.step(STEPS_60_DEG);
//   delay(400);

//   // 2. დაბრუნება საწყის წერტილში (-60°)
//   myStepper.step(-STEPS_60_DEG);
//   delay(400);

//   // 3. მობრუნება 60°-ით მეორე მხარეს
//   myStepper.step(-STEPS_60_DEG);
//   delay(400);

//   // 4. დაბრუნება საწყის წერტილში (+60°)
//   myStepper.step(STEPS_60_DEG);
//   delay(400);
// }


#include <LedControl.h>

const int DIN_PIN = 3;
const int CS_PIN  = 4;
const int CLK_PIN = 5;

// (DIN, CLK, CS, მოდულების რაოდენობა)
LedControl lc = LedControl(DIN_PIN, CLK_PIN, CS_PIN, 1);

// 8x8 ბიტმაპები: თითო ელემენტი = 1 სტრიქონი (8 ბიტი)
const byte eyesOpen[8] = {
  0b00000000,
  0b01111110,
  0b01000010,
  0b01011010,
  0b01011010,
  0b01000010,
  0b01111110,
  0b00000000
};

const byte eyesHalf[8] = {
  0b00000000,
  0b00000000,
  0b00000000,
  0b00000000,
  0b01011010,
  0b01111110,
  0b00000000,
  0b00000000
};

const byte eyesClosed[8] = {
  0b00000000,
  0b00000000,
  0b00000000,
  0b00000000,
  0b00000000,
  0b00000000,
  0b01111110,
  0b00000000
};

void drawFrame(const byte frame[8]) {
  for (int row = 0; row < 8; row++) {
    lc.setRow(0, row, frame[row]);
  }
}

void blinkOnce() {
  drawFrame(eyesHalf);
  delay(55);
  drawFrame(eyesClosed);
  delay(120);
  drawFrame(eyesHalf);
  delay(55);
  drawFrame(eyesOpen);
}

void setup() {
  lc.shutdown(0, false);      // გამოიყვანე sleep რეჟიმიდან
  lc.setIntensity(0, 6);       // სიკაშკაშე: 0..15
  lc.clearDisplay(0);
  drawFrame(eyesOpen);
  randomSeed(analogRead(A0));
}

void loop() {
  // თვალები ღიაა შემთხვევითი ინტერვალით (1.8 - 4.2 წამი)
  unsigned long openDuration = random(1800, 4200);
  delay(openDuration);

  // ხამხამი
  blinkOnce();

  // ~20% შანსით ორმაგი სწრაფი ხამხამი
  if (random(0, 100) < 20) {
    delay(90);
    blinkOnce();
  }
}