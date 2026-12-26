#pragma once

#include <stdint.h>

inline bool autoSetupDue(bool configured, bool active, bool attempted,
                         uint32_t now, uint32_t disconnectedAt) {
    return configured && !active && !attempted && uint32_t(now - disconnectedAt) >= 30000;
}

inline bool setupExpired(bool active, uint32_t now, uint32_t startedAt) {
    return active && uint32_t(now - startedAt) >= 600000;
}
