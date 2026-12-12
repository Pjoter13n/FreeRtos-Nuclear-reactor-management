#include "raylib.h"
#include "task_gui.h"
#include <stdio.h>
#include <math.h>

#define GUI_HISTORY_LEN 60

static float s_tempHist[GUI_HISTORY_LEN];
static float s_powerHist[GUI_HISTORY_LEN];
static int   s_histCount = 0;
static uint32_t s_lastSampleId = 0;

static void PushHistorySample(uint32_t sampleId, float temp, float powerMW)
{
    if (sampleId == s_lastSampleId && s_histCount > 0) {
        return;
    }
    s_lastSampleId = sampleId;

    if (s_histCount < GUI_HISTORY_LEN) {
        s_tempHist[s_histCount] = temp;
        s_powerHist[s_histCount] = powerMW;
        s_histCount++;
    } else {
        for (int i = 0; i < GUI_HISTORY_LEN - 1; i++) {
            s_tempHist[i] = s_tempHist[i + 1];
            s_powerHist[i] = s_powerHist[i + 1];
        }
        s_tempHist[GUI_HISTORY_LEN - 1] = temp;
        s_powerHist[GUI_HISTORY_LEN - 1] = powerMW;
    }
}

static void DrawHistoryGraph(int x, int y, int w, int h, const char *title,
                             const float *data, int count,
                             float minVal, float maxVal,
                             float warnThresh, float alarmThresh,
                             Color lineColor, const char *unit)
{
    DrawRectangle(x, y, w, h, (Color){28, 32, 40, 255});
    DrawRectangleLines(x, y, w, h, DARKGRAY);
    DrawText(title, x + 12, y + 7, 14, LIGHTGRAY);

    int plotX = x + 52;
    int plotY = y + 28;
    int plotW = w - 64;
    int plotH = h - 40;

    DrawRectangle(plotX, plotY, plotW, plotH, (Color){20, 23, 29, 255});

    char lblMax[24], lblMin[24];
    snprintf(lblMax, sizeof(lblMax), "%.0f", maxVal);
    snprintf(lblMin, sizeof(lblMin), "%.0f", minVal);
    DrawText(lblMax, x + 8, plotY - 2, 12, GRAY);
    DrawText(lblMin, x + 8, plotY + plotH - 10, 12, GRAY);

    if (warnThresh > minVal && warnThresh < maxVal) {
        float r = (warnThresh - minVal) / (maxVal - minVal);
        int wy = plotY + plotH - (int)(r * plotH);
        DrawLine(plotX, wy, plotX + plotW, wy, (Color){210, 140, 25, 160});
    }

    if (alarmThresh > minVal && alarmThresh < maxVal) {
        float r = (alarmThresh - minVal) / (maxVal - minVal);
        int ay = plotY + plotH - (int)(r * plotH);
        DrawLine(plotX, ay, plotX + plotW, ay, (Color){220, 45, 45, 190});
    }

    if (count < 2) {
        DrawText("Zbieranie probek...", plotX + 12, plotY + plotH / 2 - 7, 14, GRAY);
        return;
    }

    float stepX = (float)plotW / (float)(GUI_HISTORY_LEN - 1);

    for (int i = 0; i < count - 1; i++) {
        float v1 = data[i];
        float v2 = data[i + 1];

        if (v1 < minVal) v1 = minVal;
        if (v1 > maxVal) v1 = maxVal;
        if (v2 < minVal) v2 = minVal;
        if (v2 > maxVal) v2 = maxVal;

        float r1 = (v1 - minVal) / (maxVal - minVal);
        float r2 = (v2 - minVal) / (maxVal - minVal);

        Vector2 p1 = {
            plotX + i * stepX,
            plotY + plotH - r1 * plotH
        };
        Vector2 p2 = {
            plotX + (i + 1) * stepX,
            plotY + plotH - r2 * plotH
        };

        DrawLineEx(p1, p2, 2.2f, lineColor);
    }

    char curBuf[32];
    snprintf(curBuf, sizeof(curBuf), "%.1f %s", data[count - 1], unit);
    int cw = MeasureText(curBuf, 14);
    DrawText(curBuf, x + w - cw - 12, y + 7, 14, lineColor);
}

