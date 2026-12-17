#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Stepper.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "HX711.h"

// --- KONFIGURACJA OLED 0.91" (128x32) ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C // Jeśli ekran nie ruszy, zmień na 0x3D
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// --- KONFIGURACJA WI-FI ---
const char* ssid = "DIR-878-EFF5";
const char* password = "04809586";

// --- ADRES SERWERA ---
const char* SERVER_URL = "https://fix-it.info.pl/api.php";

// --- HARDWARE: PINY ---
const int PIN_BUZZER = 23;
const int PIN_DT = 16;
const int PIN_SCK = 4;

// --- HARDWARE: SILNIK & WAGA ---
const int KROKI_NA_OBROT = 2048; 
Stepper mojSilnik(KROKI_NA_OBROT, 19, 5, 18, 17);
HX711 waga;

// Dodatni współczynnik (RAW rośnie przy nacisku)
float wspolczynnikKalibracji = 110.0; 
float zapasPojemnik = 0.0;

unsigned long ostatniaWysylkaSerwer = 0;
const unsigned long INTERWAL_SERWER = 10000; 

unsigned long ostatnieOdswiezenieOLED = 0;
const unsigned long INTERWAL_OLED = 1000;

void wydajSygnalDwiekowy();
void podajKarme(float ileGramow);
void wylaczCewki();
void sprawdzSerwer();
void aktualizujEkran(String linia1, String linia2);

void setup() {
  Serial.begin(115200);
  
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  mojSilnik.setSpeed(12);

  Wire.begin(21, 22); 
  if(display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    aktualizujEkran("PODAJNIK IoT", "Start systemu...");
  }

  waga.begin(PIN_DT, PIN_SCK);
  waga.set_scale(wspolczynnikKalibracji);
  
  delay(500);
  if (waga.is_ready()) {
    waga.tare();
  }

  aktualizujEkran("Laczenie Wi-Fi", ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
  
  aktualizujEkran("Wi-Fi: OK", WiFi.localIP().toString());
  delay(1500);
}

void loop() {
  unsigned long teraz = millis();

  if (teraz - ostatniaWysylkaSerwer >= INTERWAL_SERWER) {
    ostatniaWysylkaSerwer = teraz;
    sprawdzSerwer();
  }

  if (teraz - ostatnieOdswiezenieOLED >= INTERWAL_OLED) {
    ostatnieOdswiezenieOLED = teraz;

    if (waga.is_ready()) {
      long surowyOdczyt = waga.get_value(5);
      float zmierzonaWaga = waga.get_units(5);
      if (zmierzonaWaga < 0) zmierzonaWaga = 0.0;

      // Tylko log wagi w konsoli
      Serial.print("RAW: ");
      Serial.print(surowyOdczyt);
      Serial.print(" | Waga: ");
      Serial.print(zmierzonaWaga, 1);
      Serial.println(" g");

      String gora = (WiFi.status() == WL_CONNECTED ? "WiFi | " : "Brak WiFi | ");
      gora += "Zbiornik:" + String(zapasPojemnik, 0) + "g";
      String dol = String(zmierzonaWaga, 1) + " g";
      
      aktualizujEkran(gora, dol);
    } else {
      aktualizujEkran("BLAD WAGI", "Sprawdz HX711");
    }
  }
}

void aktualizujEkran(String linia1, String linia2) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(linia1);
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 15);
  display.println(linia2);
  display.display();
}

void sprawdzSerwer() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setTimeout(3000);
    http.begin(client, SERVER_URL);
    
    int httpCode = http.GET();

    if (httpCode > 0) {
      String response = http.getString();
      
      StaticJsonDocument<512> doc;
      DeserializationError error = deserializeJson(doc, response);

      if (!error) {
        float komenda = doc["komenda"];
        zapasPojemnik = doc["pojemnik_gramy"] | 0.0;

        if (komenda == -3) {
          aktualizujEkran("KOMENDA ZDALNA", "Tarowanie...");
          if (waga.is_ready()) {
            waga.tare();
          }
          http.end();
          http.begin(client, SERVER_URL);
          http.addHeader("Content-Type", "application/json");
          http.POST("{\"zapisz_wage_miski\": 0.0}");
        }
        else if (komenda == -2) {
          aktualizujEkran("KOMENDA ZDALNA", "Pomiar...");
          float zmierzonaWaga = 0.0;
          if (waga.is_ready()) {
            waga.read();
            delay(50);
            zmierzonaWaga = waga.get_units(3); 
            if (zmierzonaWaga < 0) zmierzonaWaga = 0.0;
          }
          http.end();
          http.begin(client, SERVER_URL);
          http.addHeader("Content-Type", "application/json");
          String payload = "{\"zapisz_wage_miski\":" + String(zmierzonaWaga, 1) + "}";
          http.POST(payload);
        }
        else if (komenda == -1) {
          aktualizujEkran("PRZYWOLANIE", "Buzzer ON");
          wydajSygnalDwiekowy();
          
          HTTPClient httpConfirm;
          httpConfirm.begin(client, SERVER_URL);
          httpConfirm.addHeader("Content-Type", "application/json");
          httpConfirm.POST("{\"wykonano\": true}");
          httpConfirm.end();
        }
        else if (komenda > 0) {
          podajKarme(komenda);
          wydajSygnalDwiekowy();

          HTTPClient httpConfirm;
          httpConfirm.begin(client, SERVER_URL);
          httpConfirm.addHeader("Content-Type", "application/json");
          httpConfirm.POST("{\"wykonano\": true}");
          httpConfirm.end();
        }
      }
    }
    http.end();
  }
}

void wydajSygnalDwiekowy() {
  for (int i = 0; i < 3; i++) {
    tone(PIN_BUZZER, 2500);
    delay(150);
    noTone(PIN_BUZZER);
    delay(100);
  }
}

void podajKarme(float ileGramow) {
  float wagaPoczatkowa = waga.get_units(3);
  if (wagaPoczatkowa < 0) wagaPoczatkowa = 0;
  
  float docelowaWaga = wagaPoczatkowa + ileGramow;
  float aktualnaWaga = wagaPoczatkowa;

  unsigned long startFeeding = millis();

  while (aktualnaWaga < docelowaWaga) {
    mojSilnik.step(-100);
    aktualnaWaga = waga.get_units(1);
    if (aktualnaWaga < 0) aktualnaWaga = 0;

    float nasypano = aktualnaWaga - wagaPoczatkowa;
    if (nasypano < 0) nasypano = 0;

    aktualizujEkran("SYPANIE CEL: " + String(ileGramow, 0) + "g", String(nasypano, 1) + " g");

    if (millis() - startFeeding > 30000) {
      aktualizujEkran("BLAD DOZOWANIA", "Timeout 30s!");
      delay(2000);
      break;
    }
  }

  wylaczCewki();
}

void wylaczCewki() {
  digitalWrite(19, LOW);
  digitalWrite(18, LOW);
  digitalWrite(5, LOW);
  digitalWrite(17, LOW);
}
