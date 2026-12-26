#pragma once

#include <ArduinoJson.h>
#include <cmath>
#include <stdint.h>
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
    bool has_bed_power = false;
    double bed_power = 0;
    bool has_nozzle = false;
    double nozzle_temperature = 0;
    double nozzle_target = 0;
    bool has_nozzle_power = false;
    double nozzle_power = 0;
    bool has_elapsed = false;
    unsigned long elapsed_seconds = 0;
    bool has_speed = false;
    double speed_factor = 0;
    bool has_feedrate = false;
    double feedrate = 0;
    std::string active_tool;
    std::string message;
    bool details_available = false;
    bool has_layer = false;
    int current_layer = 0;
    int total_layers = 0;
};

inline bool jsonNumber(JsonVariantConst value, double &out) {
    if (value.isNull() || value.is<bool>() || !value.is<double>()) return false;
    out = value.as<double>();
    return std::isfinite(out);
}

inline bool printerDataStale(bool online, uint32_t now, uint32_t sampledAt) {
    return online && uint32_t(now - sampledAt) > 30000;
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
    if (stats["message"].is<const char *>()) next.message = stats["message"].as<const char *>();
    if (next.message.empty() && next.klipper_state != "ready" &&
        root["webhooks"]["state_message"].is<const char *>()) {
        next.message = root["webhooks"]["state_message"].as<const char *>();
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
    double totalDuration;
    if (jsonNumber(stats["total_duration"], totalDuration) && totalDuration >= 0 && totalDuration <= 315360000) {
        next.has_elapsed = true;
        next.elapsed_seconds = static_cast<unsigned long>(totalDuration);
    }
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
        jsonNumber(root["heater_bed"]["target"], target) &&
        temperature >= -273 && temperature <= 9999 && target >= 0 && target <= 9999) {
        next.has_bed = true;
        next.bed_temperature = temperature;
        next.bed_target = target;
    }
    if (jsonNumber(root["heater_bed"]["power"], next.bed_power) &&
        next.bed_power >= 0 && next.bed_power <= 1) next.has_bed_power = true;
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

inline bool knownExtruder(const std::string &name) {
    return name == "extruder" || name == "extruder1" ||
           name == "extruder2" || name == "extruder3";
}

inline std::string buildOptionalQuery(JsonDocument &document) {
    JsonArrayConst objects = document["result"]["objects"].as<JsonArrayConst>();
    if (objects.isNull()) return "";
    std::string query;
    for (JsonVariantConst value : objects) {
        if (!value.is<const char *>()) continue;
        std::string name = value.as<const char *>();
        std::string item;
        if (name == "toolhead") item = "toolhead=extruder";
        else if (name == "gcode_move") item = "gcode_move=speed,speed_factor";
        else if (name == "display_status") item = "display_status=message";
        else if (knownExtruder(name)) item = name + "=temperature,target,power";
        if (!item.empty()) {
            if (!query.empty()) query += "&";
            query += item;
        }
    }
    return query.empty() ? "" : "/printer/objects/query?" + query;
}

inline bool parseOptionalStatus(JsonDocument &document, PrinterStatus &out) {
    out.details_available = false;
    out.has_speed = false;
    out.has_feedrate = false;
    out.active_tool.clear();
    out.has_nozzle = false;
    out.has_nozzle_power = false;
    JsonObjectConst root = document["result"]["status"].as<JsonObjectConst>();
    if (root.isNull()) return false;
    out.details_available = true;
    double factor;
    if (jsonNumber(root["gcode_move"]["speed_factor"], factor) && factor >= 0 && factor <= 10) {
        out.has_speed = true;
        out.speed_factor = factor;
    }
    double feedrate;
    if (jsonNumber(root["gcode_move"]["speed"], feedrate) && feedrate >= 0 && feedrate <= 6000000) {
        out.has_feedrate = true;
        out.feedrate = feedrate;
    }
    if (root["toolhead"]["extruder"].is<const char *>()) {
        std::string name = root["toolhead"]["extruder"].as<const char *>();
        if (knownExtruder(name)) {
            out.active_tool = name;
            JsonObjectConst nozzle = root[name.c_str()].as<JsonObjectConst>();
            double temperature, target, power;
            if (jsonNumber(nozzle["temperature"], temperature) && jsonNumber(nozzle["target"], target) &&
                temperature >= -273 && temperature <= 9999 && target >= 0 && target <= 9999) {
                out.has_nozzle = true;
                out.nozzle_temperature = temperature;
                out.nozzle_target = target;
            }
            if (jsonNumber(nozzle["power"], power) && power >= 0 && power <= 1) {
                out.has_nozzle_power = true;
                out.nozzle_power = power;
            }
        }
    }
    if (out.message.empty() && root["display_status"]["message"].is<const char *>()) {
        out.message = root["display_status"]["message"].as<const char *>();
    }
    return true;
}
