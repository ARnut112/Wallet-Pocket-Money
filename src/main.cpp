#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_BMP280.h>
#include <math.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "esp_sleep.h"

// ----------------------------------------------------
// WiFi & Cloud Configurations
// ----------------------------------------------------
const char* WIFI_SSID = "Kai 2.4G";     
const char* WIFI_PASS = ""; 
const char* GOOGLE_SCRIPT_URL = "https://script.google.com/macros/s/AKfycbwumq5gy2-m6lpD487f5viA55Dw7ub_ihm59phBvDPMMCqg6YbBr03kcvYY7D0zChqd0Q/exec";

const char* QUEUE_FILE = "/tx_queue.json";

// ----------------------------------------------------
// Setup LittleFS
// ----------------------------------------------------
void setupStorage() {
    if (!LittleFS.begin(true)) {
        Serial.println("LittleFS Mount Failed");
        return;
    }
    Serial.println("LittleFS Mounted Successfully");
}

// ----------------------------------------------------
// Save Transaction to Local Queue (Offline)
// ----------------------------------------------------
void saveTransactionOffline(String type, float amount) {
    DynamicJsonDocument doc(2048);
    JsonArray array;

    if (LittleFS.exists(QUEUE_FILE)) {
        File file = LittleFS.open(QUEUE_FILE, "r");
        deserializeJson(doc, file);
        file.close();
        array = doc.as<JsonArray>();
    } else {
        array = doc.to<JsonArray>();
    }

    JsonObject obj = array.createNestedObject();
    obj["type"] = type;     // "INCOME" หรือ "EXPENSE"
    obj["amount"] = amount;

    File file = LittleFS.open(QUEUE_FILE, "w");
    serializeJson(doc, file);
    file.close();
    
    Serial.println("Transaction saved to local queue.");
}

// Frame 1: แมวลืมตา
const unsigned char epd_bitmap_cat_frame1[] PROGMEM = {
  0x00, 0x00, 0x00, 0x00, 0x03, 0x80, 0x01, 0xc0, 0x07, 0xc0, 0x03, 0xe0, 0x0f, 0xe0, 0x07, 0xf0,
  0x1f, 0xf0, 0x0f, 0xf8, 0x1f, 0xff, 0xff, 0xf8, 0x3f, 0xff, 0xff, 0xfc, 0x3f, 0xff, 0xff, 0xfc,
  0x7f, 0xff, 0xff, 0xfe, 0x7f, 0xff, 0xff, 0xfe, 0x7c, 0x3f, 0xfc, 0x3e, 0x78, 0x1f, 0xf8, 0x1e,
  0x78, 0x1f, 0xf8, 0x1e, 0x7c, 0x3f, 0xfc, 0x3e, 0x7f, 0xff, 0xff, 0xfe, 0x7f, 0xff, 0xff, 0xfe,
  0x7f, 0xef, 0xf7, 0xfe, 0x3f, 0xc7, 0xe3, 0xfc, 0x3f, 0x03, 0xc0, 0xfc, 0x1f, 0x00, 0x00, 0xf8,
  0x0f, 0xe0, 0x07, 0xf0, 0x07, 0xf8, 0x1f, 0xe0, 0x03, 0xff, 0xff, 0xc0, 0x01, 0xff, 0xff, 0x80,
  0x00, 0x7f, 0xfe, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x07, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x00
};

// Frame 2: แมวกระพริบตา (^-^)
const unsigned char epd_bitmap_cat_frame2[] PROGMEM = {
  0x00, 0x00, 0x00, 0x00, 0x03, 0x80, 0x01, 0xc0, 0x07, 0xc0, 0x03, 0xe0, 0x0f, 0xe0, 0x07, 0xf0,
  0x1f, 0xf0, 0x0f, 0xf8, 0x1f, 0xff, 0xff, 0xf8, 0x3f, 0xff, 0xff, 0xfc, 0x3f, 0xff, 0xff, 0xfc,
  0x7f, 0xff, 0xff, 0xfe, 0x7f, 0xff, 0xff, 0xfe, 0x70, 0x0f, 0xf0, 0x0e, 0x78, 0x1f, 0xf8, 0x1e,
  0x7c, 0x3e, 0x7c, 0x3e, 0x7e, 0x3c, 0x3e, 0x7e, 0x7f, 0xff, 0xff, 0xfe, 0x7f, 0xff, 0xff, 0xfe,
  0x7f, 0xef, 0xf7, 0xfe, 0x3f, 0xc7, 0xe3, 0xfc, 0x3f, 0x03, 0xc0, 0xfc, 0x1f, 0x00, 0x00, 0xf8,
  0x0f, 0xe0, 0x07, 0xf0, 0x07, 0xf8, 0x1f, 0xe0, 0x03, 0xff, 0xff, 0xc0, 0x01, 0xff, 0xff, 0x80,
  0x00, 0x7f, 0xfe, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x07, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x00
};

