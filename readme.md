# Inteligentny Podajnik Karmy (IoT Smart Pet Feeder)

Przedmiot: Programowanie Mikrokontrolerów 2  
Kierunek: Informatyka – studia niestacjonarne, semestr V  
Uczelnia: Politechnika Świętokrzyska w Kielcach  
Etap realizacji: Kamień Milowy 2 (K2 – Wersja robocza)

Autonomiczny system mikroprocesorowy dozowania karmy dla zwierząt domowych oparty na mikrokontrolerze ESP32 DevKitC-V1, pomiarze masy w czasie rzeczywistym z użyciem belki tensometrycznej, obudowie wykonanej w technologii druku 3D (Blender / PLA) oraz panelu zarządzania Web.

## Autorzy projektu

* Konrad Olesiński – projekt mechaniki w programie Blender, przygotowanie elementów do druku 3D (FDM / PLA), montaż stanowiska laboratoryjnego, okablowanie, obsługa i kalibracja tensometru HX711/tary na ESP32, integracja wyświetlacza OLED (KM3).
* Dani Noureddine – obsługa komunikacji sieciowej HTTPS / JSON po stronie ESP32, sterowanie silnikiem krokowym i zabezpieczenia prądowe cewek, backend API w języku PHP z plikową bazą JSON, interfejs Web SPA.

## Opis i cechy systemu

W odróżnieniu od dozowników ze sterowaniem wyłącznie czasowym, układ wykorzystuje zamkniętą pętlę sprzężenia zwrotnego z belką tensometryczną umieszczoną pod miską:

1. Dozowanie wagowe: mechanizm ślimakowy (śruba Archimedesa) podaje pokarm porcjami, weryfikując przyrost masy na szali do momentu osiągnięcia zadanej wagi w gramach.
2. Konstrukcja z druku 3D: modułowa obudowa, komora napędu, śruba dozująca oraz platforma wagowa zaprojektowane w programie Blender i wydrukowane z materiału PLA.
3. Odczyt masy i tarowanie: możliwość sprawdzenia bieżącej masy karmy w misce oraz wywołania zdalnej tary (`waga.tare()`) z poziomu panelu Web.
4. Model komunikacji Pull: ESP32 cyklicznie (co 10 s) odpytuje serwer API przez HTTPS (GET). Eliminuje to konieczność posiadania publicznego adresu IP i zapobiega problemom ze stabilnością pamięci mikrokontrolera.
5. Harmonogram dobowy: obsługa stanowej flagi logicznej `wydano` z automatycznym resetem o północy, co uniemożliwia wielokrotne wydanie porcji w trakcie tej samej minuty.
6. Zabezpieczenia: automatyczne odłączanie zasilania cewek silnika (`wylaczCewki()`) po zakończeniu pracy w celu ochrony układu ULN2003 przed przegrzaniem oraz timeout 30 s przerywający próbę dozowania w przypadku braku karmy w zasobniku.

## Symulacja układu (Wokwi)

Link do symulacji projektu:  
https://wokwi.com/projects/477041783204129793

Uwaga: w środowisku Wokwi wykorzystano profil belki 5 kg ze względu na ograniczenia biblioteki symulatora; w układzie fizycznym zastosowano belkę do 20 kg.

## Struktura projektu

```text
smart-feeder-iot/
├── firmware/
│   └── podajnik_esp32/
│       └── podajnik_esp32.ino      # Kod źródłowy dla mikrokontrolera ESP32 (C++/Arduino)
├── server/
│   ├── api.php                     # Kontroler REST API, logika harmonogramu (PHP)
│   ├── dane.json                   # Plikowa baza danych stanu układu (JSON)
│   └── index.php                   # Interfejs użytkownika SPA (HTML/CSS/JS Fetch API)
├── docs/
│   ├── Dokumentacja_K2.pdf         # Raport techniczny, zdjęcia i schematy
│   └── schemat_polaczen.png        # Schemat połączeń elektrycznych
└── README.md                       # Dokumentacja projektu i instrukcja uruchomienia
```

## Połączenia elektryczne (ESP32 DevKitC-V1)

Wszystkie podzespoły współdzielą wspólną masę referencyjną (GND). Zasilanie silnika krokowego realizowane jest z zewnętrznego zasilacza 5V DC w celu separacji zakłóceń komutacyjnych i ochrony szyny zasilania ESP32.

