#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RESET      -1
#define OLED_ADDRESS    0x3C

#define DHTPIN          4
#define DHTTYPE         DHT22

#define SENSOR_INTERVAL     60000
#define CLOCK_INTERVAL      1000

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHTPIN, DHTTYPE);

float currentTemp = 0.0;
float currentHum = 0.0;
bool firstReading = true;

int clockHour = 14;
int clockMinute = 30;
int clockSecond = 0;
int clockDay = 8;
int clockMonth = 12;
int clockYear = 2026;

unsigned long lastSensorRead = 0;
unsigned long lastClockUpdate = 0;

void readSensor() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    Serial.println("[HIBA] DHT22 olvasasi hiba!");
    return;
  }

  currentTemp = t;
  currentHum = h;

  Serial.print("Meres: ");
  Serial.print(t, 1); Serial.print("C ");
  Serial.print(h, 1); Serial.println("%");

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

void updateDisplay() {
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
    display.print("Homerseklet: "); display.print(currentTemp, 1); display.print("C");
    display.setCursor(0, 50);
    display.print("Paratartalom: "); display.print(currentHum, 1); display.print("%");
  } else {
    display.setCursor(0, 42);
    display.print("Varakozas...");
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
  display.setCursor(10, 50); display.println("v1.0");
  display.display();
  delay(2000);
}

void setup() {
  Serial.begin(115200);
  Serial.println("IoT Smart Environment Monitor v1.0");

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

  updateDisplay();
}
