#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <IRremote.hpp>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <FS.h>
#include <SPIFFS.h>

// BLE UART UUIDs
#define SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_RX "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define CHARACTERISTIC_UUID_TX "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

BLECharacteristic *pTxCharacteristic;
bool deviceConnected = false;
String bleIncomingString = "";

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
    };
    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
      pServer->startAdvertising();
    }
};

class MyCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
      std::string rxValue = pCharacteristic->getValue();
      if (rxValue.length() > 0) {
        bleIncomingString = "";
        for (int i = 0; i < rxValue.length(); i++) {
          bleIncomingString += rxValue[i];
        }
        bleIncomingString.trim();
      }
    }
};

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --- ESP32-S3 SuperMini პინების კონფიგურაცია ---
#define RECV_PIN 10
#define SEND_PIN 20   // შეცვლილია 20-ზე შენი მოთხოვნის შესაბამისად

// ჯოისტიკის პინები
#define JOY_X   1   // VRX (მარცხნივ/მარჯვნივ)
#define JOY_Y   2   // VRY (ზევით/ქვევით)
#define JOY_SW  3   // SW (ღილაკი - OK)

// --- ჯოისტიკის ახალი, გაფართოებული ზღვრები (ცრუ დაწოლების ასაცილებლად) ---
#define JOY_THRESHOLD_LOW  600
#define JOY_THRESHOLD_HIGH 3500

// დაყოვნება მენიუში გადაადგილებისთვის (მეტად სტაბილური)
#define BTN_DELAY 280 

enum MenuState { MENU_READ, MENU_SAVED, MENU_SETTINGS, MENU_IMPORTED, MENU_ATTACK, MENU_FILES, MENU_FILE_CONTENT, MENU_CONFIRM_DELETE };
MenuState currentMenu = MENU_READ;

unsigned long lastCode = 0;

// RAM Codes
unsigned long savedCodes[20];
int savedCount = 0;
int selectedIndex = 0;
int activeIndex = -1;
int scrollOffset = 0;

unsigned long importedCodes[20];
int importedCount = 0;
int importedSelected = 0;
int importedScroll = 0;

// File Manager
String fileList[20];
int fileCount = 0;
int selectedFileIdx = 0;
int fileScrollOffset = 0;

String openFileName = "";
unsigned long activeFileCodes[20];
int activeFileCodeCount = 0;
int activeFileCodeSelected = 0;
int activeFileCodeScroll = 0;

int confirmSelected = 0; 
int settingsContext = 0; 

const char* settingsOptions[] = {
  "Send (GPIO20)", "Delete", "Back"
};
int settingsCount = 3;
int settingsSelected = 0;

const unsigned long tvPowerCodes[] = {
  0x20DF10EF, 0xE0E040BF, 0xA90, 0x10AF8877, 0x02BD807F, 0x12C, 0xFD00FF
};
const int tvCodeCount = sizeof(tvPowerCodes) / sizeof(tvPowerCodes[0]);

bool isAttacking = false;
int currentAttackIndex = 0;
unsigned long lastSendTime = 0;

// წინასწარი დეკლარაცია
void showMenu();

// ჯოისტიკის მდგომარეობის წაკითხვის ფუნქციები (უფრო მკაცრი ზღვრებით)
bool isJoyUp()    { return analogRead(JOY_Y) < JOY_THRESHOLD_LOW; }
bool isJoyDown()  { return analogRead(JOY_Y) > JOY_THRESHOLD_HIGH; }
bool isJoyLeft()  { return analogRead(JOY_X) < JOY_THRESHOLD_LOW; }
bool isJoyRight() { return analogRead(JOY_X) > JOY_THRESHOLD_HIGH; }
bool isJoyClick() { 
  if (digitalRead(JOY_SW) == LOW) {
    delay(30); // ანტი-დრაბუნის შემოწმება
    return digitalRead(JOY_SW) == LOW;
  }
  return false;
}

// --- ფაილური სისტემა ---

