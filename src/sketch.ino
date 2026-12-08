#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <math.h>

#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RESET      -1
#define OLED_ADDRESS    0x3C

#define DHTPIN          4
#define DHTTYPE         DHT22
#define BUZZER_PIN      25
#define LED_PIN         26
#define BUTTON_PIN      27

const char* WIFI_SSID     = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

const char* THINGSPEAK_API_KEY = "IDE_IRD_A_KULCSOT";
const char* THINGSPEAK_URL     = "http://api.thingspeak.com/update";

#define TEMP_ALERT_HIGH   30.0
#define TEMP_ALERT_LOW    10.0
#define HUM_ALERT_HIGH    80.0
#define HUM_ALERT_LOW     20.0
#define HI_ALERT_HIGH     35.0

#define SENSOR_INTERVAL     60000
#define CLOCK_INTERVAL      1000
#define DEBOUNCE_DELAY      250

#define MAX_LOG_ENTRIES 20

struct SensorLog {
  float temp;
  float hum;
  float heatIndex;
  int hour;
  int minute;
  int second;
};

enum ComfortZone {
  COMFORT_OK,
  COMFORT_TOO_HOT,
  COMFORT_TOO_COLD,
  COMFORT_TOO_HUMID,
  COMFORT_TOO_DRY,
  COMFORT_DANGER
};

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHTPIN, DHTTYPE);

float currentTemp = 0.0;
float currentHum = 0.0;
float currentHeatIndex = 0.0;
ComfortZone currentComfort = COMFORT_OK;
bool alertActive = false;
String alertMessage = "";

SensorLog sensorLog[MAX_LOG_ENTRIES];
int logCount = 0;
int logIndex = 0;

float tempMin = 999.0, tempMax = -999.0, tempSum = 0.0;
float humMin = 999.0, humMax = -999.0, humSum = 0.0;
float hiMin = 999.0, hiMax = -999.0, hiSum = 0.0;
int measurementCount = 0;

int clockHour = 14;
int clockMinute = 30;
int clockSecond = 0;
int clockDay = 8;
int clockMonth = 12;
int clockYear = 2026;

int displayMode = 0;
#define NUM_DISPLAY_MODES 5

unsigned long lastButtonPress = 0;
unsigned long lastSensorRead = 0;
unsigned long lastClockUpdate = 0;

int thingSpeakSendCount = 0;
bool wifiConnected = false;
bool firstReading = true;

void connectWiFi() {
  Serial.print("[WiFi] Csatlakozas...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.print(" OK! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    wifiConnected = false;
    Serial.println(" HIBA!");
  }
}

float calculateHeatIndex(float tempC, float humidity) {
  float tempF = tempC * 9.0 / 5.0 + 32.0;
  float hi;

  if (tempF < 80.0) {
    hi = 0.5 * (tempF + 61.0 + ((tempF - 68.0) * 1.2) + (humidity * 0.094));
    return (hi - 32.0) * 5.0 / 9.0;
  }

  hi = -42.379
     + 2.04901523 * tempF
     + 10.14333127 * humidity
     - 0.22475541 * tempF * humidity
     - 0.00683783 * tempF * tempF
     - 0.05481717 * humidity * humidity
     + 0.00122874 * tempF * tempF * humidity
     + 0.00085282 * tempF * humidity * humidity
     - 0.00000199 * tempF * tempF * humidity * humidity;

  if (humidity < 13.0 && tempF >= 80.0 && tempF <= 112.0) {
    hi -= ((13.0 - humidity) / 4.0) * sqrt((17.0 - abs(tempF - 95.0)) / 17.0);
  }
  if (humidity > 85.0 && tempF >= 80.0 && tempF <= 87.0) {
    hi += ((humidity - 85.0) / 10.0) * ((87.0 - tempF) / 5.0);
  }

  return (hi - 32.0) * 5.0 / 9.0;
}

ComfortZone evaluateComfort(float temp, float hum, float heatIdx) {
  if (heatIdx >= HI_ALERT_HIGH) return COMFORT_DANGER;
  if (temp >= TEMP_ALERT_HIGH)  return COMFORT_TOO_HOT;
  if (temp <= TEMP_ALERT_LOW)   return COMFORT_TOO_COLD;
  if (hum >= HUM_ALERT_HIGH)    return COMFORT_TOO_HUMID;
  if (hum <= HUM_ALERT_LOW)     return COMFORT_TOO_DRY;
  return COMFORT_OK;
}

String comfortZoneText(ComfortZone zone) {
  switch (zone) {
    case COMFORT_OK:        return "Kenyelmes";
    case COMFORT_TOO_HOT:   return "Tul meleg!";
    case COMFORT_TOO_COLD:  return "Tul hideg!";
    case COMFORT_TOO_HUMID: return "Tul paras!";
    case COMFORT_TOO_DRY:   return "Tul szaraz!";
    case COMFORT_DANGER:    return "VESZELYES!";
    default:                return "Ismeretlen";
  }
}

