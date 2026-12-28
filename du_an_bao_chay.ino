

#define BLYNK_TEMPLATE_ID "TMPL6H50JinNE"
#define BLYNK_TEMPLATE_NAME "FIRE ALARM SYSTEM XD01"
#define BLYNK_AUTH_TOKEN "pbIOhdfQlgHUmnqcJrYYmMIaUNztw1ls"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <U8g2lib.h>
#include "DHT.h"

// ================= WIFI =================

char ssid[] = "YOUR_WIFI_NAME";
char pass[] = "YOUR_WIFI_PASSWORD";

// ================= PIN =================

#define DHTPIN 4
#define DHTTYPE DHT11

#define MQ2_PIN 34      // Chan DO cua MQ-2
#define FLAME_PIN 27

#define LED_PIN 26
#define BUZZER_PIN 25

#define SDA_PIN 21
#define SCL_PIN 22

// ================= SENSOR =================

DHT dht(DHTPIN, DHTTYPE);

LiquidCrystal_I2C lcd(0x27, 16, 2);

// OLED 1.3 inch, chip SH1106
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, SCL_PIN, SDA_PIN);

BlynkTimer timer;

const float TEMP_THRESHOLD = 45.0;

// Module MQ-2 va Flame thuong active LOW.
// Kiem tra lai module cua ban.
const int MQ_ACTIVE = LOW;
const int FLAME_ACTIVE = LOW;

// ================= DATA =================

float temperature = 0;
float humidity = 0;

bool gasDetected = false;
bool fireDetected = false;

bool dhtOK = false;

int alarmLevel = 0;
int previousLevel = -1;

bool pendingNotification = false;

// ================= READ SENSOR =================

void readSensors() {

  float t = dht.readTemperature();
  float h = dht.readHumidity();

  dhtOK = !isnan(t) && !isnan(h);

  if (dhtOK) {
    temperature = t;
    humidity = h;
  }

  gasDetected = digitalRead(MQ2_PIN) == MQ_ACTIVE;

  fireDetected = digitalRead(FLAME_PIN) == FLAME_ACTIVE;

  bool highTemp = dhtOK &&
                  temperature >= TEMP_THRESHOLD;

  // ================= ALARM LEVEL =================

  if (fireDetected) {
    alarmLevel = 3;
  }
  else if (highTemp && gasDetected) {
    alarmLevel = 2;
  }
  else if (highTemp || gasDetected) {
    alarmLevel = 1;
  }
  else {
    alarmLevel = 0;
  }

  // Chi tao thong bao khi muc canh bao thay doi

  if (alarmLevel != previousLevel) {

    Serial.print("Alarm level: ");
    Serial.println(alarmLevel);

    if (alarmLevel > 0) {
      pendingNotification = true;
    }

    previousLevel = alarmLevel;
  }

  // ================= SERIAL =================

  Serial.print("Temperature: ");
  if (dhtOK) Serial.print(temperature);
  else Serial.print("ERROR");

  Serial.print(" | Humidity: ");
  if (dhtOK) Serial.print(humidity);
  else Serial.print("ERROR");

  Serial.print(" | Gas: ");
  Serial.print(gasDetected ? "CO" : "KHONG");

  Serial.print(" | Flame: ");
  Serial.print(fireDetected ? "CO" : "KHONG");

  Serial.print(" | Level: ");
  Serial.println(alarmLevel);
}

// ================= LCD =================

void updateLCD() {

  lcd.setCursor(0, 0);

  if (dhtOK) {
    lcd.print("T:");
    lcd.print(temperature, 1);
    lcd.print("C H:");
    lcd.print(humidity, 0);
    lcd.print("%   ");
  }
  else {
    lcd.print("DHT SENSOR ERROR");
  }

  lcd.setCursor(0, 1);

  switch (alarmLevel) {

    case 0:
      lcd.print("ON DINH         ");
      break;

    case 1:
      lcd.print("CANH BAO SOM    ");
      break;

    case 2:
      lcd.print("NGUY CO CHAY    ");
      break;

    case 3:
      lcd.print("CANH BAO CHAY!  ");
      break;
  }
}