void refreshFileList() {
  fileCount = 0;
  File root = SPIFFS.open("/");
  File file = root.openNextFile();
  while (file && fileCount < 20) {
    String fn = String(file.name());
    if (fn.startsWith("/")) fn = fn.substring(1);
    fileList[fileCount++] = fn;
    file = root.openNextFile();
  }
}

String getNextFileName(String prefix) {
  int id = 1;
  while (SPIFFS.exists("/" + prefix + "_" + String(id) + ".txt")) {
    id++;
  }
  return "/" + prefix + "_" + String(id) + ".txt";
}

void saveArrayToFile(String prefix, unsigned long codes[], int count) {
  if (count == 0) return;
  String fileName = getNextFileName(prefix);
  File file = SPIFFS.open(fileName, FILE_WRITE);
  if (!file) return;
  for (int i = 0; i < count; i++) {
    file.println(codes[i], HEX);
  }
  file.close();
}

void loadCodesFromSelectedFile(String path) {
  activeFileCodeCount = 0;
  File file = SPIFFS.open("/" + path, FILE_READ);
  if (!file) return;
  while (file.available() && activeFileCodeCount < 20) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.length() > 0) {
      activeFileCodes[activeFileCodeCount++] = strtoul(line.c_str(), NULL, 16);
    }
  }
  file.close();
}

void deleteSelectedFile(String path) {
  if (SPIFFS.exists("/" + path)) {
    SPIFFS.remove("/" + path);
  }
  refreshFileList();
  if (selectedFileIdx >= fileCount && fileCount > 0) {
    selectedFileIdx = fileCount - 1;
  }
}

void saveActiveFileCodes() {
  File file = SPIFFS.open("/" + openFileName, FILE_WRITE);
  if (!file) return;
  for (int i = 0; i < activeFileCodeCount; i++) {
    file.println(activeFileCodes[i], HEX);
  }
  file.close();
}

// --- ჩართვის ანიმაცია ---
void showLoadingScreen() {
  for (int percent = 0; percent <= 100; percent += 4) {
    display.clearDisplay();
    
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(20, 5);
    display.println("System Booting...");

    display.drawRect(14, 25, 100, 12, SSD1306_WHITE);
  
    int barWidth = map(percent, 0, 100, 0, 96);
    display.fillRect(16, 27, barWidth, 8, SSD1306_WHITE);

    display.setCursor(50, 45);
    display.print(percent);
    display.println("%");

    display.display();
    delay(100);
  }

  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(22, 12);
  display.println("WELCOME");
  display.setCursor(18, 36);
  display.println("DEMETRE!");
  display.display();
  
  delay(1800);
}

void setup() {
  Serial.begin(115200);

  // BLE-ს ინიციალიზაცია
  BLEDevice::init("ESP32S3_IR");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  BLEService *pService = pServer->createService(SERVICE_UUID);
  pTxCharacteristic = pService->createCharacteristic(
                        CHARACTERISTIC_UUID_TX,
                        BLECharacteristic::PROPERTY_NOTIFY
                      );
  pTxCharacteristic->addDescriptor(new BLE2902());

  BLECharacteristic *pRxCharacteristic = pService->createCharacteristic(
                        CHARACTERISTIC_UUID_RX,
                        BLECharacteristic::PROPERTY_WRITE
                      );
  pRxCharacteristic->setCallbacks(new MyCallbacks());
  pService->start();
  pServer->getAdvertising()->start();

  if(!SPIFFS.begin(true)){
    Serial.println("SPIFFS Mount Failed");
  }

  // I2C პინები OLED ეკრანისთვის (SDA=8, SCL=9)
  Wire.begin(8, 9);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for(;;);
  }
  
  showLoadingScreen();

  if (SPIFFS.exists("/temp_saved.txt")) {
    File f = SPIFFS.open("/temp_saved.txt", FILE_READ);
    unsigned long tempArr[20];
    int tempCnt = 0;
    while(f.available() && tempCnt < 20) {
      String line = f.readStringUntil('\n');
      line.trim();
      if(line.length() > 0) tempArr[tempCnt++] = strtoul(line.c_str(), NULL, 16);
    }
    f.close();
    SPIFFS.remove("/temp_saved.txt");
    if(tempCnt > 0) {
      saveArrayToFile("saved", tempArr, tempCnt);
    }
  }

  IrReceiver.begin(RECV_PIN, ENABLE_LED_FEEDBACK);
  IrSender.begin(SEND_PIN);

  pinMode(JOY_SW, INPUT_PULLUP);

  showMenu();
}