const uint8_t PROGMEM qr_promptpay_bitmap[] = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
  0x03, 0xff, 0x1e, 0x00, 0x3c, 0x21, 0xff, 0x81, 0x07, 0xff, 0xbe, 0x30, 0x3e, 0x31, 0xff, 0xc1,
  0x06, 0x01, 0x8f, 0xb8, 0x3e, 0x09, 0x00, 0xc1, 0x06, 0x01, 0x8f, 0xb8, 0x3e, 0x09, 0x00, 0xc1,
  0x06, 0x7d, 0x86, 0x4f, 0xc1, 0xf1, 0x3e, 0xc1, 0x06, 0x7d, 0x86, 0xcf, 0xc1, 0xf1, 0x3e, 0xc1,
  0x06, 0x7d, 0xb7, 0x87, 0xc8, 0xf1, 0x3e, 0xc1, 0x06, 0x7d, 0xb7, 0xb1, 0xb0, 0x09, 0x3e, 0xc1,
  0x06, 0x7d, 0xb7, 0xb1, 0xb0, 0x09, 0x3e, 0xc1, 0x06, 0x01, 0xb6, 0x06, 0x39, 0xf9, 0x00, 0xc1,
  0x06, 0x01, 0xb6, 0x06, 0x39, 0xf9, 0x00, 0xc1, 0x07, 0xff, 0xb6, 0x49, 0xb6, 0xc9, 0xff, 0xc1,
  0x00, 0x00, 0x30, 0x78, 0x0f, 0xf8, 0x00, 0x01, 0x00, 0x00, 0x30, 0x78, 0x0f, 0xf8, 0x00, 0x01,
  0x02, 0x09, 0xf1, 0x8e, 0x3f, 0xdf, 0xf8, 0xc1, 0x06, 0x0d, 0xf1, 0x8e, 0x3f, 0xcf, 0xf8, 0xc1,
  0x00, 0x3c, 0x39, 0xc8, 0x7f, 0xcf, 0x06, 0xc1, 0x00, 0x3c, 0x39, 0xc8, 0x7f, 0xcf, 0x06, 0xc1,
  0x01, 0xbf, 0xf6, 0x7f, 0xb6, 0xf0, 0xd8, 0xc1, 0x01, 0xb0, 0x31, 0xb7, 0x87, 0xf0, 0xf8, 0xc1,
  0x01, 0xb0, 0x31, 0xb7, 0x87, 0xf0, 0xf8, 0xc1, 0x00, 0x43, 0xfe, 0x71, 0x88, 0xc6, 0x26, 0x01,
  0x00, 0x43, 0xfe, 0x71, 0x08, 0xc6, 0x26, 0x01, 0x07, 0xf0, 0x07, 0x88, 0x3e, 0xf7, 0xc1, 0xc1,
  0x03, 0xf0, 0x03, 0x80, 0x3e, 0xf7, 0xc1, 0xc1, 0x00, 0x31, 0xc1, 0x8d, 0x81, 0xf6, 0xe0, 0x01,
  0x01, 0xc0, 0x72, 0x1d, 0xc6, 0xf6, 0x20, 0x01, 0x01, 0xc0, 0x76, 0x18, 0xc6, 0x76, 0x20, 0x01,
  0x07, 0xf1, 0xf1, 0x80, 0x16, 0x38, 0x1f, 0xc1, 0x07, 0xf1, 0xf1, 0x98, 0x16, 0x38, 0x1f, 0xc1,
  0x06, 0x3e, 0x00, 0x58, 0x88, 0x0f, 0x1f, 0x01, 0x00, 0x41, 0x89, 0xdd, 0xc9, 0x36, 0xf8, 0x01,
  0x00, 0x41, 0x89, 0xe0, 0x01, 0x36, 0xf8, 0x01, 0x01, 0xbc, 0x41, 0x8f, 0xf1, 0xf7, 0xd8, 0x01,
  0x01, 0xbc, 0x41, 0x8f, 0xf1, 0xf7, 0xc8, 0x01, 0x06, 0x0f, 0x89, 0xc0, 0x3e, 0xff, 0x07, 0x01,
  0x06, 0x0f, 0x89, 0xc0, 0x3e, 0x7f, 0x87, 0x01, 0x07, 0xfc, 0x38, 0x09, 0x88, 0x01, 0xe7, 0xc1,
  0x00, 0x0f, 0xb1, 0xf9, 0xcf, 0xf0, 0xfe, 0x01, 0x00, 0x0f, 0xb1, 0xf9, 0xcf, 0xf0, 0xfe, 0x01,
  0x00, 0x72, 0x46, 0x30, 0x41, 0xfe, 0xf8, 0xc1, 0x00, 0x76, 0x42, 0x30, 0x41, 0xfe, 0xf8, 0xc1,
  0x07, 0xff, 0x81, 0xbe, 0x0e, 0x0f, 0xe0, 0xc1, 0x00, 0x00, 0x21, 0xbd, 0xce, 0x0c, 0x26, 0x01,
  0x00, 0x00, 0x31, 0xb9, 0xce, 0x08, 0x26, 0x01, 0x07, 0xff, 0xbe, 0x31, 0xb1, 0x39, 0x39, 0x01,
  0x07, 0xff, 0xbe, 0x31, 0xb1, 0xb9, 0x39, 0x01, 0x06, 0x01, 0x87, 0xbf, 0x81, 0xc8, 0x20, 0xc1,
  0x06, 0x79, 0x9f, 0xbf, 0x8f, 0xcf, 0xe4, 0xc1, 0x06, 0x7d, 0xbf, 0xb9, 0x8e, 0xcf, 0xe6, 0xc1,
  0x06, 0x7d, 0x81, 0xc0, 0x76, 0x0e, 0x19, 0x01, 0x06, 0x7d, 0x81, 0xc0, 0x76, 0x0e, 0x19, 0x01,
  0x06, 0x7d, 0x8f, 0xf6, 0x71, 0xc8, 0xf8, 0x01, 0x06, 0x79, 0x8f, 0xf6, 0x71, 0xc8, 0xf8, 0x01,
  0x06, 0x01, 0x88, 0x7f, 0xc1, 0xf0, 0xf8, 0xc1, 0x07, 0xff, 0xb6, 0x38, 0x3e, 0x31, 0x07, 0xc1,
  0x07, 0xff, 0xb6, 0x38, 0x3e, 0x31, 0x07, 0xc1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01
};

