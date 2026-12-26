#pragma once

#include <ArduinoJson.h>
#include <cmath>
#include <string>

struct PrinterStatus {
    std::string state;
    std::string filename;
    std::string klipper_state;
    bool has_progress = false;
    double progress = 0;
    bool has_remaining = false;
    unsigned long remaining_seconds = 0;
    bool has_bed = false;
    double bed_temperature = 0;
    double bed_target = 0;
    bool has_layer = false;
    int current_layer = 0;
    int total_layers = 0;
};

inline bool jsonNumber(JsonVariantConst value, double &out) {
    if (value.isNull() || value.is<bool>() || !value.is<double>()) return false;
    out = value.as<double>();
    return std::isfinite(out);
}

inline bool parseStatus(JsonDocument &document, PrinterStatus &out) {
    JsonObjectConst root = document["result"]["status"].as<JsonObjectConst>();
    JsonObjectConst stats = root["print_stats"].as<JsonObjectConst>();
    if (root.isNull() || stats.isNull() || !stats["state"].is<const char *>()) return false;

    PrinterStatus next;
    next.state = stats["state"].as<const char *>();
    if (next.state.empty()) return false;
    if (stats["filename"].is<const char *>()) next.filename = stats["filename"].as<const char *>();
    if (root["webhooks"]["state"].is<const char *>()) {
        next.klipper_state = root["webhooks"]["state"].as<const char *>();
    }

    const bool active = next.state == "printing" || next.state == "paused";
    double progress;
    if ((active || next.state == "complete") &&
        jsonNumber(root["virtual_sdcard"]["progress"], progress) &&
        progress >= 0 && progress <= 1) {
        next.has_progress = true;
        next.progress = progress;
    }

    double elapsed;
    if (active && next.has_progress && progress >= 0.01 && progress < 1 &&
        jsonNumber(stats["print_duration"], elapsed) && elapsed >= 60) {
        double remaining = elapsed * (1.0 - progress) / progress;
        // Avoid overflow and nonsensical estimates above one year.
        if (std::isfinite(remaining) && remaining <= 31536000) {
            next.has_remaining = true;
            next.remaining_seconds = static_cast<unsigned long>(remaining);
        }
    }

    double temperature, target;
    if (jsonNumber(root["heater_bed"]["temperature"], temperature) &&
        jsonNumber(root["heater_bed"]["target"], target)) {
        next.has_bed = true;
        next.bed_temperature = temperature;
        next.bed_target = target;
    }
    int current = stats["info"]["current_layer"] | 0;
    int total = stats["info"]["total_layer"] | 0;
    if (active && current > 0 && total > 0 && current <= total) {
        next.has_layer = true;
        next.current_layer = current;
        next.total_layers = total;
    }
    out = next;
    return true;
}