void loop() {
  if (!isAttacking && IrReceiver.decode()) {
    lastCode = IrReceiver.decodedIRData.decodedRawData;
    if (currentMenu == MENU_READ) showMenu();
    IrReceiver.resume();
  }

  if (bleIncomingString.length() > 0) {
    unsigned long btCode = strtoul(bleIncomingString.c_str(), NULL, 16);
    bleIncomingString = "";

    bool exists = false;
    for (int i=0; i<importedCount; i++) {
      if (importedCodes[i] == btCode) { exists = true; break; }
    }
    if (!exists && importedCount < 20) {
      importedCodes[importedCount++] = btCode;
    }
    if (currentMenu == MENU_IMPORTED) showMenu();
  }

  // --- TV ATTACK LOGIC ---
  if (currentMenu == MENU_ATTACK && isAttacking) {
    if (millis() - lastSendTime > 400) {
      IrSender.sendNECRaw(tvPowerCodes[currentAttackIndex]);
      currentAttackIndex = (currentAttackIndex + 1) % tvCodeCount;
      lastSendTime = millis();
      showMenu();
    }
  }

  // --- READ MENU ---
  if (currentMenu == MENU_READ) {
    if (isJoyUp()) {
      currentMenu = MENU_ATTACK;
      isAttacking = false;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyDown()) {
      refreshFileList();
      currentMenu = MENU_FILES;
      selectedFileIdx = 0;
      fileScrollOffset = 0;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyClick() && lastCode != 0) {
      bool exists = false;
      for (int i=0; i<savedCount; i++) {
        if (savedCodes[i] == lastCode) { exists = true; break; }
      }
      if (!exists && savedCount < 20) {
        savedCodes[savedCount++] = lastCode;
        File f = SPIFFS.open("/temp_saved.txt", FILE_WRITE);
        for(int i=0; i<savedCount; i++) f.println(savedCodes[i], HEX);
        f.close();
      }
      showMenu(); delay(BTN_DELAY);
    }
  }

  // --- FILES MENU ---
  if (currentMenu == MENU_FILES) {
    if (isJoyUp()) {
      if (selectedFileIdx > 0) selectedFileIdx--;
      if (selectedFileIdx < fileScrollOffset) fileScrollOffset = selectedFileIdx;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyDown()) {
      if (selectedFileIdx < fileCount - 1) selectedFileIdx++;
      if (selectedFileIdx > fileScrollOffset + 3) fileScrollOffset = selectedFileIdx - 3;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyLeft()) { currentMenu = MENU_READ; showMenu(); delay(BTN_DELAY); }
    
    if (isJoyClick() && fileCount > 0) {
      openFileName = fileList[selectedFileIdx];
      loadCodesFromSelectedFile(openFileName);
      currentMenu = MENU_FILE_CONTENT;
      activeFileCodeSelected = 0;
      activeFileCodeScroll = 0;
      showMenu(); delay(BTN_DELAY);
    }

    if (isJoyRight() && fileCount > 0) {
      currentMenu = MENU_CONFIRM_DELETE;
      confirmSelected = 0;
      showMenu(); delay(BTN_DELAY);
    }
  }

  // --- CONFIRM DELETE MENU ---
  if (currentMenu == MENU_CONFIRM_DELETE) {
    if (isJoyLeft() || isJoyUp()) {
      confirmSelected = 0;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyRight() || isJoyDown()) {
      confirmSelected = 1;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyClick()) {
      if (confirmSelected == 1) {
        deleteSelectedFile(fileList[selectedFileIdx]);
      }
      currentMenu = MENU_FILES;
      showMenu(); delay(BTN_DELAY);
    }
  }

  // --- FILE CONTENT MENU ---
  if (currentMenu == MENU_FILE_CONTENT) {
    if (isJoyUp()) {
      if (activeFileCodeSelected > 0) activeFileCodeSelected--;
      if (activeFileCodeSelected < activeFileCodeScroll) activeFileCodeScroll = activeFileCodeSelected;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyDown()) {
      if (activeFileCodeSelected < activeFileCodeCount - 1) activeFileCodeSelected++;
      if (activeFileCodeSelected > activeFileCodeScroll + 3) activeFileCodeScroll = activeFileCodeSelected - 3;
      showMenu(); delay(BTN_DELAY);
    }
    if (isJoyLeft()) { currentMenu = MENU_FILES; showMenu(); delay(BTN_DELAY); }
    
    if (isJoyClick() && activeFileCodeCount > 0) {
      currentMenu = MENU_SETTINGS;
      settingsContext = 2;
      settingsSelected = 0;
      showMenu(); delay(BTN_DELAY);
    }
  }

  // --- TV ATTACK MENU ---
  if (currentMenu == MENU_ATTACK) {
    if (isJoyClick()) { isAttacking = !isAttacking; showMenu(); delay(BTN_DELAY); }
    if (isJoyDown()) {
      isAttacking = false;
      currentMenu = MENU_READ;
      IrReceiver.start();
      showMenu(); delay(BTN_DELAY);
    }
  }

  // --- TAB NAVIGATION ---
  if (isJoyRight() && currentMenu != MENU_ATTACK && currentMenu != MENU_SETTINGS && currentMenu != MENU_FILES && currentMenu != MENU_FILE_CONTENT && currentMenu != MENU_CONFIRM_DELETE) {
    if (currentMenu == MENU_SAVED) currentMenu = MENU_IMPORTED;
    else if (currentMenu == MENU_IMPORTED) currentMenu = MENU_READ;
    else if (currentMenu == MENU_READ) currentMenu = MENU_SAVED;
    showMenu(); delay(BTN_DELAY);
  }

  if (isJoyLeft() && currentMenu != MENU_FILES && currentMenu != MENU_FILE_CONTENT && currentMenu != MENU_CONFIRM_DELETE) {
    if (currentMenu == MENU_SETTINGS) {
      if (settingsContext == 0) currentMenu = MENU_SAVED;
      else if (settingsContext == 1) currentMenu = MENU_IMPORTED;
      else currentMenu = MENU_FILE_CONTENT;
    } else if (currentMenu == MENU_IMPORTED) currentMenu = MENU_SAVED;
    else if (currentMenu == MENU_SAVED) currentMenu = MENU_READ;
    showMenu(); delay(BTN_DELAY);
  }

  // Saved Codes menu
  if (currentMenu == MENU_SAVED) {
    if (isJoyUp()) { if (selectedIndex > 0) selectedIndex--; if (selectedIndex < scrollOffset) scrollOffset = selectedIndex; showMenu(); delay(BTN_DELAY); }
    if (isJoyDown()) { if (selectedIndex < savedCount-1) selectedIndex++; if (selectedIndex > scrollOffset+4) scrollOffset = selectedIndex-4; showMenu(); delay(BTN_DELAY); }
    if (isJoyClick() && savedCount > 0) { 
      activeIndex = selectedIndex; 
      settingsContext = 0;
      currentMenu = MENU_SETTINGS; 
      settingsSelected = 0; 
      showMenu(); delay(BTN_DELAY); 
    }
  }

  // Imported Codes menu
  if (currentMenu == MENU_IMPORTED) {
    if (isJoyUp()) { if (importedSelected > 0) importedSelected--; if (importedSelected < importedScroll) importedScroll = importedSelected; showMenu(); delay(BTN_DELAY); }
    if (isJoyDown()) { if (importedSelected < importedCount-1) importedSelected++; if (importedSelected > importedScroll+4) importedScroll = importedSelected-4; showMenu(); delay(BTN_DELAY); }
    if (isJoyClick() && importedCount > 0) { 
      saveArrayToFile("imported", importedCodes, importedCount);
      settingsContext = 1;
      currentMenu = MENU_SETTINGS; 
      settingsSelected = 0; 
      activeIndex = -1; 
      showMenu(); delay(BTN_DELAY); 
    }
  }

  // Settings menu
  if (currentMenu == MENU_SETTINGS) {
    if (isJoyUp()) { if (settingsSelected > 0) settingsSelected--; showMenu(); delay(BTN_DELAY); }
    if (isJoyDown()) { if (settingsSelected < settingsCount-1) settingsSelected++; showMenu(); delay(BTN_DELAY); }
    if (isJoyClick()) {
      if (settingsSelected == 0) { // Send
        unsigned long codeToSend = 0;
        if (settingsContext == 0) codeToSend = savedCodes[activeIndex];
        else if (settingsContext == 1) codeToSend = importedCodes[importedSelected];
        else codeToSend = activeFileCodes[activeFileCodeSelected];

        IrSender.sendNECRaw(codeToSend);
        delay(100);
        IrReceiver.start();
      } 
      else if (settingsSelected == 1) { // Delete
        if (settingsContext == 0) {
          for (int i=activeIndex; i<savedCount-1; i++) savedCodes[i] = savedCodes[i+1];
          savedCount--; 
          if (activeIndex >= savedCount) activeIndex = savedCount-1; 
          currentMenu = MENU_SAVED;
        } else if (settingsContext == 1) {
          for (int i=importedSelected; i<importedCount-1; i++) importedCodes[i] = importedCodes[i+1];
          importedCount--; 
          if (importedSelected >= importedCount) importedSelected = importedCount-1; 
          currentMenu = MENU_IMPORTED;
        } else {
          for (int i=activeFileCodeSelected; i<activeFileCodeCount-1; i++) {
            activeFileCodes[i] = activeFileCodes[i+1];
          }
          activeFileCodeCount--;
          if (activeFileCodeSelected >= activeFileCodeCount && activeFileCodeCount > 0) {
            activeFileCodeSelected = activeFileCodeCount - 1;
          }
          saveActiveFileCodes();
          if (activeFileCodeCount == 0) {
            deleteSelectedFile(openFileName);
            currentMenu = MENU_FILES;
          } else {
            currentMenu = MENU_FILE_CONTENT;
          }
        }
      } 
      else if (settingsSelected == 2) { // Back
        if (settingsContext == 0) currentMenu = MENU_SAVED;
        else if (settingsContext == 1) currentMenu = MENU_IMPORTED;
        else currentMenu = MENU_FILE_CONTENT;
      }
      showMenu(); delay(BTN_DELAY);
    }
  }
}

