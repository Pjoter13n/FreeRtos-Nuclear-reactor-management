#include "plant_config.h"
#include "ring_buffer.h"

extern RingBuffer_t g_historyBuffer;

/* --- ZADANIE ALARMOWE (Priorytet 5 - Najwyzszy) --- */
void vTaskAlarmHandler(void *pvParameters)
{
    (void)pvParameters;
    LARGE_INTEGER freq, handleTime;
    QueryPerformanceFrequency(&freq);

    for (;;)
    {
        if (xSemaphoreTake(xAlarmSem, portMAX_DELAY) == pdTRUE)
        {
            QueryPerformanceCounter(&handleTime);
            double latencyMs = (double)(handleTime.QuadPart - g_alarmTriggerTime.QuadPart) * 1000.0 / (double)freq.QuadPart;

            float currentTemp = 0.0f;
            float currentPress = 0.0f;

            if (xSemaphoreTake(xPlantStateMutex, pdMS_TO_TICKS(50)) == pdTRUE)
            {
                g_plantState.turbineState = DEVICE_OFF;
                g_plantState.genState     = DEVICE_OFF;
                g_plantState.genPowerMW   = 0.0f;
                currentTemp               = g_plantState.coreTemp;
                currentPress              = g_plantState.primaryPressure;
                xSemaphoreGive(xPlantStateMutex);
            }

            g_stats.alarmCount++;
            g_stats.lastAlarmLatencyMs = latencyMs;

            safe_printf("\n============================================================\n");
            safe_printf("[ALARM SCRAM #%lu] KRYTYCZNE PRZEKROCZENIE PROGOW (Poziom 2)!\n", (unsigned long)g_stats.alarmCount);
            safe_printf("  Parametry: T=%.1f C (prog %.1f) | P=%.2f MPa (prog %.2f)\n",
                        currentTemp, TEMP_ALARM_THRESHOLD, currentPress, PRESS_ALARM_THRESHOLD);
            safe_printf("  Akcja: Zawory Turbiny -> OFF | Wylacznik Generatora -> OFF (0 MW)\n");
            safe_printf("  [E1] Opoznienie obslugi alarmu: %.4f ms\n", latencyMs);
            safe_printf("============================================================\n\n");
        }
    }
}

/* --- CALLBACK TIMERA PROGRAMOWEGO (Wymaganie F9) --- */
void prvSupervisorTimerCallback(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (xWatchdogSem != NULL)
    {
        xSemaphoreGive(xWatchdogSem);
    }
}

/* --- ZADANIE NADZORU SYSTEMU (Priorytet 2) --- */
void vTaskWatchdogSupervisor(void *pvParameters)
{
    (void)pvParameters;
    uint32_t lastGeneratedSnapshot = 0;

    for (;;)
    {
        if (xSemaphoreTake(xWatchdogSem, portMAX_DELAY) == pdTRUE)
        {
            g_stats.watchdogChecks++;
            uint32_t currentGen = g_stats.generatedCount;
            UBaseType_t waitingInQueue = uxQueueMessagesWaiting(xMeasQueue);

            if (currentGen == lastGeneratedSnapshot)
            {
                safe_printf("[WATCHDOG ALERT - F9] Brak nowych pomiarow z czujnikow w ciagu %d ms!\n", WATCHDOG_PERIOD_MS);
            }
            else if (waitingInQueue >= (MEAS_QUEUE_LENGTH - 1))
            {
                safe_printf("[WATCHDOG WARN - F9] Kolejka pomiarowa prawie pelna (%lu/%d)!\n",
                            (unsigned long)waitingInQueue, MEAS_QUEUE_LENGTH);
            }

            lastGeneratedSnapshot = currentGen;
        }
    }
}

/* --- POMOCNICZA FUNKCJA STATUSU SYSTEMU --- */
static void print_full_system_status(void)
{
    PlantState_t snap;
    if (xSemaphoreTake(xPlantStateMutex, pdMS_TO_TICKS(50)) == pdTRUE)
    {
        snap = g_plantState;
        xSemaphoreGive(xPlantStateMutex);
    }

    safe_printf("\n--- STATUS ELEKTROWNI PWR & STATYSTYKI (F5 / F8 / F10 / E1 / E2) ---\n");
    safe_printf("  Obieg pierwotny: T = %.1f C | P = %.2f MPa | Przeplyw = %.0f%%\n",
                snap.coreTemp, snap.primaryPressure, snap.coolantFlow);
    safe_printf("  Obieg wtorny:    Turbina = %.0f RPM [%s] | Generator = %.0f MW [%s]\n",
                snap.turbineRpm, snap.turbineState ? "ON" : "OFF",
                snap.genPowerMW, snap.genState ? "ON" : "OFF");
    safe_printf("  Stany: Chlodzenie [%s] | Warning [%s] | SCRAM [%s] | CPU Load [%s]\n",
                snap.coolingState ? "ON" : "OFF",
                snap.warningActive ? "TAK" : "NIE",
                snap.alarmActive ? "AKTYWNY!" : "BRAK",
                g_cpuOverloadMode ? "WYSOKIE" : "NORMALNE");
    safe_printf("  Przeplyw danych: Wygenerowane=%lu | Zapisane=%lu | Utracone(Queue)=%lu | Nadpisane(Ring)=%lu\n",
                (unsigned long)g_stats.generatedCount,
                (unsigned long)g_stats.loggedCount,
                (unsigned long)g_stats.queueDroppedCount,
                (unsigned long)g_stats.ringOverwritten);
    safe_printf("  Bezpieczenstwo:  Warnings=%lu | SCRAM=%lu | [E1] Opozn. alarmu=%.4f ms\n",
                (unsigned long)g_stats.warningCount,
                (unsigned long)g_stats.alarmCount,
                g_stats.lastAlarmLatencyMs);
    safe_printf("  Wydajnosc RTOS:  [E2] Jitter avg=%.4f ms, max=%.4f ms | Kontrole Watchdog=%lu\n",
                g_stats.avgJitterMs,
                g_stats.maxJitterMs,
                (unsigned long)g_stats.watchdogChecks);
    print_heap_stats("STATUS");
    safe_printf("--------------------------------------------------------------------\n\n");
}