static bool DrawActionButton(Rectangle bounds, const char *label, Color baseColor)
{
    Vector2 mouse = GetMousePosition();
    bool hover = CheckCollisionPointRec(mouse, bounds);
    Color col = hover ? ColorBrightness(baseColor, 0.25f) : baseColor;

    DrawRectangleRec(bounds, col);
    DrawRectangleLinesEx(bounds, 2.0f, LIGHTGRAY);

    int textWidth = MeasureText(label, 15);
    DrawText(label,
             (int)(bounds.x + (bounds.width - textWidth) / 2.0f),
             (int)(bounds.y + (bounds.height - 15) / 2.0f),
             15, RAYWHITE);

    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void DrawGaugeBar(int x, int y, int w, int h, const char *title,
                         float value, float minVal, float maxVal,
                         const char *unit, Color barColor)
{
    float ratio = (value - minVal) / (maxVal - minVal);
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    char buf[64];
    snprintf(buf, sizeof(buf), "%s: %.2f %s", title, value, unit);
    DrawText(buf, x, y - 22, 18, RAYWHITE);

    DrawRectangle(x, y, w, h, (Color){40, 44, 52, 255});
    DrawRectangle(x, y, (int)(w * ratio), h, barColor);
    DrawRectangleLines(x, y, w, h, GRAY);
}

bool Gui_InitWindow(void)
{
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1024, 780, "FreeRTOS PWR Nuclear Reactor Control Panel");
    if (!IsWindowReady()) {
        return false;
    }

    SetTargetFPS(30);
    return true;
}

bool Gui_ShouldClose(void)
{
    return WindowShouldClose();
}

void Gui_CloseWindow(void)
{
    CloseWindow();
}