// Hoisted type definitions
struct Button {
  uint8_t pin; bool lastReading; bool stableState;
  uint32_t changedAt; uint32_t pressedAt; bool longSent;
  Button(uint8_t p) : pin(p), lastReading(HIGH), stableState(HIGH), changedAt(0), pressedAt(0), longSent(false) {}
};

enum Event { EVENT_NONE, EVENT_SHORT, EVENT_LONG };
enum Screen { HOME, MENU, KEYPAD, WEATHER, SETTINGS, QR_PAY, SYNCING };
enum EntryMode { ENTRY_EXPENSE, ENTRY_INCOME, ENTRY_BUDGET };
enum SettingType { SETTING_BRIGHTNESS, SETTING_SOUND, SETTING_WEATHER, SETTING_WIFI };

// Forward declarations
void beep(uint16_t f, uint16_t d);
void saveMoney();
void saveSettings();
String money(uint32_t cents);
String signedMoney(int32_t cents);
void wakeScreen();
void enterDeepSleep();
Event pollButton(Button &b);
void checkBudgetWarnings();
void readEnvironment();
void header(const char *title);
void footer(const char *text);
void drawProgressBar(uint8_t y, uint8_t percent);
void drawHome();
void drawMenu();
void drawKeypad();
void drawWeather();
void drawSettings();
void drawQRPay();
void redraw();
void openKeypad(EntryMode mode);
void applyEntry();
void handleKeypad(Event a, Event b);
void handleSettings(Event a, Event b);
void handleHome(Event a, Event b);
void handleEvents(Event a, Event b);
void executeSyncProcess();

constexpr uint8_t SDA_PIN = 20;
constexpr uint8_t SCL_PIN = 10;
constexpr uint8_t BUTTON_A_PIN = 4;
constexpr uint8_t BUTTON_B_PIN = 3;
constexpr uint8_t BUZZER_PIN = 5;
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr uint32_t SLEEP_TIMEOUT_MS = 60000; // สั่งเข้า Deep Sleep เมื่อไม่ใช้งานเกิน 60 วินาที
constexpr uint32_t LONG_PRESS_MS = 750;
constexpr uint32_t DEBOUNCE_MS = 35;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
Adafruit_BMP280 bmp(&Wire);
Preferences preferences;
Button buttonA(BUTTON_A_PIN), buttonB(BUTTON_B_PIN);

