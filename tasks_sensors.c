#include "plant_config.h"
#include "ring_buffer.h"

RingBuffer_t g_historyBuffer;

void vTaskSensors(void *pvParameters)
{
    (void)pvParameters;
    uint32_t sampleCounter = 0;
    TickType_t xLastWakeTime = xTaskGetTickCount();

    /* Zmienne do pomiaru jittera (Zadanie dodatkowe E2) */
    LARGE_INTEGER freq, prevTime, currTime;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prevTime);
    double jitterSumMs = 0.0;
    uint32_t jitterSamples = 0;

    for (;;)
    {
        /* Pomiar rzeczywistego okresu wykonania (E2) */
        QueryPerformanceCounter(&currTime);
        if (sampleCounter > 0)
        {
            double actualPeriodMs = (double)(currTime.QuadPart - prevTime.QuadPart) * 1000.0 / (double)freq.QuadPart;
            double jitterMs = fabs(actualPeriodMs - (double)SENSORS_PERIOD_MS);

            jitterSumMs += jitterMs;
            jitterSamples++;
            g_stats.avgJitterMs = jitterSumMs / (double)jitterSamples;
            if (jitterMs > g_stats.maxJitterMs)
            {
                g_stats.maxJitterMs = jitterMs;
            }
        }
        prevTime = currTime;

        /* Symulacja zawieszenia czujników (do przetestowania Watchdoga F9) */
        if (g_sensorFreezeFault)
        {
            vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SENSORS_PERIOD_MS));
            continue;
        }

        sampleCounter++;
        Measurement_t meas = {0};
        bool triggerWarning = false;
        bool triggerAlarm   = false;
        float snapTemp = 0.0f, snapPress = 0.0f, snapFlow = 0.0f;

        if (xSemaphoreTake(xPlantStateMutex, pdMS_TO_TICKS(50)) == pdTRUE)
        {
            float noise = ((rand() % 21) - 10) * 0.05f;

            /* 1. Obieg pierwotny: temperatura, przepływ i ciśnienie */
            if (g_plantState.xenonPhase == 1)
            {
                /* FAZA 1 [x] (~8 sekund = 40 próbek): Powolne zatrucie ksenonowe (Xe-135) */
                g_plantState.xenonTimerTicks++;
                if (g_plantState.coreTemp > 245.0f)
                    g_plantState.coreTemp -= 1.3f;

                /* Stopniowy spadek przepływu pomp obiegowych */
                if (g_plantState.coolantFlow > 55.0f)
                    g_plantState.coolantFlow -= 1.1f;

                g_plantState.primaryPressure = 10.0f + (g_plantState.coreTemp * 0.018f) + (noise * 0.1f);

                if (g_plantState.xenonTimerTicks % 10 == 0 && g_plantState.xenonTimerTicks < 40)
                {
                    safe_printf("[XE-135] Zatruwanie rdzenia ksenonem: %lu%% (T=%.1f C, moc spada)...\n",
                                (unsigned long)(g_plantState.xenonTimerTicks * 100 / 40),
                                g_plantState.coreTemp);
                }

                /* Po 8 sekundach ksenon zostaje wypalony -> zaczyna się skok reaktywności */
                if (g_plantState.xenonTimerTicks >= 40)
                {
                    g_plantState.xenonPhase = 2;
                    safe_printf("\n>>> [RDZEN ALERT] Wypalenie Xe-135! Blokady zdjete - NARASTAJACY SKOK MOCY! <<<\n\n");
                }
            }
            else if (g_plantState.xenonPhase == 2)
            {
                /* FAZA 2 [x] (~6 sekund): Narastający wzrost temperatury i ciśnienia pod próg 360 C */
                if (g_plantState.coolantFlow > 18.0f)
                    g_plantState.coolantFlow -= 1.5f;

                g_plantState.coreTemp += 3.8f + noise;
                g_plantState.primaryPressure = 11.2f + (g_plantState.coreTemp * 0.021f);

                /* OSTATNIA CHWILA PRZED EKSPLOZJĄ (356 C < 360 C): Wchodzi awaryjny SCRAM + ECCS! */
                if (g_plantState.coreTemp >= 356.0f)
                {
                    g_plantState.alarmActive  = true;
                    g_plantState.coolingState = DEVICE_ON; // Awaryjne zalanie rdzenia (ECCS)
                    g_plantState.xenonPhase   = 3;
                    triggerAlarm = true;
                    safe_printf("\n>>> [ECCS RATUNEK] Temp %.1f C (granica eksplozji 360 C)! Wtrysk awaryjnego chlodzenia! <<<\n",
                                g_plantState.coreTemp);
                }
            }
            else if (g_plantState.xenonPhase == 3)
            {
                /* FAZA 3 [x] (~6-8 sekund): Stabilizacja i powolne studzenie rdzenia */
                if (g_plantState.coolantFlow < 100.0f)
                    g_plantState.coolantFlow += 8.0f;
                if (g_plantState.coolantFlow > 100.0f)
                    g_plantState.coolantFlow = 100.0f;

                g_plantState.coreTemp -= 2.0f;
                g_plantState.primaryPressure = 10.0f + (g_plantState.coreTemp * 0.018f) + (noise * 0.1f);

                if (g_plantState.coreTemp <= 298.0f)
                {
                    g_plantState.coreTemp   = 298.0f;
                    g_plantState.xenonPhase = 0;
                    safe_printf("\n>>> [RDZEN BEZPIECZNY] Rdzen ostudzony do 298 C. Mozesz zresetowac SCRAM klawiszem [r]. <<<\n\n");
                }
            }
            else
            {
                /* Normalna praca układu chłodzenia (coolingState ON / OFF) */
                if (g_plantState.coolingState == DEVICE_ON)
                {
                    g_plantState.coolantFlow = 96.0f + (rand() % 5); // 96-100%
                    if (g_plantState.coreTemp > 298.0f)
                        g_plantState.coreTemp -= 1.2f;
                    else
                        g_plantState.coreTemp += 0.2f + noise;
                }
                else
                {
                    if (g_plantState.coolantFlow > 0.0f)
                        g_plantState.coolantFlow -= 15.0f;
                    if (g_plantState.coolantFlow < 0.0f)
                        g_plantState.coolantFlow = 0.0f;

                    if (g_plantState.alarmActive)
                    {
                        if (g_plantState.coreTemp < 345.0f)
                            g_plantState.coreTemp += 0.4f + (noise * 0.2f);
                    }
                    else
                    {
                        g_plantState.coreTemp += 1.8f + noise;
                    }
                }

                g_plantState.primaryPressure = 10.0f + (g_plantState.coreTemp * 0.018f) + (noise * 0.1f);
            }

            /* 2. Obieg wtórny: Dynamika Turbiny parowej [RPM] */
            if (g_plantState.turbineState == DEVICE_ON)
            {
                float targetRpm = 3000.0f + (g_plantState.coreTemp - 298.0f) * 8.0f + (noise * 12.0f);
                if (targetRpm < 0.0f)
                    targetRpm = 0.0f;
                g_plantState.turbineRpm += (targetRpm - g_plantState.turbineRpm) * 0.20f;
            }
            else
            {
                g_plantState.turbineRpm *= 0.82f;
                if (g_plantState.turbineRpm < 15.0f)
                    g_plantState.turbineRpm = 0.0f;
            }

            /* 3. Generator elektryczny [MW] */
            if (g_plantState.genState == DEVICE_ON && g_plantState.turbineRpm > 2500.0f)
            {
                g_plantState.genPowerMW = (g_plantState.turbineRpm / 3000.0f) * 1000.0f + (noise * 8.0f);
            }
            else
            {
                g_plantState.genPowerMW = 0.0f;
            }

            /* 4A. POZIOM 1: Sprawdzanie progu ostrzegawczego (WARNING) */
            bool warnCondition = (g_plantState.coreTemp >= TEMP_WARN_THRESHOLD ||
                                  g_plantState.primaryPressure >= PRESS_WARN_THRESHOLD ||
                                  g_plantState.coolantFlow < FLOW_WARN_THRESHOLD);

            if (warnCondition && !g_plantState.warningActive && !g_plantState.alarmActive)
            {
                g_plantState.warningActive = true;
                triggerWarning = true;
            }
            else if (!warnCondition && g_plantState.warningActive)
            {
                g_plantState.warningActive = false;
            }

            /* 4B. POZIOM 2: Standardowy próg krytyczny (tylko poza fazą 2 testu ksenonowego) */
            if (g_plantState.xenonPhase != 2 &&
                (g_plantState.coreTemp >= TEMP_ALARM_THRESHOLD ||
                 g_plantState.primaryPressure >= PRESS_ALARM_THRESHOLD) &&
                !g_plantState.alarmActive)
            {
                g_plantState.alarmActive = true;
                triggerAlarm = true;
            }

            snapTemp        = g_plantState.coreTemp;
            snapPress       = g_plantState.primaryPressure;
            snapFlow        = g_plantState.coolantFlow;

            meas.sampleId   = sampleCounter;
            meas.temp       = g_plantState.coreTemp;
            meas.pressure   = g_plantState.primaryPressure;
            meas.flow       = g_plantState.coolantFlow;
            meas.turbineRpm = g_plantState.turbineRpm;
            meas.genPowerMW = g_plantState.genPowerMW;
            meas.timestamp  = xTaskGetTickCount();

            xSemaphoreGive(xPlantStateMutex);
        }

        if (triggerWarning)
        {
            g_stats.warningCount++;
            safe_printf("\n------------------------------------------------------------\n");
            safe_printf("[WARNING #%lu] OSTRZEZENIE OPERACYJNE (Poziom 1)!\n", (unsigned long)g_stats.warningCount);
            safe_printf("  Parametry: T=%.1f C (prog %.1f) | P=%.2f MPa (prog %.2f) | Flow=%.0f%%\n",
                        snapTemp, TEMP_WARN_THRESHOLD, snapPress, PRESS_WARN_THRESHOLD, snapFlow);
            safe_printf("  Zalecenie: Sprawdz uklad chlodzenia [c] przed osiagnieciem SCRAM!\n");
            safe_printf("------------------------------------------------------------\n\n");
        }

        if (triggerAlarm && xAlarmSem != NULL)
        {
            QueryPerformanceCounter(&g_alarmTriggerTime);
            xSemaphoreGive(xAlarmSem);
        }

        g_stats.generatedCount++;

        if (xQueueSend(xMeasQueue, &meas, 0) != pdPASS)
        {
            g_stats.queueDroppedCount++;
            safe_printf("[WARN - QUEUE FULL] Utracono pomiar #%lu (kolejka pelna!)\n",
                        (unsigned long)meas.sampleId);
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SENSORS_PERIOD_MS));
    }
}