void checkAlerts() {
  alertActive = false;
  alertMessage = "";

  if (currentHeatIndex >= HI_ALERT_HIGH) {
    alertActive = true;
    alertMessage = "Magas hoerzet!";
  } else if (currentTemp >= TEMP_ALERT_HIGH) {
    alertActive = true;
    alertMessage = "Magas homers.!";
  } else if (currentTemp <= TEMP_ALERT_LOW) {
    alertActive = true;
    alertMessage = "Alacsony homers.!";
  } else if (currentHum >= HUM_ALERT_HIGH) {
    alertActive = true;
    alertMessage = "Magas paratart.!";
  } else if (currentHum <= HUM_ALERT_LOW) {
    alertActive = true;
    alertMessage = "Alacsony paratart.!";
  }

  if (alertActive) {
    tone(BUZZER_PIN, 1000, 200);
    digitalWrite(LED_PIN, HIGH);
  } else {
    noTone(BUZZER_PIN);
    digitalWrite(LED_PIN, LOW);
  }
}

void readSensor() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    Serial.println("[HIBA] DHT22 olvasasi hiba!");
    return;
  }

  currentTemp = t;
  currentHum = h;
  currentHeatIndex = calculateHeatIndex(t, h);
  currentComfort = evaluateComfort(t, h, currentHeatIndex);

  measurementCount++;
  tempSum += t;
  humSum += h;
  hiSum += currentHeatIndex;

  if (t < tempMin) tempMin = t;
  if (t > tempMax) tempMax = t;
  if (h < humMin) humMin = h;
  if (h > humMax) humMax = h;
  if (currentHeatIndex < hiMin) hiMin = currentHeatIndex;
  if (currentHeatIndex > hiMax) hiMax = currentHeatIndex;

  sensorLog[logIndex].temp = t;
  sensorLog[logIndex].hum = h;
  sensorLog[logIndex].heatIndex = currentHeatIndex;
  sensorLog[logIndex].hour = clockHour;
  sensorLog[logIndex].minute = clockMinute;
  sensorLog[logIndex].second = clockSecond;

  logIndex = (logIndex + 1) % MAX_LOG_ENTRIES;
  if (logCount < MAX_LOG_ENTRIES) logCount++;

  checkAlerts();

  Serial.print("Meres: ");
  Serial.print(t, 1); Serial.print("C ");
  Serial.print(h, 1); Serial.print("% HI:");
  Serial.print(currentHeatIndex, 1); Serial.print("C ");
  Serial.println(comfortZoneText(currentComfort));

  firstReading = false;
}

void sendToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
    if (!wifiConnected) return;
  }

  String url = String(THINGSPEAK_URL);
  url += "?api_key=" + String(THINGSPEAK_API_KEY);
  url += "&field1=" + String(currentTemp, 1);
  url += "&field2=" + String(currentHum, 1);
  url += "&field3=" + String(currentHeatIndex, 1);
  url += "&field4=" + String((int)currentComfort);
  url += "&field5=" + String(alertActive ? 1 : 0);

  HTTPClient http;
  http.begin(url);
  int httpCode = http.GET();

  if (httpCode > 0) {
    thingSpeakSendCount++;
    Serial.print("[ThingSpeak] OK #");
    Serial.println(thingSpeakSendCount);
  } else {
    Serial.print("[ThingSpeak] HIBA: ");
    Serial.println(httpCode);
  }

  http.end();
}

void updateClock() {
  clockSecond++;
  if (clockSecond >= 60) {
    clockSecond = 0;
    clockMinute++;
    if (clockMinute >= 60) {
      clockMinute = 0;
      clockHour++;
      if (clockHour >= 24) {
        clockHour = 0;
        clockDay++;
      }
    }
  }
}

void checkButton() {
  if (digitalRead(BUTTON_PIN) == LOW) {
    unsigned long now = millis();
    if (now - lastButtonPress > DEBOUNCE_DELAY) {
      lastButtonPress = now;
      displayMode = (displayMode + 1) % NUM_DISPLAY_MODES;
    }
  }
}

void displayClock() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  char timeStr[9];
  sprintf(timeStr, "%02d:%02d:%02d", clockHour, clockMinute, clockSecond);
  display.setCursor((SCREEN_WIDTH - 12 * 8) / 2, 4);
  display.print(timeStr);

  display.setTextSize(1);
  char dateStr[12];
  sprintf(dateStr, "%04d.%02d.%02d", clockYear, clockMonth, clockDay);
  display.setCursor((SCREEN_WIDTH - 10 * 6) / 2, 24);
  display.print(dateStr);

  display.drawLine(0, 34, 127, 34, SSD1306_WHITE);

  if (!firstReading) {
    display.setCursor(0, 38);
    display.print("Hom: "); display.print(currentTemp, 1); display.print("C");
    display.setCursor(0, 48);
    display.print("Hoerzet: "); display.print(currentHeatIndex, 1); display.print("C");
    display.setCursor(0, 58);
    display.print(comfortZoneText(currentComfort));
  } else {
    display.setCursor(0, 42);
    display.print("Varakozas...");
  }
  display.display();
}

