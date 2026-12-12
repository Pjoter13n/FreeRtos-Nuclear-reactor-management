# FreeRTOS PWR Nuclear Reactor Simulator

Zaawansowany symulator czasu rzeczywistego monitorujący i sterujący blokiem jądrowym z reaktorem wodnym ciśnieniowym, zaimplementowany w języku C w oparciu o jądro systemu operacyjnego **FreeRTOS**.

Projekt został zaprojektowany do pracy w dwóch niezależnych środowiskach:
1. **Opcja A: Kontener Docker (Debian / Linux)** – tryb konsolowy (*headless*), w pełni przenośny, budowany automatycznie za pomocą skryptu `tools/freertos-container.sh`.
2. **Opcja B: Natywny Windows (MSYS2 / MinGW-UCRT64)** – pełna wersja z **interfejsem graficznym Raylib (GUI)** działającym równolegle z konsolą operatora (schemat obiegu pierwotnego i wtórnego, paski telemetrii, wykresy historii temperatury i mocy na żywo oraz panel przycisków).

---

## Spis treści

1. [Funkcjonalności i model fizyczny](#1-funkcjonalności-i-model-fizyczny)
2. [Pobranie repozytorium](#2-pobranie-repozytorium)
3. [Opcja A: Uruchomienie w kontenerze Docker (Debian / Linux)](#3-opcja-a-uruchomienie-w-kontenerze-docker-debian--linux)
4. [Opcja B: Uruchomienie natywne na Windows (MSYS2 / MinGW + GUI Raylib)](#4-opcja-b-uruchomienie-natywne-na-windows-msys2--mingw--gui-raylib)
5. [Sterowanie operatorem (Operator Controls)](#5-sterowanie-operatorem-operator-controls)
6. [Architektura zadań FreeRTOS i synchronizacja](#6-architektura-zadań-freertos-i-synchronizacja)
7. [Progi bezpieczeństwa i parametry symulacji](#7-progi-bezpieczeństwa-i-parametry-symulacji)
8. [Struktura projektu](#8-struktura-projektu)
9. [Rozwiązywanie problemów (Troubleshooting)](#9-rozwiązywanie-problemów-troubleshooting)

---

## 1. Funkcjonalności i model fizyczny

* **Symulacja fizyki reaktora PWR:** ciągłe obliczanie temperatury rdzenia (`°C`), ciśnienia w obiegu pierwotnym (`MPa`), przepływu chłodziwa (`%`), prędkości obrotowej turbiny parowej (`RPM`) oraz mocy elektrycznej generatora (`MW`).
* **Dwustopniowy system bezpieczeństwa:**
  * **Poziom 1 (WARNING):** ostrzeżenie o zbliżaniu się do granic bezpiecznej pracy.
  * **Poziom 2 (SCRAM):** natychmiastowy, awaryjny zrzut prętów bezpieczeństwa do rdzenia z pomiarem czasu reakcji (latencji alarmu w ms).
* **Scenariusze awaryjne i badawcze:**
  * **Test Czarnobyl:** dwufazowa symulacja dynamiki ksenonowej (Faza 1 – zatrucie ksenonowe i spadek reaktywności; Faza 2 – gwałtowne wypalenie ksenonu prowadzące do skoku mocy).
  * **Utrata chłodzenia:** wyłączenie pompy obiegu pierwotnego prowadzące do przegrzania rdzenia.
  * **Awaria czujnika (Sensor Freeze):** zamrożenie odczytów w celu przetestowania reakcji nadzorcy (`Watchdog`).
  * **Obciążenie CPU:** testowanie determinizmu czasowego (jittera) przy zwiększonym obciążeniu procesora.
* **Bufor cykliczny (Ring Buffer) i kolejka pomiarów:** rejestrowanie historii próbek oraz zliczanie ewentualnych utraconych pakietów.
* **Wizualizacja czasu rzeczywistego (tylko Windows GUI):** okno Raylib odświeżane w ~30 FPS, prezentujące dynamiczny kolor rdzenia, głębokość wsunięcia prętów, stan pompy/turbiny/generatora oraz dwa wykresy przebiegu czasowego (temperatura rdzenia z liniami progów oraz moc generatora).

---

## 2. Pobranie repozytorium

Niezależnie od wybranej metody uruchomienia, pierwszym krokiem jest sklonowanie repozytorium i przejście do jego głównego katalogu:

```bash
git clone https://github.com/Pjoter13n/FreeRtos-Nuclear-reactor-management.git
cd FreeRtos-Nuclear-reactor-management
```

---

## 3. Opcja A: Uruchomienie w kontenerze Docker (Debian / Linux)

Tryb kontenerowy uruchamia symulator w środowisku Linuxa w trybie konsolowym. Skrypt `tools/freertos-container.sh` automatycznie generuje `Dockerfile`, `docker-compose.yml`, linuksowy `Makefile` oraz raport `REPORT.txt` w ignorowanym katalogu `build/freertos-container/`.

### Wymagania wstępne
* Zainstalowany i **uruchomiony** **Docker Desktop** (Windows / macOS) lub **Docker Engine** (Linux).
* Powłoka **Bash** (na Windows np. Git Bash lub terminal MSYS2).

### Kompilacja i uruchomienie krok po kroku

Z głównego katalogu repozytorium wykonaj:

```sh
# 1. Wygenerowanie plików kontenera, budowa obrazu i kompilacja targetu Linux
bash tools/freertos-container.sh build .

# 2. Uruchomienie symulatora w trybie interaktywnym
bash tools/freertos-container.sh run .
```

* Polecenie `run` automatycznie zbuduje obraz, jeśli nie został wcześniej utworzony.
* W trybie kontenerowym komendy operatora wpisuj z klawiatury i **zatwierdzaj klawiszem `Enter`**.

### GUI w devcontainerze (noVNC)

Devcontainer uruchamia wirtualny ekran X11 i udostępnia go przez noVNC. Po otwarciu projektu w kontenerze kliknij przekierowany port **6080** albo otwórz `http://localhost:6080/vnc.html?autoconnect=1` w przeglądarce. Uruchom symulator poleceniem `make run` w terminalu kontenera.

Jeśli aplikacja zgłasza, że nie może otworzyć wyświetlacza `:99`, sprawdź logi startowe kontenera pod kątem komunikatu o błędzie Xvfb. Po zmianie plików devcontainera przebuduj i uruchom kontener ponownie, aby nowy skrypt startowy uruchomił Xvfb przed aplikacją.

### Dodatkowe opcje skryptu kontenerowego

* **Wygenerowanie samych plików kontenera bez budowania obrazu:**
  ```sh
  bash tools/freertos-container.sh init .
  ```
* **Wybór konkretnej gałęzi lub tagu `FreeRTOS-Kernel`** (domyślnie `main`):
  ```sh
  FREERTOS_KERNEL_REF=V11.1.0 bash tools/freertos-container.sh build .
  ```

---

## 4. Opcja B: Uruchomienie natywne na Windows (MSYS2 / MinGW + GUI Raylib)

Tryb natywny na Windows korzysta z portu `MSVC-MingW` oraz dedykowanego pliku **`Makefile.mingw`**, który włącza interfejs graficzny Raylib (`-DENABLE_GUI=1`) i automatycznie kopiuje wymaganą bibliotekę `libraylib.dll` do katalogu `build/`.

### Krok 1: Instalacja MSYS2 i niezbędnych pakietów

1. Pobierz i zainstaluj **MSYS2** ze strony [msys2.org](https://www.msys2.org/) w domyślnej lokalizacji: `C:\msys64`.
2. Otwórz **PowerShell** (lub terminal w VS Code) i zainstaluj kompilator GCC (UCRT64), narzędzie `make` oraz bibliotekę graficzną `raylib`:

```powershell
C:\msys64\usr\bin\bash.exe -c "export PATH=/ucrt64/bin:/usr/bin:\$PATH && pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-raylib make"
```

### Krok 2: Kompilacja projektu (wersja z GUI)

Przejdź do katalogu z portem Windows (`FreeRTOS/Demo/WIN32-MingW`) i skompiluj projekt za pomocą `Makefile.mingw`:

```powershell
cd FreeRTOS\Demo\WIN32-MingW
C:\msys64\usr\bin\bash.exe -c "export PATH=/ucrt64/bin:/usr/bin:\$PATH && make -f Makefile.mingw clean && make -f Makefile.mingw"
```

Po zakończeniu kompilacji w folderze `build/` pojawią się pliki `RTOSDemo.exe` oraz `libraylib.dll`.

### Krok 3: Uruchomienie symulatora

Uruchom aplikację bezpośrednio w PowerShellu:

```powershell
.\build\RTOSDemo.exe
```

Otworzą się jednocześnie dwa okna:
1. **Okno graficzne GUI (`FreeRTOS PWR Nuclear Reactor Control Panel`)** – ze schematem reaktora, paskami telemetrii, wykresami na żywo i klikalnymi przyciskami.
2. **Okno konsoli** – z logami zadań FreeRTOS, raportami pamięci (heap) i pełną diagnostyką.

### Zamykanie aplikacji na Windows
Aby czysto zamknąć okno GUI wraz z procesem konsolowym `RTOSDemo.exe`, wykonaj jedną z poniższych czynności:
* kliknij czerwony przycisk **`[Q] ZAKONCZ`** w prawym dolnym rogu okna GUI,
* zamknij okno GUI krzyżykiem **`X`**,
* wciśnij klawisz **`ESC`** (gdy okno GUI jest aktywne).

### Kompilacja na Windows w trybie konsolowym (bez GUI / bez Rayliba)
Jeśli chcesz zbudować plik `.exe` w trybie *headless* (`-DENABLE_GUI=0`), użyj domyślnego pliku `Makefile`:

```powershell
C:\msys64\usr\bin\bash.exe -c "export PATH=/ucrt64/bin:/usr/bin:\$PATH && make clean && make"
.\build\RTOSDemo.exe
```

---

## 5. Sterowanie operatorem (Operator Controls)

W trybie **Windows GUI** najważniejsze funkcje dostępne są jako przyciski w dolnym panelu okna oraz z klawiatury w konsoli. W trybie **Docker (CLI)** wpisz odpowiedni znak i wciśnij **`Enter`**:

| Klawisz | Przycisk w GUI | Opis działania |
| :---: | :--- | :--- |
| **`c`** | `[C] CHLODZENIE` | Przełącza stan pompy chłodzenia obiegu pierwotnego (`ON` / `OFF`). Wyłączenie powoduje wzrost temperatury i ciśnienia aż do wyzwolenia alarmu SCRAM. |
| **`r`** | `[R] RESET SCRAM` | Resetuje stan alarmu krytycznego SCRAM i przywraca normalną pracę reaktora po ustabilizowaniu parametrów. |
| **`x`** | `[X] TEST CZARNOBYL` | Uruchamia dwufazowy scenariusz dynamiki ksenonowej: Faza 1 (zatrucie ksenonowe i spadek mocy), a następnie Faza 2 (gwałtowne wypalenie ksenonu i skok mocy). |
| **`f`** | `[F] AWARIA` | Włącza/wyłącza symulację awarii (zamrożenia) czujnika w celu weryfikacji reakcji zadania `Watchdog`. |
| **`s`** | *(tylko konsola)* | Wyświetla pełny raport statusu bloku oraz metryki czasu rzeczywistego: liczbę próbek, utracone pakiety, latencję ostatniego alarmu oraz maksymalny/średni jitter. |
| **`h`** | *(tylko konsola)* | Wypisuje zawartość bufora cyklicznego (`RingBuffer`) z historią ostatnich pomiarów. |
| **`m`** | *(tylko konsola)* | Przełącza tryb szczegółowego logowania próbek w konsoli (`ON` / `OFF`). |
| **`l`** | *(tylko konsola)* | Przełącza tryb symulowanego obciążenia CPU (test odporności harmonogramowania zadań). |
| **`t`** | *(tylko Windows)* | Zapisuje zrzut śladu wykonania `Trace.dump` (FreeRTOS+Trace). |
| **`q`** / `ESC` | `[Q] ZAKONCZ` | Bezpiecznie zamyka okno GUI i kończy działanie całego procesu symulatora (wersja Windows GUI). |

---

## 6. Architektura zadań FreeRTOS i synchronizacja

System składa się z zestawu współbieżnych zadań o ściśle określonych priorytetach, komunikujących się za pomocą prymitywów FreeRTOS:

| Zadanie | Priorytet | Okres / Wyzwalanie | Odpowiedzialność |
| :--- | :---: | :--- | :--- |
| **`vTaskAlarmHandler`** | **5** *(najwyższy)* | Semafor binarny (`xAlarmSem`) | Natychmiastowa obsługa alarmu krytycznego, zrzut prętów (SCRAM), pomiar latencji reakcji. |
| **`vTaskSensors`** | **4** | Cyklicznie co `200 ms` | Model fizyczny reaktora PWR, detekcja przekroczeń progów, wysyłanie struktur `Measurement_t` do kolejki `xMeasQueue`, pomiar jittera. |
| **`vTaskDataLogger`** | **3** | Odbiór z `xMeasQueue` | Zapis pomiarów do bufora cyklicznego (`RingBuffer`) oraz wypisywanie logów telemetrii. |
| **`vTaskWatchdogSupervisor`** | **2** | Timer programowy co `1000 ms` (`xWatchdogSem`) | Nadzór nad poprawnością działania systemu i wykrywanie zamrożenia czujników. |
| **`vTaskOperatorUI`** | **1** | Cyklicznie co `150 ms` | Odczyt komend operatora (klawiatura / kliknięcia GUI przez zmienną atomową `g_lastKeyPressed`). |
| **`vTaskGui`** *(Windows)* | **1** | ~30 FPS (`33 ms`) | Bezpieczne odczytywanie stanu pod muteksem `xPlantStateMutex`, renderowanie okna Raylib i przekazywanie zdarzeń przycisków. |

**Mechanizmy synchronizacji:**
* `xPlantStateMutex` – chroni dostęp do globalnego stanu elektrowni (`g_plantState`) oraz statystyk (`g_stats`).
* `xConsoleMutex` – zapewnia atomowe wypisywanie logów przez funkcję `safe_printf()`.
* `xHistoryMutex` – chroni dostęp do bufora cyklicznego `g_historyBuffer`.
* `xMeasQueue` – kolejka FIFO przekazująca pomiary z `vTaskSensors` do `vTaskDataLogger`.
* `xAlarmSem` / `xWatchdogSem` – semafory binarne wybudzające zadania o wyższym priorytecie w momencie zdarzenia.

---

## 7. Progi bezpieczeństwa i parametry symulacji

Domyślne stałe zdefiniowane w pliku `config/plant_config.h`:

| Parametr | Wartość | Opis |
| :--- | :---: | :--- |
| `SENSORS_PERIOD_MS` | `200 ms` | Okres próbkowania czujników |
| `LOGGER_PERIOD_MS` | `500 ms` | Okres pracy rejestratora |
| `WATCHDOG_PERIOD_MS` | `1000 ms` | Okres timera nadzorcy (Watchdog) |
| `MEAS_QUEUE_LENGTH` | `5` | Długość kolejki pomiarów (`xMeasQueue`) |
| `RING_BUFFER_CAPACITY` | `10` | Pojemność bufora cyklicznego historii |
| `TEMP_WARN_THRESHOLD` | `310.0 °C` | Próg ostrzegawczy (WARNING) temperatury rdzenia |
| `TEMP_ALARM_THRESHOLD` | `320.0 °C` | Próg krytyczny (SCRAM) temperatury rdzenia |
| `PRESS_WARN_THRESHOLD` | `15.70 MPa` | Próg ostrzegawczy (WARNING) ciśnienia pierwotnego |
| `PRESS_ALARM_THRESHOLD` | `16.00 MPa` | Próg krytyczny (SCRAM) ciśnienia pierwotnego |
| `FLOW_WARN_THRESHOLD` | `50.0 %` | Minimalny bezpieczny przepływ chłodziwa |

---

## 8. Struktura projektu

```text
FreeRtos-Nuclear-reactor-management/
├── README.md
├── tools/
│   └── freertos-container.sh           # Skrypt budujący i uruchamiający kontener Docker (Debian)
└── FreeRTOS/
    └── Demo/
        └── WIN32-MingW/
            ├── Makefile                # Konfiguracja kompilacji headless (-DENABLE_GUI=0)
            ├── Makefile.mingw          # Konfiguracja kompilacji Windows MSYS2/MinGW z GUI (-DENABLE_GUI=1)
            ├── config/
            │   ├── FreeRTOSConfig.h    # Konfiguracja jądra FreeRTOS
            │   └── plant_config.h      # Stałe fizyczne, progi bezpieczeństwa i struktury danych
            └── src/
                ├── main/
                │   ├── main.c          # Inicjalizacja sterty (heap_5), Trace Recorder, wątek klawiatury
                │   ├── main_blinky.c   # Tworzenie zasobów FreeRTOS, zadań i start planisty
                │   └── main_linux.c    # Punkt wejścia dla portu Linux (Docker)
                ├── platform/           # Warstwa abstrakcji platformy (pomiar czasu)
                ├── tasks/
                │   ├── task_gui.c / .h # Moduł interfejsu graficznego Raylib (odseparowany od windows.h)
                │   └── ...             # Zadania czujników, loggera, alarmów, watchdoga i UI
                └── utils/
                    └── ring_buffer.c/h # Implementacja bufora cyklicznego
```

---

## 9. Rozwiązywanie problemów (Troubleshooting)

* **Windows: `.\build\RTOSDemo.exe` zamyka się natychmiast bez żadnego komunikatu**
  * Przyczyną jest brak biblioteki `libraylib.dll` w folderze `build/` lub brak ścieżki `C:\msys64\ucrt64\bin` w zmiennej `PATH`.
  * Upewnij się, że kompilowałeś plik za pomocą `Makefile.mingw`, albo uruchom program przez powłokę MSYS2:
    ```powershell
    C:\msys64\usr\bin\bash.exe -c "export PATH=/ucrt64/bin:/usr/bin:\$PATH && ./build/RTOSDemo.exe"
    ```
* **Docker: Błąd pobierania obrazu lub `FreeRTOS-Kernel`**
  * Upewnij się, że Docker Desktop jest uruchomiony oraz masz aktywne połączenie z internetem podczas pierwszego wywołania `bash tools/freertos-container.sh build .`.