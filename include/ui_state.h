#pragma once

struct UiState {
    unsigned int screen = 0;
    bool large = false;
    void next() { screen = (screen + 1) % 4; }
    void toggleSize() { large = !large; }
};