Screen screen = HOME;
EntryMode entryMode = ENTRY_EXPENSE;
uint8_t menuIndex = 0, keypadIndex = 0, settingIndex = 0, brightness = 1;
bool soundEnabled = true, weatherEnabled = true, wifiEnabled = true, screenOn = true, bmpFound = false, dirty = true;
uint32_t lastActivity = 0, lastSensorRead = 0;
uint32_t budgetCents = 5000, incomeCents = 0, expenseCents = 0;
bool warned80 = false, warned100 = false;
float temperatureC = NAN, pressureHpa = NAN, referencePressureHpa = NAN, previousPressureHpa = NAN, relativeAltitudeM = NAN;
String weatherStatus = "Sensor off", entryDigits;

const char *menuLabels[] = {"Add expense", "Add income", "Set daily budget", "Daily reset", "Sync Data", "QR PromptPay", "Weather details", "Settings"};
constexpr uint8_t MENU_COUNT = sizeof(menuLabels) / sizeof(menuLabels[0]);
const char *settingLabels[] = {"Brightness", "Sound", "Weather", "WiFi"};
constexpr uint8_t SETTING_COUNT = sizeof(settingLabels) / sizeof(settingLabels[0]);
const char keypadChars[] = "123 456 7890";
constexpr uint8_t KEYPAD_COUNT = 12;

void beep(uint16_t f, uint16_t d) { if (soundEnabled) tone(BUZZER_PIN, f, d); }
void saveMoney() { preferences.putUInt("budget", budgetCents); preferences.putUInt("income", incomeCents); preferences.putUInt("expense", expenseCents); preferences.putBool("warn80", warned80); preferences.putBool("warn100", warned100); }
void saveSettings() { preferences.putUInt("brightness", brightness); preferences.putBool("sound", soundEnabled); preferences.putBool("weather", weatherEnabled); preferences.putBool("wifi", wifiEnabled); }

String money(uint32_t cents) {
  char text[16];
  snprintf(text, sizeof(text), "B.%lu", cents / 100UL);
  return String(text);
}
String signedMoney(int32_t cents) { return cents < 0 ? "-" + money((uint32_t)-cents) : money((uint32_t)cents); }

void wakeScreen() { 
  lastActivity = millis(); 
  if (!screenOn) { 
    display.ssd1306_command(SSD1306_DISPLAYON); 
    screenOn = true; 
  } 
  dirty = true; 
}

void showCatWakeupAnim() {
  // เปิดโหมดแสดงผลหน้าจอ (ในกรณีที่เพิ่งตื่นจาก Deep Sleep)
  display.ssd1306_command(SSD1306_DISPLAYON);

  // คำนวณพิกัดกึ่งกลางจอ 128x64 (รูปขนาด 32x32)
  int x = (128 - 32) / 2;
  int y = (64 - 32) / 2;

  // วนลูปสลับเฟรม 2 รอบ (รวมเวลาประมาณ 0.8 วินาที ไวพอดีไม่เกะกะ)
  for (int i = 0; i < 2; i++) {
    // แสดง Frame 1 (ลืมตา)
    display.clearDisplay();
    display.drawBitmap(x, y, epd_bitmap_cat_frame1, 32, 32, SSD1306_WHITE);
    display.display();
    delay(200);

    // แสดง Frame 2 (กระพริบตา)
    display.clearDisplay();
    display.drawBitmap(x, y, epd_bitmap_cat_frame2, 32, 32, SSD1306_WHITE);
    display.display();
    delay(200);
  }
}

// ----------------------------------------------------
// Deep Sleep Routine สำหรับ ESP32-C3 Super Mini
// ----------------------------------------------------
void enterDeepSleep() {
  // 1. ดับจอแสดงผล
  display.clearDisplay();
  display.display();
  display.ssd1306_command(SSD1306_DISPLAYOFF);

  // 2. ปิด Wi-Fi ป้องกันกินกระแสค้าง
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_OFF);

  // 3. ตั้งค่า GPIO Pins ให้ปลุกจาก Deep Sleep (ปุ่ม A หรือ ปุ่ม B)
  uint64_t wakeup_pins = (1ULL << BUTTON_A_PIN) | (1ULL << BUTTON_B_PIN);
  esp_deep_sleep_enable_gpio_wakeup(wakeup_pins, ESP_GPIO_WAKEUP_GPIO_LOW);

  Serial.println("Entering Deep Sleep...");
  Serial.flush();

  // 4. เริ่มเข้าสู่ Deep Sleep
  esp_deep_sleep_start();
}

