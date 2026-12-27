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
    bool has_print_duration = false;
    unsigned long print_seconds = 0;
    bool has_filament_used = false;
    double filament_used_mm = 0;
    bool has_speed = false;
    double speed_factor = 0;
    bool has_feedrate = false;
    double feedrate = 0;
    int tool_index = -1;
    bool tool_physically_active = false;
    std::string filament_color;
    std::string filament_colors[4];
    std::string message;
    bool details_available = false;
    bool has_layer = false;
    int current_layer = 0;
    int total_layers = 0;
};

inline bool confirmedPrintComplete(const PrinterStatus &status) {
    return status.state == "complete" &&
        (status.klipper_state.empty() || status.klipper_state == "ready");
}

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
    double progress = 0;
    if (confirmedPrintComplete(next)) {
        next.has_progress = true;
        next.progress = 1;
    } else if (active &&
        jsonNumber(root["virtual_sdcard"]["progress"], progress) &&
        progress >= 0 && progress <= 1) {
        next.has_progress = true;
        next.progress = progress;
    }

    double printDuration;
    double totalDuration;
    if (jsonNumber(stats["total_duration"], totalDuration) && totalDuration >= 0 && totalDuration <= 315360000) {
        next.has_elapsed = true;
        next.elapsed_seconds = static_cast<unsigned long>(totalDuration);
    }
    bool hasPrintDurationValue = jsonNumber(stats["print_duration"], printDuration);
    if (hasPrintDurationValue && printDuration >= 0 && printDuration <= 315360000) {
        next.has_print_duration = true;
        next.print_seconds = static_cast<unsigned long>(printDuration);
    }
    if (jsonNumber(stats["filament_used"], next.filament_used_mm) &&
        next.filament_used_mm >= 0 && next.filament_used_mm <= 1000000000) {
        next.has_filament_used = true;
    }
    if (active && next.has_progress && progress >= 0.01 && progress < 1 &&
        hasPrintDurationValue && printDuration >= 60) {
        double remaining = printDuration * (1.0 - progress) / progress;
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

inline std::string buildOptionalQuery(JsonDocument &document, bool &hasFilamentConfig) {
    hasFilamentConfig = false;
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
        else if (knownExtruder(name)) item = name;
        else if (name == "print_task_config") hasFilamentConfig = true;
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
    out.tool_index = -1;
    out.tool_physically_active = false;
    out.filament_color.clear();
    for (std::string &color : out.filament_colors) color.clear();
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
            JsonObjectConst nozzle = root[name.c_str()].as<JsonObjectConst>();
            JsonVariantConst physical = nozzle["real_extruder_stats"];
            bool identityAvailable = true;
            if (!physical.isNull()) {
                JsonArrayConst status = physical.as<JsonArrayConst>();
                identityAvailable = !status.isNull() && status.size() >= 2 &&
                    status[0].is<const char *>() && status[1].is<int>() &&
                    !status[1].is<bool>() && status[1].as<int>() == 0;
                if (identityAvailable) {
                    name = status[0].as<const char *>();
                    identityAvailable = knownExtruder(name);
                    nozzle = root[name.c_str()].as<JsonObjectConst>();
                    out.tool_physically_active = identityAvailable;
                }
            }
            JsonVariantConst index = nozzle["extruder_index"];
            if (identityAvailable && index.is<int>() && !index.is<bool>() &&
                index.as<int>() >= 0 && index.as<int>() < 4) {
                out.tool_index = index.as<int>();
            } else {
                out.tool_physically_active = false;
            }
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

inline void parseFilamentConfig(JsonDocument &document, PrinterStatus &out) {
    out.filament_color.clear();
    JsonObjectConst config = document["result"]["status"]["print_task_config"].as<JsonObjectConst>();
    for (int i = 0; i < 4; ++i) {
        out.filament_colors[i].clear();
        JsonVariantConst exists = config["filament_exist"][i];
        JsonVariantConst material = config["filament_type"][i];
        JsonVariantConst color = config["filament_color_rgba"][i];
        if (!exists.is<bool>() || !exists.as<bool>() || !material.is<const char *>() ||
            !color.is<const char *>()) continue;
        std::string type = material.as<const char *>();
        std::string rgba = color.as<const char *>();
        if (type.empty() || type == "NONE" || (rgba.size() != 6 && rgba.size() != 8)) continue;
        bool valid = true;
        for (char c : rgba) {
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                  (c >= 'A' && c <= 'F'))) valid = false;
        }
        if (valid) out.filament_colors[i] = "#" + rgba.substr(0, 6);
    }
    if (out.tool_index >= 0 && out.tool_index < 4)
        out.filament_color = out.filament_colors[out.tool_index];
}