/* --- ZADANIE OPERATORA UI (Priorytet 1) --- */
void vTaskOperatorUI(void *pvParameters)
{
    (void)pvParameters;
    TickType_t xLastWakeTime = xTaskGetTickCount();

    safe_printf("[OPERATOR UI] Klawisze sterowania:\n");
    safe_printf("  [c] Chlodzenie ON/OFF  | [r] Reset SCRAM      | [h] Historia bufora\n");
    safe_printf("  [s] Pelny status/E1/E2 | [m] Logi ON/OFF      | [l] Obciazenie CPU  | [f] Awaria czujnika\n\n");

    for (;;)
    {
        int key = g_lastKeyPressed;
        if (key != 0)
        {
            g_lastKeyPressed = 0;

            switch (key)
            {
                case 'c':
                case 'C':
                    if (xSemaphoreTake(xPlantStateMutex, pdMS_TO_TICKS(50)) == pdTRUE)
                    {
                        g_plantState.coolingState = (g_plantState.coolingState == DEVICE_ON) ? DEVICE_OFF : DEVICE_ON;
                        DeviceState_t newState = g_plantState.coolingState;
                        xSemaphoreGive(xPlantStateMutex);
                        safe_printf("\n>>> [OPERATOR] Uklad chlodzenia: %s <<<\n\n",
                                    newState ? "ON (Chlodzenie aktywne)" : "OFF (UWAGA: Wzrost temperatury!)");
                    }
                    break;

                case 'x':
                case 'X':
                    if (xSemaphoreTake(xPlantStateMutex, pdMS_TO_TICKS(50)) == pdTRUE)
                    {
                        g_plantState.xenonPhase      = 1;
                        g_plantState.xenonTimerTicks = 0;
                        g_plantState.alarmActive     = false;
                        xSemaphoreGive(xPlantStateMutex);
                        safe_printf("\n>>> [TEST CZARNOBYL - X] Rozpoczeto zatrucie ksenonowe rdzenia (spadek mocy -> skok)! <<<\n\n");
                    }
                    break;

                case 'r':
                case 'R':
                    if (xSemaphoreTake(xPlantStateMutex, pdMS_TO_TICKS(50)) == pdTRUE)
                    {
                        if (!g_plantState.alarmActive)
                        {
                            safe_printf("\n>>> [OPERATOR] Brak aktywnego alarmu do zresetowania. <<<\n\n");
                        }
                        else if (g_plantState.coreTemp < TEMP_ALARM_THRESHOLD &&
                                 g_plantState.primaryPressure < PRESS_ALARM_THRESHOLD)
                        {
                            g_plantState.alarmActive  = false;
                            g_plantState.turbineState = DEVICE_ON;
                            g_plantState.genState     = DEVICE_ON;
                            safe_printf("\n>>> [OPERATOR] Reset SCRAM! Turbina i Generator -> ON (rozpedzanie) <<<\n\n");
                        }
                        else
                        {
                            safe_printf("\n>>> [OPERATOR ODMOWA] Temp (%.1f C) nadal za wysoka! Wlacz chlodzenie [c]. <<<\n\n",
                                        g_plantState.coreTemp);
                        }
                        xSemaphoreGive(xPlantStateMutex);
                    }
                    break;

                case 'h':
                case 'H':
                    if (xSemaphoreTake(xHistoryMutex, pdMS_TO_TICKS(50)) == pdTRUE)
                    {
                        RingBuffer_PrintAll(&g_historyBuffer);
                        xSemaphoreGive(xHistoryMutex);
                    }
                    break;

                case 's':
                case 'S':
                    print_full_system_status();
                    break;

                case 'm':
                case 'M':
                    g_verboseLogging = !g_verboseLogging;
                    safe_printf("\n>>> [OPERATOR] Ciagle logowanie: %s <<<\n\n",
                                g_verboseLogging ? "WLACZONE" : "WYCISZONE");
                    break;

                case 'l':
                case 'L':
                    g_cpuOverloadMode = !g_cpuOverloadMode;
                    safe_printf("\n>>> [EKSPERYMENT B] Tryb sztucznego obciazenia CPU: %s <<<\n\n",
                                g_cpuOverloadMode ? "WLACZONY" : "WYLACZONY");
                    break;

                case 'f':
                case 'F':
                    g_sensorFreezeFault = !g_sensorFreezeFault;
                    safe_printf("\n>>> [TEST WATCHDOG F9] Symulacja zawieszenia czujnikow: %s <<<\n\n",
                                g_sensorFreezeFault ? "AWARIA (brak probek)" : "NAPRAWIONO");
                    break;

                default:
                    break;
            }
        }

        /* Sztuczne obciążenie CPU w zadaniu niskiego priorytetu (Eksperyment B / E2) */
        if (g_cpuOverloadMode)
        {
            volatile uint32_t dummy = 0;
            for (uint32_t i = 0; i < 25000000; i++)
            {
                dummy += i;
            }
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(UI_PERIOD_MS));
    }
}