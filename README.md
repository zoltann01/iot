# IoT Smart Environment Monitor

ESP32 alapú környezetfigyelő rendszer, ami méri a hőmérsékletet, páratartalmat, számolja a hőérzet indexet és riaszt ha valami nincs rendben. Az adatokat ThingSpeak-re küldi percenként.

## Hardver

| Alkatrész | Típus | GPIO |
|---|---|---|
| Mikrokontroller | ESP32 DevKit C V4 | - |
| Kijelző | SSD1306 OLED 128x64 | SDA: 21, SCL: 22 |
| Szenzor | DHT22 | 4 |
| Buzzer | Piezo | 25 |
| LED | Piros 5mm | 26 |
| Gomb | Nyomógomb | 27 |

## Funkciók

- Hőmérséklet és páratartalom mérés (DHT22)
- Hőérzet index (Heat Index) számítás — Steadman/Rothfusz képlet
- Komfort zóna kiértékelés (Kényelmes / Túl meleg / Túl hideg / Túl párás / Túl száraz / Veszélyes)
- Riasztás buzzerrel + LED-del ha kilép a normál tartományból
- ThingSpeak adatbázisba küldés percenként (WiFi, HTTP)
- Lokális mérési napló (utolsó 20 mérés)
- Statisztikák (min/max/átlag)
- 5 kijelző mód, gombbal váltható

## Riasztási küszöbök

| Paraméter | Min | Max |
|---|---|---|
| Hőmérséklet | 10°C | 30°C |
| Páratartalom | 20% | 80% |
| Hőérzet index | - | 35°C |

## Kijelző módok

0. Óra + dátum + hőérzet + komfort
1. Részletes adatok (hőm., pára, HI, állapot)
2. Statisztikák (min/max/átlag)
3. Hőérzet index részletek + veszélyességi szint
4. Mérési napló (utolsó 5 mérés)

## ThingSpeak mezők

| Mező | Adat |
|---|---|
| field1 | Hőmérséklet (°C) |
| field2 | Páratartalom (%) |
| field3 | Hőérzet index (°C) |

## Használat

### Wokwi szimulációban

1. [wokwi.com/projects/new/esp32](https://wokwi.com/projects/new/esp32) — új ESP32 Arduino projekt
2. `src/sketch.ino` tartalmát bemásolni
3. `diagram.json` fülre váltani, `wokwi/diagram.json` bemásolni
4. Play gomb
5. DHT22-re kattintva változtatható a hőmérséklet/páratartalom
6. Gombbal válthatók a kijelző módok

### ThingSpeak beállítás

1. Regisztráció: [thingspeak.com](https://thingspeak.com)
2. New Channel → Field 1-3 bekapcsolása
3. API Keys → Write API Key bemásolása a kódba

## Használt technológiák

- ESP32 (Arduino framework)
- Wokwi szimulátor
- ThingSpeak (REST API)
- Git/GitHub
- I2C (OLED), OneWire (DHT22)
