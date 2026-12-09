#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>

#include "plant_config.h"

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
    main_blinky();

    return EXIT_FAILURE;
}
