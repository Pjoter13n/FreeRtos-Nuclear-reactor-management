#ifndef PLANT_CONFIG_H
#define PLANT_CONFIG_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <stdatomic.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include "timers.h"

/* --- PARAMETRY SYMULACJI I EKSPERYMENTÓW --- */
#define SENSORS_PERIOD_MS       200
#define LOGGER_PERIOD_MS        500
#define WATCHDOG_PERIOD_MS      1000
#define UI_PERIOD_MS            150

#define MEAS_QUEUE_LENGTH       5     // Zmieniaj w Eksperymencie A (np. 2 vs 5 vs 10)
#define RING_BUFFER_CAPACITY    10    // Pojemność historii pomiarów (F4)
#define RING_OVERWRITE_ON_FULL  1     // 1 = nadpisuj najstarszy, 0 = odrzucaj nowy (F4/F5)

/* --- DWUSTOPNIOWE PROGI BEZPIECZENSTWA (WARNING -> SCRAM) --- */
#define TEMP_WARN_THRESHOLD     310.0f
#define TEMP_ALARM_THRESHOLD    320.0f

#define PRESS_WARN_THRESHOLD    15.70f
#define PRESS_ALARM_THRESHOLD   16.00f

#define FLOW_WARN_THRESHOLD     50.0f

/* --- DYNAMIKA PRETOW KONTROLNYCH --- */
#define ROD_INSERT_SPEED_PCT_PER_SEC    8.5f   // ~11.2 s na pelny zrzut z 5% do 100%
#define ROD_WITHDRAW_SPEED_PCT_PER_SEC  12.0f  // ~8.3 s na wyciagniecie pretow

/* --- TYPY DANYCH ELEKTROWNI (PWR) --- */
typedef enum {
    DEVICE_OFF = 0,
    DEVICE_ON  = 1
} DeviceState_t;

typedef struct {
    float coreTemp;             // Temperatura rdzenia [C]
    float primaryPressure;      // Ciśnienie obiegu pierwotnego [MPa]
    float coolantFlow;          // Przepływ wody chłodzącej [%]
    float turbineRpm;           // Obroty turbiny parowej [RPM] (nominalnie ~3000)
    float genPowerMW;           // Moc elektryczna generatora [MW] (nominalnie ~1000)
    DeviceState_t coolingState; // Stan układu chłodzenia
    DeviceState_t turbineState; // Stan zaworów dolotowych turbiny
    DeviceState_t genState;     // Stan wyłącznika generatora (sieć)
    bool warningActive;         // Poziom 1: Ostrzeżenie (WARNING)
    bool alarmActive;           // Poziom 2: Alarm krytyczny (SCRAM)
    uint8_t xenonPhase;         // 0 = brak, 1 = zatrucie (spadek), 2 = wypalenie Xe, 3 = wtrysk ECCS
    uint32_t xenonTimerTicks;   // Licznik czasu trwania fazy zatrucia
    float controlRodPositionPct;// Aktualna pozycja pretow [%] (0 = wyjete, 100 = w rdzeniu)
    float targetRodPositionPct; // Zadana pozycja pretow [%]
} PlantState_t;

typedef struct {
    uint32_t sampleId;
    float temp;
    float pressure;
    float flow;
    float turbineRpm;
    float genPowerMW;
    TickType_t timestamp;
} Measurement_t;

typedef struct {
    uint32_t generatedCount;    // Ile wygenerował Task_Sensors
    uint32_t queueDroppedCount; // Ile nie zmieściło się w xMeasQueue
    uint32_t loggedCount;       // Ile odebrał Task_DataLogger
    uint32_t ringOverwritten;   // Ile nadpisano/odrzucono w buforze cyklicznym
    uint32_t warningCount;      // Ile razy wystąpiło ostrzeżenie (Poziom 1)
    uint32_t alarmCount;        // Ile razy wyzwolono alarm SCRAM (Poziom 2)
    double   lastAlarmLatencyMs;// Czas reakcji na ostatni alarm [ms] (Zadanie E1)
    double   maxJitterMs;       // Maksymalne odchylenie okresu [ms] (Zadanie E2)
    double   avgJitterMs;       // Średnie odchylenie okresu [ms] (Zadanie E2)
    uint32_t watchdogChecks;    // Liczba wykonanych kontroli nadzoru (F9)
} SystemStats_t;

/* --- ZASOBY GLOBALNE --- */
extern SemaphoreHandle_t xConsoleMutex;
extern SemaphoreHandle_t xPlantStateMutex;
extern SemaphoreHandle_t xHistoryMutex;
extern SemaphoreHandle_t xAlarmSem;
extern SemaphoreHandle_t xWatchdogSem;
extern QueueHandle_t     xMeasQueue;
extern TimerHandle_t     xSupervisorTimer;

extern PlantState_t      g_plantState;
extern SystemStats_t     g_stats;
extern uint64_t          g_alarmTriggerTimeUs;

extern volatile bool     g_verboseLogging;
extern volatile bool     g_cpuOverloadMode;
extern volatile bool     g_sensorFreezeFault;
extern atomic_int        g_lastKeyPressed;

/* Funkcje współdzielone */
void safe_printf(const char *format, ...);
void print_heap_stats(const char *tag);

#endif /* PLANT_CONFIG_H */