Event pollButton(Button &b) {
  bool reading = digitalRead(b.pin); uint32_t now = millis();
  if (reading != b.lastReading) { b.changedAt = now; b.lastReading = reading; }
  if (now - b.changedAt > DEBOUNCE_MS && reading != b.stableState) {
    b.stableState = reading;
    if (reading == LOW) { b.pressedAt = now; b.longSent = false; }
    else if (!b.longSent) return EVENT_SHORT;
  }
  if (b.stableState == LOW && !b.longSent && now - b.pressedAt >= LONG_PRESS_MS) { b.longSent = true; return EVENT_LONG; }
  return EVENT_NONE;
}

void checkBudgetWarnings() {
  if (budgetCents == 0) return;
  uint32_t p = expenseCents * 100UL / budgetCents;
  if (p >= 100 && !warned100) { warned100 = true; beep(450, 350); delay(380); beep(350, 450); }
  else if (p >= 80 && !warned80) { warned80 = true; beep(700, 220); }
  saveMoney();
}
void readEnvironment() {
  if (!weatherEnabled || !bmpFound || millis() - lastSensorRead < 1000) return;
  lastSensorRead = millis(); temperatureC = bmp.readTemperature(); pressureHpa = bmp.readPressure() / 100.0F;
  if (isnan(referencePressureHpa)) referencePressureHpa = pressureHpa;
  relativeAltitudeM = 44330.0F * (1.0F - powf(pressureHpa / referencePressureHpa, 0.1903F));
  if (!isnan(previousPressureHpa)) {
    float delta = pressureHpa - previousPressureHpa;
    weatherStatus = delta < -0.8F ? "Pressure falling" : (delta > 0.8F ? "Pressure rising" : "Fair and stable");
  }
  previousPressureHpa = pressureHpa; dirty = true;
}

void header(const char *title) {
  display.fillRect(0, 0, 128, 10, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK); display.setTextSize(1); display.setCursor(3, 1); display.print(title);
  display.setCursor(108, 1); display.print("A/B"); display.setTextColor(SSD1306_WHITE);
}
void footer(const char *text) { display.drawFastHLine(0, 54, 128, SSD1306_WHITE); display.setCursor(2, 56); display.print(text); }
void drawProgressBar(uint8_t y, uint8_t percent) {
  display.drawRoundRect(4, y, 120, 9, 3, SSD1306_WHITE);
  uint8_t w = (uint16_t)percent * 116 / 100;
  if (w) display.fillRoundRect(6, y + 2, w, 5, 2, SSD1306_WHITE);
}
void drawHome() {
  int32_t balance = (int32_t)incomeCents - (int32_t)expenseCents;
  int32_t remaining = (int32_t)budgetCents - (int32_t)expenseCents;
  uint8_t used = budgetCents ? min(100UL, expenseCents * 100UL / budgetCents) : 0;
  
  header("POCKET LEDGER");

  display.setTextSize(1); display.setCursor(4, 13); display.print("WALLET");display.setTextSize(2); 
  display.setCursor(4, 23); display.print(signedMoney(balance));display.setTextSize(1); 
  display.setCursor(4, 41); display.print("Daily left "); display.print(signedMoney(remaining));
  display.setCursor(98, 13); if (used < 10) display.print(" ");if (used < 100) display.print(" ");
  display.print(used); display.print('%');
  drawProgressBar(52, used);
}
void drawMenu() {
  header("MENU");
  uint8_t start = menuIndex > 3 ? menuIndex - 3 : 0;
  if (start + 5 > MENU_COUNT) start = MENU_COUNT - 5;
  for (uint8_t row = 0; row < 5 && start + row < MENU_COUNT; row++) {
    uint8_t idx = start + row, y = 13 + row * 8;
    if (idx == menuIndex) { display.fillRoundRect(2, y - 1, 124, 9, 2, SSD1306_WHITE); display.setTextColor(SSD1306_BLACK); }
    display.setCursor(6, y); display.print(idx == menuIndex ? "> " : "  "); display.print(menuLabels[idx]); display.setTextColor(SSD1306_WHITE);
  }
  footer("....Need or want?...");
}
void drawKeypad() {
  const char *title = entryMode == ENTRY_EXPENSE ? "ADD EXPENSE" : (entryMode == ENTRY_INCOME ? "ADD INCOME" : "DAILY BUDGET");
  header(title); 
  
  display.setCursor(2, 14); 
  display.print("Amount: B."); 
  display.print(entryDigits.length() ? entryDigits : "0");

  for (uint8_t i = 0; i < KEYPAD_COUNT; i++) {
    uint8_t col = i % 4, row = i / 4;
    uint8_t x = 3 + col * 31;
    uint8_t y = 30 + row * 12; 

    if (i == keypadIndex) { 
      display.fillRoundRect(x - 2, y - 1, 27, 10, 2, SSD1306_WHITE); 
      display.setTextColor(SSD1306_BLACK); 
    }

    display.setCursor(x + (i == 7 ? 1 : 7), y);
    if (i == 3) display.print("DEL"); 
    else if (i == 7) display.print(" OK"); 
    else display.print(keypadChars[i]);

    display.setTextColor(SSD1306_WHITE);
  }
}
void drawWeather() {
  header("POCKET WEATHER");
  if (!bmpFound) { display.setCursor(5, 22); display.print("BMP280 not detected"); display.setCursor(5, 37); display.print("Check power and wires"); }
  else { display.setCursor(5, 14); display.print("Temp    "); display.print(temperatureC, 1); display.print("C"); display.setCursor(5, 26); display.print("Pressure  "); display.print(pressureHpa, 1); display.print("hPa"); display.setCursor(5, 38); display.print("Height       "); display.print(relativeAltitudeM, 1); display.print(" m"); display.setCursor(5, 50); display.print(weatherStatus); }
}
void drawSettings() {
  header("SETTINGS"); const char *levels[] = {"LOW", "MED", "HIGH"};
  for (uint8_t i = 0; i < SETTING_COUNT; i++) { uint8_t y = 14 + i * 10;
    if (i == settingIndex) { display.fillRoundRect(2, y - 1, 124, 9, 2, SSD1306_WHITE); display.setTextColor(SSD1306_BLACK); }
    display.setCursor(6, y); display.print(settingLabels[i]); display.setCursor(94, y);
    if (i == SETTING_BRIGHTNESS) display.print(levels[brightness]); 
    else if (i == SETTING_SOUND) display.print(soundEnabled ? "ON" : "OFF"); 
    else if (i == SETTING_WEATHER) display.print(weatherEnabled ? "ON" : "OFF");
    else if (i == SETTING_WIFI) display.print(wifiEnabled ? "ON" : "OFF");
    display.setTextColor(SSD1306_WHITE);
  }
}

