#pragma once

#include <Arduino.h>
#include "zs040.h"

namespace ui {

void init();
void drawHomeScreen(TargetRole role, const String& savedSlaveMac);
void drawWiringScreen();
void drawRunningHeader(TargetRole role);
void drawRunningStep(int stepIndex, const char* label, StepState state);
void drawResultScreen(const ConfigResult& result, const String& savedSlaveMac);

}  // namespace ui
