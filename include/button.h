#pragma once
#include <stdint.h>

enum class ButtonEvent { None, Short, Long };

class Button {
public:
    explicit Button(uint32_t holdMs = 0) : holdMs(holdMs) {}

    ButtonEvent update(bool pressed, uint32_t now) {
        if (pressed != raw) {
            raw = pressed;
            changedAt = now;
        }
        if (raw != stable && uint32_t(now - changedAt) >= 40) {
            stable = raw;
            if (stable) {
                pressedAt = now;
                longSent = false;
            } else if (!longSent) {
                return ButtonEvent::Short;
            }
        }
        if (stable && holdMs && !longSent && uint32_t(now - pressedAt) >= holdMs) {
            longSent = true;
            return ButtonEvent::Long;
        }
        return ButtonEvent::None;
    }

private:
    uint32_t holdMs;
    uint32_t changedAt = 0;
    uint32_t pressedAt = 0;
    bool raw = false;
    bool stable = false;
    bool longSent = false;
};