void Gui_RenderFrame(const GuiPlantView_t *v, int *outClickedKey)
{
    *outClickedKey = 0;

    PushHistorySample(v->generatedCount, v->coreTemp, v->genPowerMW);

    BeginDrawing();
    ClearBackground((Color){22, 25, 31, 255});

    DrawText("ELEKTROWNIA JADROWA PWR - MONITOR CZASU RZECZYWISTEGO (FreeRTOS)", 24, 18, 22, SKYBLUE);

    Color statusBg = (Color){34, 110, 60, 255};
    const char *statusTxt = "STAN SYSTEMU: PRACA NORMALNA";

    if (v->xenonPhase == 3) {
        statusBg = (Color){185, 55, 35, 255};
        statusTxt = "TEST CZARNOBYL (FAZA 3): WTRYSK ECCS + ZRZUT PRETOW KONTROLNYCH!";
    } else if (v->alarmActive) {
        statusBg = (Color){185, 35, 35, 255};
        statusTxt = "ALARM KRYTYCZNY: SCRAM AKTYWNY! (ZAGROZENIE RDZENIA)";
    } else if (v->warningActive) {
        statusBg = (Color){195, 130, 20, 255};
        statusTxt = "OSTRZEZENIE (WARNING): PRZEKROCZONO PROG OSTRZEGAWCZY!";
    } else if (v->xenonPhase == 1) {
        statusBg = (Color){95, 65, 150, 255};
        statusTxt = "TEST CZARNOBYL (FAZA 1): ZATRUCIE KSENONOWE - SPADEK REAKTYWNOSCI";
    } else if (v->xenonPhase == 2) {
        statusBg = (Color){175, 75, 25, 255};
        statusTxt = "TEST CZARNOBYL (FAZA 2): WYPALENIE KSENONU - GWALTOWNY SKOK MOCY!";
    }

    DrawRectangle(24, 52, 976, 38, statusBg);
    DrawText(statusTxt, 38, 62, 18, WHITE);

    DrawRectangleLines(24, 108, 470, 410, DARKGRAY);
    DrawText("SCHEMAT OBIEGU PIERWOTNEGO I WTORNEGO", 40, 120, 16, LIGHTGRAY);

    float tempNorm = (v->coreTemp - 280.0f) / (330.0f - 280.0f);
    if (tempNorm < 0.0f) tempNorm = 0.0f;
    if (tempNorm > 1.0f) tempNorm = 1.0f;
    Color coreColor = (Color){
        (unsigned char)(60 + 195 * tempNorm),
        (unsigned char)(140 * (1.0f - tempNorm)),
        (unsigned char)(220 * (1.0f - tempNorm)),
        255
    };

    DrawRectangleRounded((Rectangle){65, 180, 130, 210}, 0.25f, 8, coreColor);
    DrawRectangleRoundedLines((Rectangle){65, 180, 130, 210}, 0.25f, 8, RAYWHITE);
    DrawText("RDZEN PWR", 86, 355, 15, WHITE);

    float rodRatio = v->controlRodPositionPct / 100.0f;
    if (rodRatio < 0.0f) rodRatio = 0.0f;
    if (rodRatio > 1.0f) rodRatio = 1.0f;

    bool rodsMoving = fabsf(v->targetRodPositionPct - v->controlRodPositionPct) > 0.5f;
    Color rodFill = (v->controlRodPositionPct >= 99.0f) ? RED : (rodsMoving ? GOLD : DARKGRAY);
    int rodDepth = 25 + (int)(rodRatio * 115.0f);

    for (int i = 0; i < 4; i++) {
        int rx = 86 + i * 25;
        DrawRectangle(rx, 150, 10, rodDepth, rodFill);
        DrawRectangleLines(rx, 150, 10, rodDepth, LIGHTGRAY);
    }

    char rodLbl[32];
    snprintf(rodLbl, sizeof(rodLbl), "PRETY: %.0f%%%s",
             v->controlRodPositionPct, rodsMoving ? " (RUCH)" : "");
    DrawText(rodLbl, 65, 396, 14, rodsMoving ? GOLD : LIGHTGRAY);

    Color pipeHot = v->coolingOn ? ORANGE : RED;
    DrawRectangle(195, 220, 75, 14, pipeHot);
    DrawRectangle(270, 185, 80, 190, (Color){50, 75, 110, 255});
    DrawRectangleLines(270, 185, 80, 190, SKYBLUE);
    DrawText("WYTW.", 284, 260, 14, WHITE);
    DrawText("PARY", 288, 278, 14, WHITE);

    DrawRectangle(195, 345, 75, 14, v->coolingOn ? BLUE : DARKGRAY);
    DrawCircle(232, 352, 18, v->coolingOn ? SKYBLUE : DARKGRAY);
    DrawText(v->coolingOn ? "P:ON" : "P:OFF", 213, 345, 13, BLACK);

    DrawRectangle(350, 215, 45, 12, v->turbineOn ? LIGHTGRAY : DARKGRAY);
    DrawRectangle(395, 195, 75, 55, v->turbineOn ? (Color){70, 130, 180, 255} : DARKGRAY);
    DrawText("TURBINA", 401, 215, 13, WHITE);

    DrawRectangle(432, 250, 12, 35, GRAY);
    DrawRectangle(395, 285, 75, 55, v->genOn ? (Color){46, 139, 87, 255} : DARKGRAY);
    DrawText("GEN MW", 404, 305, 13, WHITE);

    DrawRectangleLines(515, 108, 485, 410, DARKGRAY);
    DrawText("TELEMETRIA CZUJNIKOW", 535, 120, 16, LIGHTGRAY);

    Color tempCol = (v->coreTemp >= 320.0f) ? RED : (v->coreTemp >= 310.0f ? ORANGE : GREEN);
    Color pressCol = (v->primaryPressure >= 16.0f) ? RED : (v->primaryPressure >= 15.7f ? ORANGE : SKYBLUE);

    DrawGaugeBar(535, 175, 445, 24, "Temperatura rdzenia", v->coreTemp, 260.0f, 340.0f, "C", tempCol);
    DrawGaugeBar(535, 240, 445, 24, "Cisnienie pierwotne", v->primaryPressure, 14.0f, 17.0f, "MPa", pressCol);
    DrawGaugeBar(535, 305, 445, 24, "Przeplyw chlodziwa", v->coolantFlow, 0.0f, 110.0f, "%", BLUE);
    DrawGaugeBar(535, 370, 445, 24, "Obroty turbiny", v->turbineRpm, 0.0f, 3600.0f, "RPM", GOLD);
    DrawGaugeBar(535, 435, 445, 24, "Moc generatora", v->genPowerMW, 0.0f, 1200.0f, "MW", LIME);

    char rtStatsLine1[96];
    char rtStatsLine2[96];
    snprintf(rtStatsLine1, sizeof(rtStatsLine1),
             "Probki: %u   |   Utracone: %u   |   Alarmy SCRAM: %u",
             v->generatedCount, v->queueDroppedCount, v->alarmCount);
    snprintf(rtStatsLine2, sizeof(rtStatsLine2),
             "Latencja alarmu: %.3f ms   |   Max Jitter: %.3f ms",
             v->lastAlarmLatencyMs, v->maxJitterMs);

    DrawText(rtStatsLine1, 535, 474, 14, LIGHTGRAY);
    DrawText(rtStatsLine2, 535, 493, 14, SKYBLUE);

    DrawHistoryGraph(24, 532, 470, 155,
                     "TEMPERATURA RDZENIA (WARN 310C / SCRAM 320C)",
                     s_tempHist, s_histCount,
                     270.0f, 335.0f, 310.0f, 320.0f,
                     ORANGE, "C");

    DrawHistoryGraph(515, 532, 485, 155,
                     "MOC GENERATORA (TEST CZARNOBYL)",
                     s_powerHist, s_histCount,
                     0.0f, 1300.0f, -1.0f, -1.0f,
                     LIME, "MW");

    if (DrawActionButton((Rectangle){24, 704, 195, 56}, "[C] CHLODZENIE", (Color){45, 95, 155, 255})) {
        *outClickedKey = 'c';
    }
    if (DrawActionButton((Rectangle){231, 704, 195, 56}, "[R] RESET SCRAM", (Color){45, 135, 85, 255})) {
        *outClickedKey = 'r';
    }
    if (DrawActionButton((Rectangle){438, 704, 215, 56}, "[X] TEST CZARNOBYL", (Color){130, 75, 165, 255})) {
        *outClickedKey = 'x';
    }
    if (DrawActionButton((Rectangle){665, 704, 175, 56}, "[F] AWARIA", (Color){175, 95, 35, 255})) {
        *outClickedKey = 'f';
    }
    if (DrawActionButton((Rectangle){852, 704, 148, 56}, "[Q] ZAKONCZ", (Color){175, 40, 45, 255})) {
        *outClickedKey = -1;
    }

    EndDrawing();
}