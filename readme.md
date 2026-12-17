# Inteligentny Podajnik Karmy / Smart IoT Pet Feeder

[Polski](#wersja-polska) | [English](#english-version)

---

## Wersja polska

Przedmiot: Programowanie Mikrokontrolerów 2  
Kierunek: Informatyka – studia niestacjonarne, semestr V  
Uczelnia: Politechnika Świętokrzyska w Kielcach

Autonomiczny system mikroprocesorowy dozowania karmy dla zwierząt domowych oparty na mikrokontrolerze ESP32 DevKitC-V1, pomiarze masy w czasie rzeczywistym z użyciem belki tensometrycznej, wyświetlaczu OLED, obudowie wykonanej w technologii druku 3D (Blender / PLA) oraz panelu zarządzania Web.

### Autorzy projektu

* **Konrad Olesiński** – projekt mechaniki w programie Blender, przygotowanie elementów do druku 3D (FDM / PLA), montaż stanowiska laboratoryjnego, okablowanie, obsługa i kalibracja tensometru HX711/tary na ESP32, integracja wyświetlacza OLED 0.91" SSD1306.
* **Dani Noureddine** – obsługa komunikacji sieciowej HTTPS / JSON po stronie ESP32, sterowanie silnikiem krokowym i zabezpieczenia prądowe cewek, backend API w języku PHP z plikową bazą JSON, interfejs Web SPA.

### Opis i cechy systemu

W odróżnieniu od dozowników ze sterowaniem wyłącznie czasowym, układ wykorzystuje zamkniętą pętlę sprzężenia zwrotnego z belką tensometryczną umieszczoną pod miską:

1. **Dozowanie wagowe:** mechanizm ślimakowy (śruba Archimedesa) podaje pokarm porcjami, weryfikując przyrost masy na szali do momentu osiągnięcia zadanej wagi w gramach.
2. **Konstrukcja z druku 3D:** modułowa obudowa, komora napędu, śruba dozująca, platforma wagowa oraz górny zasobnik zaprojektowane w programie Blender i wydrukowane z materiału PLA.
3. **Odczyt lokalny (OLED):** wyświetlacz 0.91" I2C SSD1306 (128x32) prezentuje na żywo status połączenia Wi-Fi, szacowany zapas karmy w zbiorniku, bieżącą masę w misce oraz postęp dozowania.
4. **Odczyt zdalny i tarowanie:** możliwość sprawdzenia bieżącej masy karmy w misce oraz wywołania zdalnej tary (`waga.tare()`) z poziomu panelu Web.
5. **Model komunikacji Pull:** ESP32 cyklicznie (co 10 s) odpytuje serwer API przez HTTPS (GET). Eliminuje to konieczność posiadania publicznego adresu IP i zapobiega problemom ze stabilnością pamięci mikrokontrolera.
6. **Harmonogram dobowy:** obsługa stanowej flagi logicznej `wydano` z automatycznym resetem o północy, co uniemożliwia wielokrotne wydanie porcji w trakcie tej samej minuty.
7. **Zabezpieczenia:** automatyczne odłączanie zasilania cewek silnika (`wylaczCewki()`) po zakończeniu pracy w celu ochrony układu ULN2003 przed przegrzaniem oraz timeout 30 s przerywający próbę dozowania w przypadku braku karmy w zasobniku lub zacięcia.

### Symulacja układu (Wokwi)

Link do symulacji projektu:  
https://wokwi.com/projects/477041783204129793

Uwaga: w środowisku Wokwi wykorzystano profil belki 5 kg ze względu na ograniczenia biblioteki symulatora; w układzie fizycznym zastosowano belkę 20 kg (współczynnik kalibracji: `100.1`).

### Struktura projektu

```text
smart-feeder-iot/
├── firmware/
│   └── podajnik_esp32/
│       └── podajnik_esp32.ino      # Kod źródłowy dla ESP32 (C++/Arduino)
├── server/
│   ├── api.php                     # Kontroler REST API, logika harmonogramu (PHP)
│   ├── dane.json                   # Plikowa baza danych stanu układu (JSON)
│   └── index.php                   # Interfejs użytkownika SPA (HTML/CSS/JS Fetch API)
├── docs/
│   ├── Dokumentacja.pdf            # Raport techniczny, zdjęcia i schematy
│   └── schemat_polaczen.png        # Schemat połączeń elektrycznych
└── README.md                       # Dokumentacja projektu i instrukcja uruchomienia
```

### Połączenia elektryczne (ESP32 DevKitC-V1)

Wszystkie podzespoły współdzielą wspólną masę referencyjną (GND). Zasilanie silnika krokowego realizowane jest z zewnętrznego zasilacza 5V DC w celu separacji zakłóceń komutacyjnych i ochrony szyny zasilania ESP32.

| Podzespół / Moduł | Wyprowadzenie modułu | Wyprowadzenie ESP32 / Zasilanie | Funkcja / Uwagi |
| :--- | :--- | :--- | :--- |
| Przetwornik HX711 | VCC / GND | 5V (VIN) / GND | Zasilanie układu pomiarowego |
| | DT | GPIO 16 | Szeregowa linia danych (Data Out) |
| | SCK | GPIO 4 | Szeregowa linia zegara (Clock In) |
| Belka tensometryczna 20 kg | Czerwony / Czarny | E+ / E- (HX711) | Zasilanie mostka tensometrycznego |
| | Biały / Zielony | A- / A+ (HX711) | Sygnał różnicowy pomiaru ugięcia |
| Wyświetlacz OLED 0.91" (128x32) | VCC / GND | 3V3 / GND | Zasilanie modułu SSD1306 |
| | SCK (SCL) | GPIO 22 | Zegar magistrali I2C |
| | SDA | GPIO 21 | Dane magistrali I2C (adres `0x3C`) |
| Sterownik ULN2003 | IN1, IN2, IN3, IN4 | GPIO 19, 18, 5, 17 | Sekwencyjne sterowanie cewkami silnika |
| | + / - | Zasilacz 5V (+) / GND | Zasilanie prądowe silnika i wspólna masa |
| Silnik krokowy 28BYJ-48 | Złącze 5-pin | Gniazdo ULN2003 | Napęd śruby dozującej (przekładnia 1:64) |
| Buzzer piezoelektryczny | (+) Anoda / (-) Katoda | GPIO 23 / GND | Sygnał dźwiękowy (`tone()`) |

### Protokół komunikacyjny (REST API)

Wymiana danych między ESP32 a serwerem odbywa się w formacie JSON z wykorzystaniem pola `komenda`:

| Wartość pola `komenda` | Działanie systemu |
| :--- | :--- |
| `0` | Stan oczekiwania (brak zadań w kolejce). |
| `> 0` | Dozowanie karmy; wartość wskazuje masę w gramach do odmierzenia. |
| `-1` | Wygenerowanie trzykrotnego sygnału dźwiękowego buzzerem. |
| `-2` | Pomiar masy miski na żądanie; ESP32 odsyła żądanie POST z kluczem `zapisz_wage_miski`. |
| `-3` | Tarowanie wagi; ESP32 wykonuje `waga.tare()` i zeruje stan miski w bazie do `0.0`. |

### Instrukcja uruchomienia

1. **Warstwa serwerowa:** Umieścić pliki `api.php` oraz `index.php` z katalogu `server/` na serwerze WWW obsługującym PHP. Nadać katalogowi uprawnienia do zapisu (`chmod 775`), aby skrypt mógł tworzyć i aktualizować plik `dane.json`.
2. **Konfiguracja Arduino IDE:** Zainstalować pakiet płytek `esp32` (wybrać płytkę `ESP32 Dev Module`) oraz biblioteki zewnętrzne: `HX711`, `ArduinoJson`, `Adafruit SSD1306`, `Adafruit GFX Library`.
3. **Konfiguracja i wgranie firmware:** Otworzyć `podajnik_esp32.ino`, uzupełnić stałe `ssid`, `password` oraz `SERVER_URL`, a następnie wgrać szkic na mikrokontroler. Monitor Portu Szeregowego pracuje z prędkością `115200 baud`.

---

## English Version

Course: Microcontroller Programming 2 (Programowanie Mikrokontrolerów 2)  
Field of Study: Computer Science – part-time studies, 5th semester  
University: Kielce University of Technology (Politechnika Świętokrzyska)

An autonomous microprocessor-based pet food dispensing system built around the ESP32 DevKitC-V1 microcontroller, featuring real-time weight measurement via a load cell, an OLED display, a 3D-printed enclosure (Blender / PLA), and a web management dashboard.

### Authors

* **Konrad Olesiński** – mechanical CAD design in Blender, 3D printing preparation (FDM / PLA), laboratory prototype assembly, wiring, HX711 load cell calibration and taring on ESP32, 0.91" SSD1306 OLED display integration.
* **Dani Noureddine** – HTTPS / JSON network communication on ESP32, stepper motor control and coil power protection, PHP REST API backend with JSON flat-file storage, SPA web frontend.

### System Overview & Features

Unlike purely time-based dispensers, this system operates in a closed feedback loop using a load cell placed beneath the feeding bowl:

1. **Weight-based dispensing:** an Archimedes screw mechanism dispenses kibble in increments, verifying weight gain on the scale until the target mass in grams is reached.
2. **3D-printed enclosure:** modular housing, drive chamber, dosing auger, weighing platform, and top hopper designed in Blender and printed in PLA.
3. **Local display (OLED):** a 0.91" I2C SSD1306 (128x32) display shows live Wi-Fi status, estimated hopper capacity, current bowl weight, and dispensing progress.
4. **Remote reading and taring:** users can request an on-demand bowl weight measurement or trigger remote taring (`waga.tare()`) from the web dashboard.
5. **Pull communication model:** the ESP32 polls the API server every 10 seconds over HTTPS (GET). This eliminates the need for a public IP address and prevents microcontroller memory stability issues.
6. **Daily schedule:** stateful boolean flag (`wydano`) with an automatic midnight reset prevents duplicate feedings within the same minute.
7. **Safety mechanisms:** automatic stepper coil de-energization (`wylaczCewki()`) after each cycle to prevent ULN2003 driver overheating, and a 30-second timeout to abort dispensing if the hopper is empty or jammed.

### Circuit Simulation (Wokwi)

Project simulation link:  
https://wokwi.com/projects/477041783204129793

Note: The Wokwi environment uses a 5 kg load cell profile due to simulator library limitations; the physical prototype uses a 20 kg load cell (calibration factor: `100.1`).

### Project Structure

```text
smart-feeder-iot/
├── firmware/
│   └── podajnik_esp/
│       └── podajnik_esp.ino      # ESP32 source code (C++/Arduino)
├── server/
│   ├── api.php                     # REST API controller, schedule logic (PHP)
│   ├── dane.json                   # Flat-file JSON state database
│   └── index.php                   # SPA user interface (HTML/CSS/JS Fetch API)
├── docs/
│   ├── Dokumentacja.pdf            # Technical report, photos, and diagrams
│   └── schemat_polaczen.png        # Wiring schematic
└── README.md                       # Project documentation and setup guide
```

### Wiring & Pinout (ESP32 DevKitC-V1)

All components share a common ground (GND). The stepper motor is powered by an external 5V DC supply to isolate switching noise and protect the ESP32 power rail.

| Component / Module | Module Pin | ESP32 Pin / Power | Function / Notes |
| :--- | :--- | :--- | :--- |
| HX711 ADC Module | VCC / GND | 5V (VIN) / GND | Power supply for load cell amplifier |
| | DT | GPIO 16 | Serial data line (Data Out) |
| | SCK | GPIO 4 | Serial clock line (Clock In) |
| 20 kg Load Cell | Red / Black | E+ / E- (HX711) | Bridge excitation voltage |
| | White / Green | A- / A+ (HX711) | Differential strain signal |
| 0.91" OLED Display (128x32) | VCC / GND | 3V3 / GND | Power supply for SSD1306 module |
| | SCK (SCL) | GPIO 22 | I2C clock line |
| | SDA | GPIO 21 | I2C data line (address `0x3C`) |
| ULN2003 Driver | IN1, IN2, IN3, IN4 | GPIO 19, 18, 5, 17 | Sequential stepper coil control |
| | + / - | Ext. 5V (+) / GND | Motor power supply and common ground |
| 28BYJ-48 Stepper Motor | 5-pin connector | ULN2003 socket | Auger drive (1:64 gear ratio) |
| Piezo Buzzer | (+) Anode / (-) Cathode | GPIO 23 / GND | Audio alert (`tone()`) |

### Communication Protocol (REST API)

Data exchange between the ESP32 and the server uses JSON via the `komenda` field:

| `komenda` Value | System Action |
| :--- | :--- |
| `0` | Idle state (no pending tasks). |
| `> 0` | Dispense food; value specifies the target mass in grams. |
| `-1` | Emit three acoustic beeps via the buzzer. |
| `-2` | On-demand bowl weight measurement; ESP32 sends a POST request with `zapisz_wage_miski`. |
| `-3` | Tare scale; ESP32 executes `waga.tare()` and resets bowl weight in the database to `0.0`. |

### Setup Instructions

1. **Server deployment:** Upload `api.php` and `index.php` from the `server/` directory to a PHP-enabled web server. Grant write permissions (`chmod 775`) to the directory so the script can create and update `dane.json`.
2. **Arduino IDE setup:** Install the `esp32` board package (select `ESP32 Dev Module`) and the required external libraries: `HX711`, `ArduinoJson`, `Adafruit SSD1306`, and `Adafruit GFX Library`.
3. **Firmware upload:** Open `podajnik_esp32.ino`, set your `ssid`, `password`, and `SERVER_URL`, then upload to the board. Serial Monitor runs at `115200 baud`.
