#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <LedControl.h>

// --- DHT11 და LCD პარამეტრები ---
#define DHTPIN 2       // DHT11 'S' პინი -> D2
#define DHTTYPE DHT11  // სენსორის ტიპი

// თუ ეკრანზე ტექსტი არ გამოჩნდა, 0x27 შეცვალეთ 0x3F-ით
LiquidCrystal_I2C lcd(0x27, 16, 2);
DHT dht(DHTPIN, DHTTYPE);

// --- 8x8 მატრიცის პარამეტრები (MAX7219) ---
// პინები: DIN=12, CLK=11, CS=10, მოდულების რაოდენობა=1
LedControl lc = LedControl(12, 11, 10, 1);

// ღია თვალი (8x8)
byte eyeOpen[8] = {
  B00111100,
  B01000010,
  B10011001,
  B10111101,
  B10111101,
  B10011001,
  B01000010,
  B00111100
};

// ნახევრად დახუჭული თვალი
byte eyeHalf[8] = {
  B00000000,
  B00111100,
  B01000010,
  B10111101,
  B10111101,
  B01000010,
  B00111100,
  B00000000
};

// დახუჭული თვალი (ხაზი)
byte eyeClosed[8] = {
  B00000000,
  B00000000,
  B00000000,
  B11111111,
  B11111111,
  B00000000,
  B00000000,
  B00000000
};

// --- ტაიმერები (რომ delay-მ არ გაჭედოს ანიმაცია) ---
unsigned long lastDhtTime = 0;
const unsigned long dhtInterval = 2000; // DHT11 განახლება ყოველ 2 წამში

unsigned long lastEyeTime = 0;
int eyeStep = 0;
unsigned long eyeWait = 3000; // საწყისი პაუზა (ღია თვალი)

// ფუნქცია გამოსახულების დასახატად
void drawPattern(byte pattern[8]) {
  for (int row = 0; row < 8; row++) {
    lc.setRow(0, row, pattern[row]);
  }
}

void setup() {
  // LCD და DHT ინიციალიზაცია
  lcd.init();
  lcd.backlight();
  dht.begin();

  // მატრიცის ინიციალიზაცია
  lc.shutdown(0, false);   // ეკრანის ჩართვა
  lc.setIntensity(0, 8);   // სიკაშკაშე (0-დან 15-მდე)
  lc.clearDisplay(0);      // ეკრანის გასუფთავება
  drawPattern(eyeOpen);    // თავიდანვე გამოჩნდეს ღია თვალი

  // მისალმების ტექსტი
  lcd.setCursor(0, 0);
  lcd.print("DHT11 + LCD I2C");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");
  delay(2000);
  lcd.clear();
}

void loop() {
  unsigned long currentMillis = millis();

  // 1. DHT11-ის და LCD-ის განახლება ყოველ 2 წამში
  if (currentMillis - lastDhtTime >= dhtInterval) {
    lastDhtTime = currentMillis;

    float humidity = dht.readHumidity();
    float temperature = dht.readTemperature(); // °C

    if (isnan(humidity) || isnan(temperature)) {
      lcd.setCursor(0, 0);
      lcd.print("Sensor Error!   ");
      lcd.setCursor(0, 1);
      lcd.print("Check DHT11 wire");
    } else {
      lcd.setCursor(0, 0);
      lcd.print("Temp: ");
      lcd.print(temperature, 1);
      lcd.print((char)223); // ° სიმბოლო HD44780 LCD-ზე
      lcd.print("C   ");

      lcd.setCursor(0, 1);
      lcd.print("Hum : ");
      lcd.print(humidity, 1);
      lcd.print(" %   ");
    }
  }

  // 2. თვალის დახამხამების ანიმაცია (პარალელურად)
  if (currentMillis - lastEyeTime >= eyeWait) {
    lastEyeTime = currentMillis;

    if (eyeStep == 0) {
      drawPattern(eyeHalf);
      eyeWait = 70;
      eyeStep = 1;
    } else if (eyeStep == 1) {
      drawPattern(eyeClosed);
      eyeWait = 120;
      eyeStep = 2;
    } else if (eyeStep == 2) {
      drawPattern(eyeHalf);
      eyeWait = 70;
      eyeStep = 3;
    } else {
      drawPattern(eyeOpen);
      eyeWait = 3000; // 3 წამი ღიაა
      eyeStep = 0;
    }
  }
}