#pragma once

#include <cstring>
#include <stdint.h>
#include <string>

enum class PrinterAlert { None, Offline, Paused, Error, Complete, Starting };

inline PrinterAlert printerAlert(bool online, const std::string &state, const std::string &klipper) {
    if (!online) return PrinterAlert::Offline;
    if (state == "error" || klipper == "error" || klipper == "shutdown") return PrinterAlert::Error;
    if (!klipper.empty() && klipper != "ready") return PrinterAlert::Starting;
    if (state == "paused") return PrinterAlert::Paused;
    if (state == "complete") return PrinterAlert::Complete;
    return PrinterAlert::None;
}

struct FinishTime {
    bool available = false;
    unsigned int hour = 0;
    unsigned int minute = 0;
    unsigned int days = 0;
};

inline FinishTime estimateFinishUtc(const char *date, bool printing,
                                    bool hasRemaining, unsigned long remaining) {
    FinishTime result;
    if (!date || !printing || !hasRemaining || remaining > 31536000) return result;
    if (std::strlen(date) != 29 || date[3] != ',' || date[4] != ' ' ||
        date[7] != ' ' || date[11] != ' ' || date[16] != ' ' ||
        date[19] != ':' || date[22] != ':' || date[25] != ' ' ||
        std::strcmp(date + 26, "GMT") != 0) return result;
    const int digits[] = {5, 6, 12, 13, 14, 15, 17, 18, 20, 21, 23, 24};
    for (int i : digits) if (date[i] < '0' || date[i] > '9') return result;
    int day = (date[5] - '0') * 10 + date[6] - '0';
    int year = (date[12] - '0') * 1000 + (date[13] - '0') * 100 +
               (date[14] - '0') * 10 + date[15] - '0';
    int hour = (date[17] - '0') * 10 + date[18] - '0';
    int minute = (date[20] - '0') * 10 + date[21] - '0';
    int second = (date[23] - '0') * 10 + date[24] - '0';
    if (year < 2020 || year > 2099 ||
        hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
        return result;
    static const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    static const int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int m = 0;
    while (m < 12 && std::strncmp(date + 8, months[m], 3) != 0) ++m;
    if (m == 12) return result;
    int maxDay = lengths[m] + (m == 1 && year % 4 == 0 ? 1 : 0);
    if (day < 1 || day > maxDay) return result;
    uint32_t finish = uint32_t(hour * 3600 + minute * 60 + second) + uint32_t(remaining);
    result.available = true;
    result.days = finish / 86400;
    result.hour = (finish % 86400) / 3600;
    result.minute = (finish % 3600) / 60;
    return result;
}

struct TemperatureSample {
    uint32_t at = 0;
    float nozzle = 0;
    float bed = 0;
    bool hasNozzle = false;
    bool hasBed = false;
};

struct TemperatureHistory {
    static constexpr unsigned int capacity = 48;
    TemperatureSample samples[capacity];
    unsigned int start = 0;
    unsigned int count = 0;
    int nozzleTool = -1;

    void clear() { start = count = 0; nozzleTool = -1; }
    const TemperatureSample &at(unsigned int i) const { return samples[(start + i) % capacity]; }

    void add(uint32_t now, int tool, bool hasNozzle, float nozzle, bool hasBed, float bed) {
        if (count && uint32_t(now - at(count - 1).at) > 30000) clear();
        if (tool != nozzleTool) {
            for (unsigned int i = 0; i < count; ++i)
                samples[(start + i) % capacity].hasNozzle = false;
            nozzleTool = tool;
        }
        while (count && uint32_t(now - at(0).at) > 300000) {
            start = (start + 1) % capacity;
            --count;
        }
        if (count == capacity) {
            start = (start + 1) % capacity;
            --count;
        }
        TemperatureSample &sample = samples[(start + count++) % capacity];
        sample.at = now;
        sample.nozzle = nozzle;
        sample.bed = bed;
        sample.hasNozzle = hasNozzle && tool >= 0;
        sample.hasBed = hasBed;
    }
};

enum class IdleDisplay { Awake, Dim, Screensaver, Asleep };

inline IdleDisplay idleDisplay(bool eligible, uint32_t now, uint32_t lastInput) {
    if (!eligible) return IdleDisplay::Awake;
    uint32_t idle = now - lastInput;
    if (idle >= 180000) return IdleDisplay::Screensaver;
    if (idle >= 60000) return IdleDisplay::Dim;
    return IdleDisplay::Awake;
}

inline bool sleepEligible(bool online, bool setup, const std::string &state,
                          const std::string &klipper, int exceptions) {
    return online && !setup && (klipper.empty() || klipper == "ready") && exceptions <= 0 &&
        (state == "standby" || state == "complete" || state == "cancelled");
}

class IdleSleep {
public:
    bool update(bool eligible, bool buttonDown, uint32_t now) {
        if (!eligible) {
            tracking = reached = awakeOverride = asleep = false;
            return false;
        }
        if (!tracking) {
            tracking = true;
            idleSince = now;
        }
        // Latch the timeout so an extended idle survives millis() rollover.
        if (!reached && uint32_t(now - idleSince) >= 3600000) reached = true;
        if (asleep && buttonDown) awakeOverride = true;
        if (awakeOverride) {
            if (buttonDown) lastWakeInput = now;
            else if (uint32_t(now - lastWakeInput) >= 60000) awakeOverride = false;
        }
        asleep = reached && !awakeOverride;
        return asleep;
    }

private:
    uint32_t idleSince = 0;
    uint32_t lastWakeInput = 0;
    bool tracking = false;
    bool reached = false;
    bool awakeOverride = false;
    bool asleep = false;
};