void drawQRPay() {
  display.drawBitmap(1, 1, qr_promptpay_bitmap, 63, 63, SSD1306_WHITE);
  display.setCursor(68, 12); display.print("PROMPTPAY");
  display.setCursor(68, 28); display.print("Scan to");
  display.setCursor(68, 38); display.print("Receive");
  display.setCursor(68, 52); display.print("Press A/B");
}

void redraw() { 
  if (!screenOn || !dirty) return; 
  display.clearDisplay(); 
  if (screen == HOME) drawHome(); 
  else if (screen == MENU) drawMenu(); 
  else if (screen == KEYPAD) drawKeypad(); 
  else if (screen == WEATHER) drawWeather(); 
  else if (screen == SETTINGS) drawSettings();
  else if (screen == QR_PAY) drawQRPay();
  display.display(); 
  dirty = false; 
}

void openKeypad(EntryMode mode) { entryMode = mode; entryDigits = ""; keypadIndex = 0; screen = KEYPAD; dirty = true; }

void applyEntry() {
  uint32_t amount = entryDigits.toInt(); if (!amount) { beep(250, 100); return; } amount *= 100UL;
  if (entryMode == ENTRY_EXPENSE) { 
    expenseCents += amount; 
    checkBudgetWarnings(); 
    saveTransactionOffline("EXPENSE", amount / 100.0f);
  }
  else if (entryMode == ENTRY_INCOME) { 
    incomeCents += amount; 
    saveTransactionOffline("INCOME", amount / 100.0f);
  }
  else { budgetCents = amount; warned80 = expenseCents * 100UL >= budgetCents * 80UL; warned100 = expenseCents >= budgetCents; checkBudgetWarnings(); }
  saveMoney(); beep(1200, 80); screen = HOME; dirty = true;
}