// ================= OLED =================

void updateOLED() {

  // Dong 1: giong LCD
  char line1[24];

  if (dhtOK) {
    snprintf(line1, sizeof(line1), "T:%.1fC H:%.0f%%",
             temperature, humidity);
  }
  else {
    snprintf(line1, sizeof(line1), "DHT SENSOR ERROR");
  }

  // Dong 2: giong LCD
  const char* line2 = "ON DINH";

  switch (alarmLevel) {
    case 1: line2 = "CANH BAO SOM";   break;
    case 2: line2 = "NGUY CO CHAY";   break;
    case 3: line2 = "CANH BAO CHAY!"; break;
  }

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x13_tf);
  u8g2.drawStr(0, 24, line1);
  u8g2.drawStr(0, 48, line2);
  u8g2.sendBuffer();

  // Tra toc do I2C ve 100kHz cho LCD
  Wire.setClock(100000);
}

// ================= LOCAL ALARM =================

void updateAlarm() {

  unsigned long now = millis();

  if (alarmLevel == 0) {

    digitalWrite(LED_PIN, LOW);
    noTone(BUZZER_PIN);

  }

  else if (alarmLevel == 1) {

    bool blink = (now / 700) % 2;

    digitalWrite(LED_PIN, blink);
    noTone(BUZZER_PIN);

  }

  else {

    unsigned long period =
      (alarmLevel == 3) ? 300 : 600;

    bool alarmOn = (now % period) < (period / 2);

    digitalWrite(LED_PIN, alarmOn);

    if (alarmOn) {

      tone(BUZZER_PIN,
           alarmLevel == 3 ? 2000 : 1200);

    }
    else {
      noTone(BUZZER_PIN);
    }
  }
}

// ================= BLYNK DATA =================

void sendData() {

  if (!Blynk.connected()) return;

  if (dhtOK) {
    Blynk.virtualWrite(V0, temperature);
    Blynk.virtualWrite(V1, humidity);
  }

  Blynk.virtualWrite(V2, gasDetected ? 1 : 0);

  Blynk.virtualWrite(V3, fireDetected ? 1 : 0);

  Blynk.virtualWrite(V4, alarmLevel);
}

// ================= NOTIFICATION =================

void sendNotification() {

  if (!Blynk.connected()) return;

  if (!pendingNotification) return;

  if (alarmLevel == 3) {

    Blynk.logEvent(
      "fire_alert",
      "SMART FIRE: Phat hien nguon lua!"
    );

  }

  else {

    Blynk.logEvent(
      "warning_alert",
      "SMART FIRE: Phat hien dau hieu bat thuong!"
    );

  }

  pendingNotification = false;
}

// ================= WIFI / BLYNK =================

void reconnectBlynk() {

  if (WiFi.status() != WL_CONNECTED) {

    WiFi.reconnect();
    return;

  }

  if (!Blynk.connected()) {

    Blynk.connect(500);

  }
}

// ================= SETUP =================

void setup() {

  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(MQ2_PIN, INPUT);
  pinMode(FLAME_PIN, INPUT);

  dht.begin();

  Wire.begin(SDA_PIN, SCL_PIN);

  u8g2.begin();
  Wire.setClock(100000);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("SMART FIRE 2.0");

  lcd.setCursor(0, 1);
  lcd.print("KHOI DONG...");

  delay(2000);

  // Khoi dong Wi-Fi

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);

  Blynk.config(BLYNK_AUTH_TOKEN);

  // Doc cam bien

  readSensors();
  updateLCD();
  updateOLED();

  // Timer

  timer.setInterval(2000L, readSensors);
  timer.setInterval(1000L, updateLCD);
  timer.setInterval(1000L, updateOLED);
  timer.setInterval(2000L, sendData);
  timer.setInterval(500L, sendNotification);
  timer.setInterval(10000L, reconnectBlynk);

}

// ================= LOOP =================

void loop() {

  if (Blynk.connected()) {
    Blynk.run();
  }

  timer.run();

  // Canh bao tai cho luon duoc xu ly
  // khong phu thuoc Wi-Fi

  updateAlarm();

}