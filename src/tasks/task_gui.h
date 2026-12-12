
#ifndef TASK_GUI_H
#define TASK_GUI_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float coreTemp;
    float primaryPressure;
    float coolantFlow;
    float turbineRpm;
    float genPowerMW;
    bool coolingOn;
    bool turbineOn;
    bool genOn;
    bool warningActive;
    bool alarmActive;
    uint8_t xenonPhase;
    uint32_t generatedCount;
    uint32_t queueDroppedCount;
    uint32_t alarmCount;
    double lastAlarmLatencyMs;
    double maxJitterMs;
    float controlRodPositionPct;
    float targetRodPositionPct;
} GuiPlantView_t;

bool Gui_InitWindow(void);
void Gui_RenderFrame(const GuiPlantView_t *view, int *outClickedKey);
bool Gui_ShouldClose(void);
void Gui_CloseWindow(void);

#endif /* TASK_GUI_H */