#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>

// nRF24L01-ის პინები: CE = 7, CSN = 8
RF24 radio(7, 8);

// კავშირის მისამართი (იგივე უნდა ეწეროს რობოტის კოდშიც!)
const byte address[6] = "00001";

// ჯოისტიკის პინები
const int joyX = A0;
const int joyY = A1;

// ცენტრალური ზონა (Deadzone), რომ ჯოისტიკმა შემთხვევით არ დაძრას რობოტი
const int lowThreshold = 400;
const int highThreshold = 620;

char command = 'S';

void setup() {
  // Serial.begin(9600); 
  
  radio.begin();
  radio.openWritingPipe(address);
  radio.setPALevel(RF24_PA_LOW); // თუ შორს გინდა, შეცვალე RF24_PA_HIGH-ით
  radio.stopListening();         // პულტი მხოლოდ აგზავნის (Transmitter)
  
  // Serial.println("პულტი მზადაა!");
}

void loop() {
  int xValue = analogRead(joyX);
  int yValue = analogRead(joyY);

  // მიმართულების განსაზღვრა
  if (yValue > highThreshold) {
    command = 'F'; // წინ
  } else if (yValue < lowThreshold) {
    command = 'B'; // უკან
  } else if (xValue < lowThreshold) {
    command = 'L'; // მარცხნივ
  } else if (xValue > highThreshold) {
    command = 'R'; // მარჯვნივ
  } else {
    command = 'S'; // გაჩერება
  }

  // ბრძანების გაგზავნა
  bool ok = radio.write(&command, sizeof(command));

  // მონიტორზე შემოწმება
  // Serial.print("X: "); Serial.print(xValue);
  // Serial.print(" | Y: "); Serial.print(yValue);
  // Serial.print(" | ბრძანება: "); Serial.print(command);
  // Serial.println(ok ? " [გაიგზავნა]" : " [შეცდომა]");

  delay(50); // მცირე პაუზა სტაბილურობისთვის
}