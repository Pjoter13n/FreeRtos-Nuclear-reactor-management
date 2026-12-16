#include <stdarg.h>
#include "plant_config.h"
#include "../utils/ring_buffer.h"
#ifndef ENABLE_GUI
#define ENABLE_GUI 1
#endif

#if (ENABLE_GUI == 1) && !defined(FREERTOS_LINUX)
#include "../tasks/task_gui.h"
#endif

extern void vTaskSensors(void *pvParameters);
extern void vTaskDataLogger(void *pvParameters);
extern void vTaskAlarmHandler(void *pvParameters);
extern void vTaskWatchdogSupervisor(void *pvParameters);
extern void vTaskOperatorUI(void *pvParameters);
extern void prvSupervisorTimerCallback(TimerHandle_t xTimer);
extern RingBuffer_t g_historyBuffer;

SemaphoreHandle_t xConsoleMutex = NULL;
SemaphoreHandle_t xPlantStateMutex = NULL;
SemaphoreHandle_t xHistoryMutex = NULL;
SemaphoreHandle_t xAlarmSem = NULL;
SemaphoreHandle_t xWatchdogSem = NULL;
QueueHandle_t xMeasQueue = NULL;
TimerHandle_t xSupervisorTimer = NULL;

static TaskHandle_t xSensorsHandle = NULL;
static TaskHandle_t xLoggerHandle = NULL;
static TaskHandle_t xAlarmHandle = NULL;
static TaskHandle_t xWatchdogHandle = NULL;
static TaskHandle_t xUIHandle = NULL;

PlantState_t g_plantState = {
    .coreTemp = 298.0f,
    .primaryPressure = 15.36f,
    .coolantFlow = 100.0f,
    .turbineRpm = 3000.0f,
    .genPowerMW = 1000.0f,
    .coolingState = DEVICE_ON,
    .turbineState = DEVICE_ON,
    .genState = DEVICE_ON,
    .warningActive = false,
    .alarmActive = false};

SystemStats_t g_stats = {0};
uint64_t g_alarmTriggerTimeUs = 0;

volatile bool g_verboseLogging = true;
volatile bool g_cpuOverloadMode = false;
volatile bool g_sensorFreezeFault = false;
atomic_int g_lastKeyPressed = 0;

void safe_printf(const char *format, ...)
{
    va_list args;
    va_start(args, format);

    if (xConsoleMutex != NULL && xSemaphoreTake(xConsoleMutex, pdMS_TO_TICKS(100)) == pdTRUE)
    {
        vprintf(format, args);
        xSemaphoreGive(xConsoleMutex);
    }
    else
    {
        vprintf(format, args);
    }

    va_end(args);
}

void print_heap_stats(const char *tag)
{
    safe_printf("[MEM - %s] Wolna sterta: %u B | Minimum historyczne: %u B\n",
                tag,
                (unsigned int)xPortGetFreeHeapSize(),
                (unsigned int)xPortGetMinimumEverFreeHeapSize());
}
#if (ENABLE_GUI == 1) && !defined(FREERTOS_LINUX)
static void vTaskGui(void *pvParameters)
{
    (void)pvParameters;
    GuiPlantView_t view = {0};

    while (!Gui_ShouldClose())
    {
        if (xPlantStateMutex != NULL && xSemaphoreTake(xPlantStateMutex, pdMS_TO_TICKS(20)) == pdTRUE)
        {
            view.coreTemp = g_plantState.coreTemp;
            view.primaryPressure = g_plantState.primaryPressure;
            view.coolantFlow = g_plantState.coolantFlow;
            view.turbineRpm = g_plantState.turbineRpm;
            view.genPowerMW = g_plantState.genPowerMW;
            view.coolingOn = (g_plantState.coolingState == DEVICE_ON);
            view.turbineOn = (g_plantState.turbineState == DEVICE_ON);
            view.genOn = (g_plantState.genState == DEVICE_ON);
            view.warningActive = g_plantState.warningActive;
            view.alarmActive = g_plantState.alarmActive;
            view.xenonPhase = g_plantState.xenonPhase;

            view.generatedCount = g_stats.generatedCount;
            view.queueDroppedCount = g_stats.queueDroppedCount;
            view.alarmCount = g_stats.alarmCount;
            view.lastAlarmLatencyMs = g_stats.lastAlarmLatencyMs;
            view.maxJitterMs = g_stats.maxJitterMs;
            view.controlRodPositionPct = g_plantState.controlRodPositionPct;
            view.targetRodPositionPct = g_plantState.targetRodPositionPct;
            xSemaphoreGive(xPlantStateMutex);
        }

        int clickedKey = 0;
        Gui_RenderFrame(&view, &clickedKey);
        if (clickedKey == -1)
        {
            break;
        }
        if (clickedKey != 0)
        {
            atomic_store(&g_lastKeyPressed, clickedKey);
        }

        vTaskDelay(pdMS_TO_TICKS(33));
    }

    Gui_CloseWindow();
    safe_printf("\n[SYSTEM] Zamykanie symulacji z poziomu panelu GUI...\n");
    fflush(stdout);
    exit(0);
}
#endif