void showMenu() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Read Code menu
  if (currentMenu == MENU_READ) {
    display.setTextSize(1);
    display.setCursor(0,0);
    display.println("Menu: Read Code");
    display.setTextSize(2);
    display.setCursor(0,20);
    if (lastCode != 0) {
      display.println(lastCode, HEX);
    } else {
      display.println("No Code");
    }
    display.setTextSize(1);
    display.setCursor(0,50);
    display.println("OK=Click  RIGHT=Saved");
  }

  // Files menu
  if (currentMenu == MENU_FILES) {
    display.setTextSize(1);
    display.setCursor(0,0);
    display.println("Menu: File Manager");

    if (fileCount == 0) {
      display.setCursor(0,25);
      display.println("No Files Found");
    } else {
      int maxRows = 4;
      for (int i = 0; i < maxRows && (fileScrollOffset + i) < fileCount; i++) {
        int idx = fileScrollOffset + i;
        display.setCursor(0, 12 + i * 10);
        if (idx == selectedFileIdx) display.print(">");
        else display.print(" ");
        display.println(fileList[idx]);
      }
    }

    display.setCursor(0,55);
    display.println("OK:Open  RIGHT:Del  L:Bck");
  }

  // Delete Confirmation Menu
  if (currentMenu == MENU_CONFIRM_DELETE) {
    display.drawRect(4, 4, 120, 56, SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(12, 10);
    display.println("Delete file?");
    display.setCursor(12, 24);
    display.println("Are you sure?");

    display.setCursor(22, 42);
    if (confirmSelected == 0) {
      display.print(">[ NO ]   YES ");
    } else {
      display.print("  NO    >[ YES ]");
    }
  }

  // File Content menu
  if (currentMenu == MENU_FILE_CONTENT) {
    display.setTextSize(1);
    display.setCursor(0,0);
    display.print("File: ");
    display.println(openFileName);

    int maxRows = 4;
    for (int i = 0; i < maxRows && (activeFileCodeScroll + i) < activeFileCodeCount; i++) {
      int idx = activeFileCodeScroll + i;
      display.setCursor(0, 12 + i * 10);
      if (idx == activeFileCodeSelected) display.print(">");
      else display.print(" ");
      display.print(idx + 1);
      display.print(": ");
      display.println(activeFileCodes[idx], HEX);
    }

    display.setCursor(0, 55);
    display.println("OK:Select LEFT:Back");
  }

  // TV Attack menu
  if (currentMenu == MENU_ATTACK) {
    display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(20, 5);
    display.println("== TV ATTACK ==");
    
    display.setCursor(10, 22);
    display.print("Status: ");
    if (isAttacking) {
      display.fillRect(55, 20, 60, 13, SSD1306_WHITE);
      display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
      display.println(" SENDING ");
      display.setTextColor(SSD1306_WHITE);
    } else {
      display.println(" PAUSED ");
    }

    display.setCursor(10, 38);
    display.print("Sending: 0x");
    display.print(tvPowerCodes[currentAttackIndex], HEX);

    display.setCursor(5, 52);
    display.println("OK:Start/Stop ");
  }

  // Saved Codes menu
  if (currentMenu == MENU_SAVED) {
    display.setTextSize(1);
    display.setCursor(0,0);
    display.println("Menu: Saved Codes");

    int maxRows = 5;
    for (int i=0; i<maxRows && (scrollOffset+i)<savedCount; i++) {
      int idx = scrollOffset+i;
      display.setCursor(0,12+i*10);
      if (idx == selectedIndex) display.print(">");
      else display.print(" ");
      display.print(idx+1);
      display.print(": ");
      display.print(savedCodes[idx], HEX);
      if (idx == activeIndex) display.print(" *");
    }
  }

  // Imported Codes menu
  if (currentMenu == MENU_IMPORTED) {
    display.setTextSize(1);
    display.setCursor(0,0);
    display.println("Menu: Imported Codes");

    int maxRows = 5;
    for (int i=0; i<maxRows && (importedScroll+i)<importedCount; i++) {
      int idx = importedScroll+i;
      display.setCursor(0,12+i*10);
      if (idx == importedSelected) display.print(">");
      else display.print(" ");
      display.print(idx+1);
      display.print(": ");
      display.println(importedCodes[idx], HEX);
    }
  }

  // Settings menu
  if (currentMenu == MENU_SETTINGS) {
    display.setTextSize(1);
    display.setCursor(0,0);
    display.println("Menu: Code Settings");
    display.setCursor(0,15);
    if (settingsContext == 0) {
      display.print("Saved: ");
      display.println(savedCodes[activeIndex], HEX);
    } else if (settingsContext == 1) {
      display.print("Imported: ");
      display.println(importedCodes[importedSelected], HEX);
    } else {
      display.print("File Code: ");
      display.println(activeFileCodes[activeFileCodeSelected], HEX);
    }

    for (int i=0; i<settingsCount; i++) {
      display.setCursor(0,30+i*10);
      if (i == settingsSelected) display.print(">");
      else display.print(" ");
      display.println(settingsOptions[i]);
    }
  }

  display.display();
}