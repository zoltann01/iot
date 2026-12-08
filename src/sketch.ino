#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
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

#define TEMP_ALERT_HIGH   30.0
#define TEMP_ALERT_LOW    10.0
#define HUM_ALERT_HIGH    80.0
#define HUM_ALERT_LOW     20.0
#define HI_ALERT_HIGH     35.0

#define SENSOR_INTERVAL     60000
#define CLOCK_INTERVAL      1000
#define DEBOUNCE_DELAY      250

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHTPIN, DHTTYPE);

float currentTemp = 0.0;
float currentHum = 0.0;
float currentHeatIndex = 0.0;
bool alertActive = false;
String alertMessage = "";
bool firstReading = true;

enum ComfortZone {
  COMFORT_OK,
  COMFORT_TOO_HOT,
  COMFORT_TOO_COLD,
  COMFORT_TOO_HUMID,
  COMFORT_TOO_DRY,
  COMFORT_DANGER
};

ComfortZone currentComfort = COMFORT_OK;

int clockHour = 14;
int clockMinute = 30;
int clockSecond = 0;
int clockDay = 8;
int clockMonth = 12;
int clockYear = 2026;

int displayMode = 0;
#define NUM_DISPLAY_MODES 3

unsigned long lastButtonPress = 0;
unsigned long lastSensorRead = 0;
unsigned long lastClockUpdate = 0;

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

  checkAlerts();

  Serial.print("Meres: ");
  Serial.print(t, 1); Serial.print("C ");
  Serial.print(h, 1); Serial.print("% HI:");
  Serial.print(currentHeatIndex, 1); Serial.print("C ");
  Serial.println(comfortZoneText(currentComfort));

  firstReading = false;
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

void displayHeatIndex() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0); display.println("=== Hoerzet Index ===");

  if (!firstReading) {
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
    display.print("Hom: "); display.print(currentTemp, 1); display.print("C");
    display.setCursor(0, 58);
    display.print("Par: "); display.print(currentHum, 1); display.print("%");
  } else {
    display.setCursor(0, 28); display.print("Varakozas...");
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
  display.setCursor(10, 50); display.println("v2.0");
  display.display();
  delay(2000);
}

void setup() {
  Serial.begin(115200);
  Serial.println("IoT Smart Environment Monitor v2.0");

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
  readSensor();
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
  }

  checkButton();

  switch (displayMode) {
    case 0: displayClock();     break;
    case 1: displayDetailed();  break;
    case 2: displayHeatIndex(); break;
  }
}