// ----------------------------------------------------
// Sync Process Routine 
// ----------------------------------------------------
void executeSyncProcess() {
  screen = SYNCING;

  if (!wifiEnabled) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(4, 20); display.print("WiFi Disabled");
    display.setCursor(4, 35); display.print("Turn ON in Settings");
    display.display();
    beep(400, 300);
    delay(2000);
    screen = MENU;
    dirty = true;
    return;
  }
  
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(4, 10); display.print("SYNC DATA");
  display.setCursor(4, 20); display.print("--------------------");
  display.setCursor(4, 38); display.print("Connecting...");
  display.display();

  WiFi.persistent(false);
  WiFi.disconnect(true, true);
  delay(100);
  
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_11dBm);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  uint32_t startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 10000) {
    delay(200);
  }

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    display.clearDisplay();
    display.setCursor(4, 15); display.print("WiFi Failed");
    display.setCursor(4, 35); display.print("please try again");
    display.display();
    beep(400, 300);
    delay(2500);
    screen = MENU;
    dirty = true;
    return;
  }

  DynamicJsonDocument doc(2048);
  JsonArray array;
  if (LittleFS.exists(QUEUE_FILE)) {
    File file = LittleFS.open(QUEUE_FILE, "r");
    deserializeJson(doc, file);
    file.close();
    array = doc.as<JsonArray>();
  }

  int totalItems = array.size();
  int successCount = 0;

  if (totalItems == 0) {
    display.clearDisplay();
    display.setCursor(4, 10); display.print("SYNC SUCCESS");
    display.setCursor(4, 35); display.print("Uploaded:");
    display.setCursor(4, 47); display.print("0 record");
    display.display();
    delay(1500);

    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    display.clearDisplay();
    display.setCursor(4, 28); display.print("WiFi OFF");
    display.display();
    delay(1000);

    screen = MENU;
    dirty = true;
    return;
  }

  DynamicJsonDocument remainingDoc(2048);
  JsonArray remainingArray = remainingDoc.to<JsonArray>();

  for (int i = 0; i < totalItems; i++) {
    JsonObject item = array[i];
    
    uint8_t percent = ((i + 1) * 100) / totalItems;
    display.clearDisplay();
    display.setCursor(4, 15); display.print("Uploading...");
    drawProgressBar(35, percent);
    display.display();

    String jsonPayload;
    serializeJson(item, jsonPayload);

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.begin(client, GOOGLE_SCRIPT_URL);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.addHeader("Content-Type", "application/json");

    int httpCode = http.POST(jsonPayload);
    String response = http.getString();
    
    Serial.print("HTTP Response code: ");
    Serial.println(httpCode);
    Serial.print("Response payload: ");
    Serial.println(response);

    if (httpCode > 0 || response.length() > 0 || httpCode == HTTP_CODE_OK || httpCode == 302) {
      successCount++;
    } else {
      remainingArray.add(item);
    }
    http.end();
  }

  if (remainingArray.size() > 0) {
    File outFile = LittleFS.open(QUEUE_FILE, "w");
    serializeJson(remainingDoc, outFile);
    outFile.close();
  } else {
    LittleFS.remove(QUEUE_FILE);
  }

  display.clearDisplay();
  if (successCount > 0) {
    display.setCursor(4, 10); display.print("SYNC SUCCESS");
    display.setCursor(4, 35); display.print("Uploaded:");
    display.setCursor(4, 47); display.print(String(successCount) + (successCount > 1 ? " records" : " record"));
    beep(1200, 150);
  } else {
    display.setCursor(4, 25); display.print("Sync Failed");
    beep(400, 300);
  }
  display.display();
  delay(2000);

  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_OFF);
  display.clearDisplay();
  display.setCursor(4, 28); display.print("WiFi OFF");
  display.display();
  delay(1200);

  screen = MENU;
  dirty = true;
}

void handleKeypad(Event a, Event b) {
  if (b == EVENT_LONG) { screen = MENU; dirty = true; return; }
  if (a == EVENT_SHORT) { keypadIndex = (keypadIndex + 1) % KEYPAD_COUNT; beep(1000, 25); dirty = true; }
  if (b == EVENT_SHORT) { char c = keypadChars[keypadIndex]; if (c >= '0' && c <= '9' && entryDigits.length() < 6) { entryDigits += c; beep(1300, 35); dirty = true; } else if (keypadIndex == 3 && entryDigits.length()) { entryDigits.remove(entryDigits.length() - 1); dirty = true; } else if (keypadIndex == 7 && entryDigits.length()) applyEntry(); }
}

void handleSettings(Event a, Event b) {
  if (b == EVENT_LONG) { screen = MENU; dirty = true; return; }
  if (a == EVENT_SHORT) { settingIndex = (settingIndex + 1) % SETTING_COUNT; beep(1000, 30); dirty = true; }
  if (b == EVENT_SHORT) { 
    beep(1300, 45); 
    if (settingIndex == SETTING_BRIGHTNESS) { 
      brightness = (brightness + 1) % 3; 
      const uint8_t c[] = {50, 150, 255}; 
      display.ssd1306_command(0x81); 
      display.ssd1306_command(c[brightness]); 
    } 
    else if (settingIndex == SETTING_SOUND) {
      soundEnabled = !soundEnabled;
    } 
    else if (settingIndex == SETTING_WEATHER) { 
      weatherEnabled = !weatherEnabled; 
      if (!weatherEnabled) { 
        temperatureC = NAN; 
        pressureHpa = NAN; 
        weatherStatus = "Sensor off"; 
      } 
    }
    else if (settingIndex == SETTING_WIFI) {
      wifiEnabled = !wifiEnabled;
    }
    saveSettings(); 
    dirty = true; 
  }
}

