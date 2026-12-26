#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "settings.h"
#include "status.h"

struct MonitorSnapshot {
    PrinterStatus printer;
    bool online = false;
    std::string connection = "Waiting for printer";
    std::string lastMessage;
    std::string previousMessage;
    uint32_t sampledAt = 0;
};

class Monitor {
public:
    bool start(const Settings &settings);
    bool read(MonitorSnapshot &out, uint32_t &sequence);

private:
    Settings settings;
    SemaphoreHandle_t mutex = nullptr;
    MonitorSnapshot snapshot;
    uint32_t sequence = 0;
    static void taskEntry(void *arg);
    void run();
};
