#pragma once

#include "status.h"

struct UiState {
    unsigned int screen = 0;
    void next() { screen = (screen + 1) % 12; }
    void home() { screen = 0; }
    void observeStatus(bool online, const PrinterStatus &status) {
        if (!online) return;
        if (status.state != "complete") completionSeen = false;
        else if (confirmedPrintComplete(status) && !completionSeen) {
            home();
            completionSeen = true;
        }
    }

private:
    bool completionSeen = false;
};