void vTaskDataLogger(void *pvParameters)
{
    (void)pvParameters;
    Measurement_t rxMeas;
    TickType_t xLastWakeTime = xTaskGetTickCount();

    for (;;)
    {
        while (xQueueReceive(xMeasQueue, &rxMeas, 0) == pdPASS)
        {
            g_stats.loggedCount++;

            if (xSemaphoreTake(xHistoryMutex, pdMS_TO_TICKS(50)) == pdTRUE)
            {
                bool overwritten = false;
                bool stored = RingBuffer_Push(&g_historyBuffer, &rxMeas, RING_OVERWRITE_ON_FULL, &overwritten);
                if (!stored || overwritten)
                {
                    g_stats.ringOverwritten++;
                }
                xSemaphoreGive(xHistoryMutex);
            }

            if (g_verboseLogging)
            {
                safe_printf("[LOGGER] #%lu | T=%.1f C | P=%.2f MPa | Flow=%.0f%% | Turb=%.0f RPM | Gen=%.0f MW\n",
                            (unsigned long)rxMeas.sampleId,
                            rxMeas.temp, rxMeas.pressure, rxMeas.flow,
                            rxMeas.turbineRpm, rxMeas.genPowerMW);
            }
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(LOGGER_PERIOD_MS));
    }
}