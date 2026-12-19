#include <Stepper.h>

// 28BYJ-48 ძრავის სრული ბრუნის რაოდენობა (360° = 2048 ბიჯი)
const int STEPS_PER_REV = 2048;

// 60 გრადუსის შესაბამისი ბიჯები: 2048 * (60 / 360) ≈ 341
const int STEPS_60_DEG = 341;

// ULN2003-ის IN1, IN2, IN3, IN4 პინების მიერთება Arduino-სთან
// ყურადღება: Stepper ბიბლიოთეკაში თანმიმდევრობა ხშირად IN1, IN3, IN2, IN4 არის
const int IN1 = 8;
const int IN2 = 9;
const int IN3 = 10;
const int IN4 = 11;

Stepper myStepper(STEPS_PER_REV, IN1, IN2, IN3, IN4);

void setup() {
  // ძრავის სიჩქარე (RPM). 28BYJ-48-ისთვის 10–15 RPM უსაფრთხო და სტაბილურია
  myStepper.setSpeed(10);
}

void loop() {
  // 1. მობრუნება 60°-ით ერთ მხარეს
  myStepper.step(STEPS_60_DEG);
  delay(400);

  // 2. დაბრუნება საწყის წერტილში (-60°)
  myStepper.step(-STEPS_60_DEG);
  delay(400);

  // 3. მობრუნება 60°-ით მეორე მხარეს
  myStepper.step(-STEPS_60_DEG);
  delay(400);

  // 4. დაბრუნება საწყის წერტილში (+60°)
  myStepper.step(STEPS_60_DEG);
  delay(400);
}