void handleHome(Event a, Event b) { if (a == EVENT_SHORT) { screen = MENU; beep(1100,45); dirty = true; } else if (a == EVENT_LONG) { openKeypad(ENTRY_EXPENSE); beep(1100,45); } else if (b == EVENT_SHORT) { screen = WEATHER; beep(1100,45); dirty = true; } else if (b == EVENT_LONG) { openKeypad(ENTRY_INCOME); beep(1100,45); } }

void handleEvents(Event a, Event b) {
  if (a != EVENT_NONE || b != EVENT_NONE) wakeScreen();
  if (screen == KEYPAD) { handleKeypad(a,b); return; } 
  if (screen == SETTINGS) { handleSettings(a,b); return; } 
  if (screen == HOME) { handleHome(a,b); return; }
  if (screen == WEATHER && (a != EVENT_NONE || b != EVENT_NONE)) { screen = HOME; dirty = true; return; }
  if (screen == QR_PAY && (a != EVENT_NONE || b != EVENT_NONE)) { screen = MENU; dirty = true; return; }

  if (screen == MENU) { 
    if (b == EVENT_LONG) { screen = HOME; dirty = true; } 
    else if (a == EVENT_SHORT) { menuIndex = (menuIndex + 1) % MENU_COUNT; beep(1000,30); dirty = true; } 
    else if (b == EVENT_SHORT) { 
      beep(1300,45); 
      if (menuIndex == 0) openKeypad(ENTRY_EXPENSE); 
      else if (menuIndex == 1) openKeypad(ENTRY_INCOME); 
      else if (menuIndex == 2) openKeypad(ENTRY_BUDGET); 
      else if (menuIndex == 3) { incomeCents = expenseCents = 0; warned80 = warned100 = false; saveMoney(); screen = HOME; dirty = true; } 
      else if (menuIndex == 4) { executeSyncProcess(); } 
      else if (menuIndex == 5) { screen = QR_PAY; dirty = true; }
      else if (menuIndex == 6) { screen = WEATHER; dirty = true; } 
      else { screen = SETTINGS; settingIndex = 0; dirty = true; } 
    } 
  }
}

void setup() {
  pinMode(BUTTON_A_PIN, INPUT_PULLUP); 
  pinMode(BUTTON_B_PIN, INPUT_PULLUP); 
  pinMode(BUZZER_PIN, OUTPUT); 
  Serial.begin(115200);
  
  setupStorage();

  preferences.begin("expense", false); 
  budgetCents = preferences.getUInt("budget", 5000); 
  incomeCents = preferences.getUInt("income", 0); 
  expenseCents = preferences.getUInt("expense", 0); 
  warned80 = preferences.getBool("warn80", false); 
  warned100 = preferences.getBool("warn100", false); 
  brightness = preferences.getUInt("brightness", 1); 
  soundEnabled = preferences.getBool("sound", true); 
  weatherEnabled = preferences.getBool("weather", true);
  wifiEnabled = preferences.getBool("wifi", true);

  Wire.begin(SDA_PIN, SCL_PIN); 
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) { while (true) delay(1000); }
  bmpFound = bmp.begin(0x76); if (!bmpFound) bmpFound = bmp.begin(0x77); if (bmpFound) bmp.setSampling(Adafruit_BMP280::MODE_NORMAL, Adafruit_BMP280::SAMPLING_X2, Adafruit_BMP280::SAMPLING_X16, Adafruit_BMP280::FILTER_X16, Adafruit_BMP280::STANDBY_MS_1000);
  const uint8_t c[] = {50,150,255}; display.ssd1306_command(0x81); display.ssd1306_command(c[brightness]); 
  
  lastActivity = millis(); 
  beep(1300,80);
  showCatWakeupAnim();
}

void loop() { 
  Event a = pollButton(buttonA), b = pollButton(buttonB); 
  handleEvents(a,b); 
  readEnvironment(); 

  // ตรวจสอบระยะเวลาไม่ได้กดปุ่ม หากเกิน SLEEP_TIMEOUT_MS ให้ส่งเข้า Deep Sleep ทันที
  if (millis() - lastActivity >= SLEEP_TIMEOUT_MS) { 
    enterDeepSleep();
  } 

  redraw(); 
}