void displayDetailed() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);  display.println("=== Reszletes adatok ===");
  display.setCursor(0, 14); display.print("Homerseklet: "); display.print(currentTemp, 1); display.println(" C");
  display.setCursor(0, 24); display.print("Paratartalom: "); display.print(currentHum, 1); display.println(" %");
  display.setCursor(0, 34); display.print("Hoerzet idx: "); display.print(currentHeatIndex, 1); display.println(" C");
  display.drawLine(0, 44, 127, 44, SSD1306_WHITE);
  display.setCursor(0, 48); display.print("Allapot: "); display.print(comfortZoneText(currentComfort));
  if (alertActive) {
    display.setCursor(0, 58); display.print("! "); display.print(alertMessage);
  }
  display.display();
}

void displayStats() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0); display.println("=== Statisztikak ===");

  if (measurementCount > 0) {
    display.setCursor(0, 12); display.print("Hom  min/max/atl:");
    display.setCursor(0, 22);
    display.print(tempMin, 1); display.print("/");
    display.print(tempMax, 1); display.print("/");
    display.print(tempSum / measurementCount, 1); display.print("C");

    display.setCursor(0, 34); display.print("Par  min/max/atl:");
    display.setCursor(0, 44);
    display.print(humMin, 1); display.print("/");
    display.print(humMax, 1); display.print("/");
    display.print(humSum / measurementCount, 1); display.print("%");

    display.setCursor(0, 56);
    display.print("Meresek:"); display.print(measurementCount);
    display.print(" DB:"); display.print(thingSpeakSendCount);
  } else {
    display.setCursor(0, 28); display.print("Nincs adat meg...");
  }
  display.display();
}

void displayHeatIndex() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0); display.println("=== Hoerzet Index ===");

  if (measurementCount > 0) {
    display.setTextSize(2);
    display.setCursor(16, 14); display.print(currentHeatIndex, 1); display.print(" C");
    display.setTextSize(1);
    display.drawLine(0, 34, 127, 34, SSD1306_WHITE);

    display.setCursor(0, 38);
    if (currentHeatIndex < 27.0)      display.print("Nincs vesz.");
    else if (currentHeatIndex < 32.0) display.print("Ovatossag!");
    else if (currentHeatIndex < 41.0) display.print("Fokozott ovatossag!");
    else if (currentHeatIndex < 54.0) display.print("Veszelyes!");
    else                               display.print("Extrem veszelyes!");

    display.setCursor(0, 50);
    display.print("HI min:"); display.print(hiMin, 1);
    display.print(" max:"); display.print(hiMax, 1);
    display.setCursor(0, 58);
    display.print("HI atlag: "); display.print(hiSum / measurementCount, 1); display.print(" C");
  } else {
    display.setCursor(0, 28); display.print("Varakozas...");
  }
  display.display();
}

void displayLog() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0); display.println("=== Meresi naplo ===");

  if (logCount == 0) {
    display.setCursor(0, 28); display.print("Nincs bejegyzes...");
  } else {
    display.setCursor(0, 10); display.println("Ido   Hom  Par  HI");
    display.drawLine(0, 18, 127, 18, SSD1306_WHITE);

    int showCount = min(logCount, 5);
    for (int i = 0; i < showCount; i++) {
      int idx = (logIndex - showCount + i + MAX_LOG_ENTRIES) % MAX_LOG_ENTRIES;
      char line[25];
      sprintf(line, "%02d:%02d %4.1f %4.1f %4.1f",
              sensorLog[idx].hour, sensorLog[idx].minute,
              sensorLog[idx].temp, sensorLog[idx].hum,
              sensorLog[idx].heatIndex);
      display.setCursor(0, 20 + i * 9);
      display.print(line);
    }
  }
  display.display();
}

void showSplashScreen() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 10); display.println("IoT Smart");
  display.setCursor(10, 20); display.println("Environment Monitor");
  display.drawLine(0, 32, 127, 32, SSD1306_WHITE);
  display.setCursor(10, 38); display.println("ESP32 + DHT22 + OLED");
  display.setCursor(10, 50); display.println("v3.1");
  display.display();
  delay(2000);
}

void setup() {
  Serial.begin(115200);
  Serial.println("IoT Smart Environment Monitor v3.1");

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  digitalWrite(LED_PIN, LOW);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("OLED hiba!");
    for (;;);
  }

  dht.begin();
  showSplashScreen();
  connectWiFi();

  readSensor();
  if (!firstReading) sendToThingSpeak();
}

void loop() {
  unsigned long now = millis();

  if (now - lastClockUpdate >= CLOCK_INTERVAL) {
    lastClockUpdate = now;
    updateClock();
  }

  if (now - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = now;
    readSensor();
    if (!firstReading) sendToThingSpeak();
  }

  checkButton();

  switch (displayMode) {
    case 0: displayClock();     break;
    case 1: displayDetailed();  break;
    case 2: displayStats();     break;
    case 3: displayHeatIndex(); break;
    case 4: displayLog();       break;
  }
}