void main_blinky(void)
{
    printf("=== INICJALIZACJA SYSTEMU MONITOROWANIA ELEKTROWNI JADROWEJ (PWR) ===\n");
    print_heap_stats("START");

    RingBuffer_Init(&g_historyBuffer);

    xConsoleMutex = xSemaphoreCreateMutex();
    xPlantStateMutex = xSemaphoreCreateMutex();
    xHistoryMutex = xSemaphoreCreateMutex();
    xAlarmSem = xSemaphoreCreateBinary();
    xWatchdogSem = xSemaphoreCreateBinary();
    xMeasQueue = xQueueCreate(MEAS_QUEUE_LENGTH, sizeof(Measurement_t));
#if (ENABLE_GUI == 1) && !defined(FREERTOS_LINUX)
    if (!Gui_InitWindow())
    {
        safe_printf("[GUI] Nie udalo sie otworzyc okna; kontynuacja w trybie konsolowym.\n");
        fflush(stdout);
        vTaskDelete(NULL);
    }
#endif
    xSupervisorTimer = xTimerCreate(
        "SupervisorTimer",
        pdMS_TO_TICKS(WATCHDOG_PERIOD_MS),
        pdTRUE,
        NULL,
        prvSupervisorTimerCallback);

    BaseType_t s1 = xTaskCreate(vTaskAlarmHandler, "Alarm", configMINIMAL_STACK_SIZE * 2, NULL, 5, &xAlarmHandle);
    BaseType_t s2 = xTaskCreate(vTaskSensors, "Sensors", configMINIMAL_STACK_SIZE * 2, NULL, 4, &xSensorsHandle);
    BaseType_t s3 = xTaskCreate(vTaskDataLogger, "Logger", configMINIMAL_STACK_SIZE * 2, NULL, 3, &xLoggerHandle);
    BaseType_t s4 = xTaskCreate(vTaskWatchdogSupervisor, "Watchdog", configMINIMAL_STACK_SIZE * 2, NULL, 2, &xWatchdogHandle);
    BaseType_t s5 = xTaskCreate(vTaskOperatorUI, "OpUI", configMINIMAL_STACK_SIZE * 2, NULL, 1, &xUIHandle);
#if (ENABLE_GUI == 1) && !defined(FREERTOS_LINUX)
    BaseType_t s6 = xTaskCreate(vTaskGui, "GuiTask", configMINIMAL_STACK_SIZE * 8, NULL, 1, NULL);
#endif

    if (!xConsoleMutex || !xPlantStateMutex || !xHistoryMutex || !xAlarmSem || !xWatchdogSem ||
        !xMeasQueue || !xSupervisorTimer ||
        s1 != pdPASS || s2 != pdPASS || s3 != pdPASS || s4 != pdPASS || s5 != pdPASS
#if (ENABLE_GUI == 1) && !defined(FREERTOS_LINUX)
        || s6 != pdPASS
#endif
    )
    {
        printf("[CRITICAL ERROR] Nie udalo sie zaalokowac zasobow FreeRTOS! Zatrzymanie systemu.\n");
        for (;;)
            ;
    }

    if (xTimerStart(xSupervisorTimer, 0) != pdPASS)
    {
        printf("[CRITICAL ERROR] Nie udalo sie uruchomic timera programowego!\n");
        for (;;)
            ;
    }

    print_heap_stats("PO INICJALIZACJI");
    safe_printf("[SYSTEM] Uruchamianie planisty FreeRTOS...\n\n");

    vTaskStartScheduler();

    for (;;)
        ;
}

void vBlinkyKeyboardInterruptHandler(int xKeyPressed)
{
    atomic_store(&g_lastKeyPressed, xKeyPressed);
}