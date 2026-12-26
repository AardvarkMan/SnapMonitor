#pragma once

#include <Arduino_GFX_Library.h>
#include "monitor.h"
#include "ui_state.h"

void renderMonitor(Arduino_GFX &display, const UiState &ui, const MonitorSnapshot &snapshot,
                   bool wifiConnected, int wifiRssi, const String &ipAddress);

void renderScreensaver(Arduino_GFX &display, uint32_t now);
