#include <LedControl.h>

// პინები: DIN, CLK, CS, მატრიცების რაოდენობა
LedControl lc = LedControl(11, 13, 10, 1);

// 8x8 გულის ფორმა (1 = ჩართული ნათურა, 0 = გამორთული)
byte heart[8] = {
  B00000000,
  B01100110,
  B11111111,
  B11111111,
  B11111111,
  B01111110,
  B00111100,
  B00011000
};

void setup() {
  lc.shutdown(0, false);   // მატრიცის გაღვიძება (ენერგიის დაზოგვის რეჟიმიდან გამოსვლა)
  lc.setIntensity(0, 8);   // სიკაშკაშე (0-დან 15-მდე)
  lc.clearDisplay(0);      // ეკრანის გასუფთავება
}

void drawHeart(byte pattern[8]) {
  for (int row = 0; row < 8; row++) {
    lc.setRow(0, row, pattern[row]);
  }
}

void loop() {
  drawHeart(heart);
  delay(1000);
}