#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>

#include "plant_config.h"

#if ( ENABLE_GUI == 1 )
#include "../tasks/task_gui.h"
#endif

extern void main_blinky(void);

static void *keyboard_input_thread(void *argument)
{
    int key;
    (void)argument;

    while ((key = getchar()) != EOF)
    {
        if (key != '\n' && key != '\r')
        {
            atomic_store(&g_lastKeyPressed, key);
        }
    }

    return NULL;
}

#if ( ENABLE_GUI == 1 )
static void *rtos_thread(void *argument)
{
    (void)argument;
    main_blinky();
    return NULL;
}
#endif

void vApplicationGetIdleTaskMemory(StaticTask_t **idleTaskTcb,
                                   StackType_t **idleTaskStack,
                                   uint32_t *idleTaskStackSize)
{
    static StaticTask_t idleTcb;
    static StackType_t idleStack[configMINIMAL_STACK_SIZE];

    *idleTaskTcb = &idleTcb;
    *idleTaskStack = idleStack;
    *idleTaskStackSize = configMINIMAL_STACK_SIZE;
}

void vApplicationGetTimerTaskMemory(StaticTask_t **timerTaskTcb,
                                    StackType_t **timerTaskStack,
                                    uint32_t *timerTaskStackSize)
{
    static StaticTask_t timerTcb;
    static StackType_t timerStack[configTIMER_TASK_STACK_DEPTH];

    *timerTaskTcb = &timerTcb;
    *timerTaskStack = timerStack;
    *timerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}

void vApplicationMallocFailedHook(void)
{
    fputs("FreeRTOS heap allocation failed.\n", stderr);
    abort();
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *taskName)
{
    (void)task;
    fprintf(stderr, "FreeRTOS stack overflow in task %s.\n", taskName);
    abort();
}

void vApplicationIdleHook(void)
{
}

void vApplicationTickHook(void)
{
}

void vApplicationDaemonTaskStartupHook(void)
{
}

void vAssertCalled(unsigned long line, const char *fileName)
{
    fprintf(stderr, "FreeRTOS assertion failed at %s:%lu.\n", fileName, line);
    abort();
}

int main(void)
{
    pthread_t keyboardThread;
    void *heapProbe = pvPortMalloc(1);

    if (heapProbe == NULL)
    {
        fputs("Unable to initialize the FreeRTOS heap.\n", stderr);
        return EXIT_FAILURE;
    }
    vPortFree(heapProbe);

    int result = pthread_create(&keyboardThread, NULL, keyboard_input_thread, NULL);

    if (result != 0)
    {
        fprintf(stderr, "Unable to start keyboard input thread (error %d).\n", result);
        return EXIT_FAILURE;
    }

    (void)pthread_detach(keyboardThread);
    puts("Type an operator command followed by Enter.");

#if ( ENABLE_GUI == 1 )
    pthread_t freertosThread;
    if (pthread_create(&freertosThread, NULL, rtos_thread, NULL) != 0)
    {
        fputs("Unable to start FreeRTOS thread.\n", stderr);
        return EXIT_FAILURE;
    }
    (void)pthread_detach(freertosThread);

    GuiPlantView_t view = {0};
    Gui_InitWindow();

    while (!Gui_ShouldClose())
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
        view.controlRodPositionPct = g_plantState.controlRodPositionPct;
        view.targetRodPositionPct = g_plantState.targetRodPositionPct;

        view.generatedCount = g_stats.generatedCount;
        view.queueDroppedCount = g_stats.queueDroppedCount;
        view.alarmCount = g_stats.alarmCount;
        view.lastAlarmLatencyMs = g_stats.lastAlarmLatencyMs;
        view.maxJitterMs = g_stats.maxJitterMs;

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
    }

    Gui_CloseWindow();
    puts("\n[SYSTEM] Zamykanie symulacji z poziomu panelu GUI...");
    fflush(stdout);
    exit(0);
#else
    main_blinky();
#endif

    return EXIT_FAILURE;
}