| Podzespół / Moduł | Wyprowadzenie modułu | Wyprowadzenie ESP32 / Zasilanie | Funkcja / Uwagi |
| :--- | :--- | :--- | :--- |
| Przetwornik HX711 | VCC | 5V / VIN | Zasilanie układu pomiarowego |
| | GND | GND | Wspólna masa układu |
| | DT | GPIO 16 | Szeregowa linia danych (Data Out) |
| | SCK | GPIO 4 | Szeregowa linia zegara (Clock In) |
| Belka tensometryczna 20 kg | Czerwony / Czarny | E+ / E- (na module HX711) | Zasilanie mostka tensometrycznego |
| | Biały / Zielony | A- / A+ (na module HX711) | Sygnał różnicowy pomiaru ugięcia |
| Sterownik ULN2003 | IN1, IN2, IN3, IN4 | GPIO 19, GPIO 18, GPIO 5, GPIO 17 | Sekwencyjne sterowanie cewkami silnika |
| | + (VCC) | Zewnętrzny zasilacz 5V (+) | Zasilanie sekcji prądowej silnika |
| | - (GND) | GND zasilacza i ESP32 | Wspólna masa referencyjna |
| Silnik krokowy 28BYJ-48 | Złącze 5-pin (JST-XH) | Gniazdo modułu ULN2003 | Napęd śruby dozującej (przekładnia 1:64) |
| Buzzer piezoelektryczny | (+) Anoda | GPIO 23 | Sygnał dźwiękowy (sterowany funkcją tone()) |
| | (-) Katoda | GND | Masa układu |

## Protokół komunikacyjny (REST API)

Wymiana danych między ESP32 a serwerem odbywa się za pomocą formatu JSON z wykorzystaniem pola `komenda`:

| Wartość pola `komenda` | Działanie systemu |
| :--- | :--- |
| `0` | Stan oczekiwania (brak zadań w kolejce). |
| `> 0` | Dozowanie karmy; wartość wskazuje masę w gramach do odmierzenia. |
| `-1` | Wygenerowanie trzykrotnego sygnału dźwiękowego buzzerem. |
| `-2` | Pomiar masy miski on-demand; ESP32 odsyła żądanie POST z kluczem `zapisz_wage_miski`. |
| `-3` | Tarowanie wagi; ESP32 wykonuje `waga.tare()` i zeruje stan miski w bazie do `0.0`. |

## Instrukcja uruchomienia

### 1. Wdrożenie warstwy serwerowej

1. Umieścić pliki z katalogu `server/` (`api.php`, `index.php`) na serwerze WWW obsługującym PHP (np. Apache/Nginx lub lokalny XAMPP).
2. Nadać katalogowi roboczemu uprawnienia do zapisu (np. `chmod 775`), aby skrypt mógł utworzyć i aktualizować plik `dane.json`.
3. Sprawdzić w przeglądarce, czy panel wczytuje domyślne parametry urządzenia i harmonogramu.

### 2. Kompilacja i wgranie firmware na ESP32

1. W programie Arduino IDE upewnić się, że zainstalowano pakiet płytek `esp32` (Espressif Systems).
2. Zainstalować wymagane biblioteki:
   * `HX711` (Bogdan Necula),
   * `ArduinoJson` (Benoit Blanchon, wersja 6.x lub 7.x),
   * `Stepper` (standardowa biblioteka krokowego sterowania).
3. Otworzyć plik `firmware/podajnik_esp32/podajnik_esp32.ino`.
4. Uzupełnić dane dostępowe Wi-Fi oraz adres endpointu API:
   ```cpp
   const char* ssid = "NAZWA_SIECI";
   const char* password = "HASLO";
   const char* SERVER_URL = "https://twoja-domena.pl/api.php";
   ```
5. Wybrać płytkę ESP32 Dev Module, odpowiedni port COM i wgrać szkic.
6. Otworzyć Serial Monitor (`115200 baud`) w celu weryfikacji procedury zerowania wagi i cyklicznych odczytów diagnostycznych.

## Status realizacji (Harmonogram)

* [x] Kamień Milowy 1 (KM1): wybór platformy sprzętowej, sensoryki, modelowanie 3D w programie Blender, weryfikacja koncepcji.
* [x] Kamień Milowy 2 (KM2 – Wersja robocza):
  * działający firmware ESP32 z obsługą wagowego dozowania i procedurą tary,
  * zmontowane stanowisko fizyczne z elementami drukowanymi w 3D (obudowa, śruba Archimedesa),
  * backend API w PHP z plikową bazą JSON i blokadą wielokrotnego wydania porcji (`wydano`),
  * panel Web SPA z obsługą tarowania, ręcznego dozowania i podglądu stanu miski.
* [ ] Kamień Milowy 3 (KM3 – Wersja końcowa):
  * zaprojektowanie i wydruk 3D pełnowymiarowego górnego zasobnika na karmę z pokrywą,
  * sprzętowe podłączenie i oprogramowanie wyświetlacza OLED 0.96" I2C SSD1306 (GPIO 21 SDA / GPIO 22 SCL) do lokalnego podglądu stanu,
  * testy długodystansowe i przygotowanie dokumentacji końcowej.