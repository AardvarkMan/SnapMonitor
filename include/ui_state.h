#pragma once

struct UiState {
    unsigned int screen = 0;
    void next() { screen = (screen + 1) % 12; }
    void home() { screen = 0; }
};
