#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Stepper.h>
#include "HX711.h"

// --- KONFIGURACJA WI-FI ---
const char* ssid = "NAZWA_TWOJEGO_WIFI";
const char* password = "HASLO_DO_WIFI";

// --- ADRES SERWERA ---
const char* SERVER_URL = "https://fix-it.info.pl/api.php";

// --- HARDWARE: PINY ---
const int PIN_BUZZER = 23; // Pin dla buzzera
const int PIN_DT = 16;     // HX711 DT
const int PIN_SCK = 4;     // HX711 SCK

// --- HARDWARE: SILNIK & WAGA ---
const int KROKI_NA_OBROT = 2048; 
Stepper mojSilnik(KROKI_NA_OBROT, 19, 5, 18, 17);
HX711 waga;

float wspolczynnikKalibracji = -228.0; 

// Timery dla pętli loop
unsigned long ostatniaWysylkaSerwer = 0;
const unsigned long INTERWAL_SERWER = 10000; 

unsigned long ostatniLogWagi = 0;
const unsigned long INTERWAL_LOG_WAGI = 5000; 

// Prototypy funkcji
void wydajSygnalDwiekowy();
void podajKarme(float ileGramow);
void wylaczCewki();
void sprawdzSerwer();

void setup() {
  Serial.begin(115200);
  
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  mojSilnik.setSpeed(12);

  Serial.println("Inicjalizacja wagi HX711...");
  waga.begin(PIN_DT, PIN_SCK);
  waga.set_scale(wspolczynnikKalibracji);
  
  delay(500);
  if (waga.is_ready()) {
    waga.tare();
    Serial.println("Waga zresetowana do 0.0g!");
  } else {
    Serial.println("OSTRZEŻENIE: Brak gotowości HX711 podczas zerowania!");
  }

  Serial.print("Łączenie z Wi-Fi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nPołączono z Wi-Fi!");
  Serial.print("IP ESP32: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  unsigned long teraz = millis();

  if (teraz - ostatniaWysylkaSerwer >= INTERWAL_SERWER) {
    ostatniaWysylkaSerwer = teraz;
    sprawdzSerwer();
  }

  if (teraz - ostatniLogWagi >= INTERWAL_LOG_WAGI) {
    ostatniLogWagi = teraz;

    if (waga.is_ready()) {
      float zmierzonaWaga = waga.get_units(1);
      if (zmierzonaWaga < 0) zmierzonaWaga = 0.0;

      Serial.print("[WAGA DIAGNOSTYKA] Wynik: ");
      Serial.print(zmierzonaWaga, 2);
      Serial.println(" g");
    } else {
      Serial.println("[WAGA DIAGNOSTYKA] Brak gotowości HX711");
    }
  }
}

void sprawdzSerwer() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setTimeout(2000);
    http.begin(client, SERVER_URL);
    
    int httpCode = http.GET();

    if (httpCode > 0) {
      String response = http.getString();
      
      StaticJsonDocument<384> doc;
      DeserializationError error = deserializeJson(doc, response);

      if (!error) {
        float komenda = doc["komenda"];

        // 1. KOMENDA -3: TAROWANIE WAGI (ZEROWANIE)
        if (komenda == -3) {
          Serial.println("Otrzymano żądanie tarowania wagi...");

          if (waga.is_ready()) {
            waga.tare(); // Zerujemy masę
            Serial.println("Waga została pomyślnie wytarowana do 0.0g!");
          }

          // Wysyłamy informację do serwera z nową wagą 0.0g
          http.end();
          http.begin(client, SERVER_URL);
          http.addHeader("Content-Type", "application/json");
          
          String payload = "{\"zapisz_wage_miski\": 0.0}";
          int code = http.POST(payload);
          Serial.print("Kod odpowiedzi po tarowaniu: "); Serial.println(code);
        }
        // 2. KOMENDA -2: JEDNORAZOWY POMIAR WAGI W MISCE
        else if (komenda == -2) {
          Serial.println("Otrzymano żądanie odczytu wagi w misce...");

          float zmierzonaWaga = 0.0;
          if (waga.is_ready()) {
            waga.read();
            delay(50);
            
            zmierzonaWaga = waga.get_units(3); 
            if (zmierzonaWaga < 0) zmierzonaWaga = 0.0;
            
            Serial.print("Sukces! Odczytana waga z miski: ");
            Serial.print(zmierzonaWaga);
            Serial.println(" g");
          }

          http.end();
          http.begin(client, SERVER_URL);
          http.addHeader("Content-Type", "application/json");
          
          String payload = "{\"zapisz_wage_miski\":" + String(zmierzonaWaga, 1) + "}";
          int code = http.POST(payload);
          Serial.print("Kod odpowiedzi po pomiarze: "); Serial.println(code);
        }
        // 3. KOMENDA -1: SAM DŹWIĘK
        else if (komenda == -1) {
          Serial.println("Otrzymano komendę: Wyzwól sygnał dźwiękowy");
          wydajSygnalDwiekowy();
          
          HTTPClient httpConfirm;
          httpConfirm.begin(client, SERVER_URL);
          httpConfirm.addHeader("Content-Type", "application/json");
          httpConfirm.POST("{\"wykonano\": true}");
          httpConfirm.end();
        }
        // 4. KOMENDA >0: WYDANIE KARMY
        else if (komenda > 0) {
          Serial.print("Otrzymano komendę dozowania: ");
          Serial.print(komenda);
          Serial.println(" g");

          podajKarme(komenda);
          wydajSygnalDwiekowy();

          HTTPClient httpConfirm;
          httpConfirm.begin(client, SERVER_URL);
          httpConfirm.addHeader("Content-Type", "application/json");
          httpConfirm.POST("{\"wykonano\": true}");
          httpConfirm.end();
        }
      }
    } else {
      Serial.print("Błąd połączenia HTTP: ");
      Serial.println(httpCode);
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

  Serial.println("Rozpoczynam podawanie karmy...");

  unsigned long startFeeding = millis();

  while (aktualnaWaga < docelowaWaga) {
    mojSilnik.step(100);
    aktualnaWaga = waga.get_units(1);
    if (aktualnaWaga < 0) aktualnaWaga = 0;

    if (millis() - startFeeding > 30000) {
      Serial.println("OSTRZEŻENIE: Przekroczono limit czasu sypania!");
      break;
    }
  }

  Serial.println("Podawanie karmy zakończone!");
  wylaczCewki();
}

void wylaczCewki() {
  digitalWrite(19, LOW);
  digitalWrite(18, LOW);
  digitalWrite(5, LOW);
  digitalWrite(17, LOW);
}
