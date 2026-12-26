#pragma once

#include "status.h"
#include <cstdio>
#include <cstring>

struct ToolDetails {
    int sensor = -1;
    int feeder = -1;
    int automatic = -1;
    std::string feederError;
    std::string vendor;
    std::string material;
    bool hasTemperature = false;
    bool hasTarget = false;
    double temperature = 0;
    double target = 0;
    int switches = -1;
    int errors = -1;
};

struct ExceptionDetails {
    int id = -1;
    int index = -1;
    int code = -1;
    int level = -1;
    std::string message;
};

struct AdvancedStatus {
    ToolDetails tools[4];
    bool hasChamber = false;
    double chamber = 0;
    bool hasPartFan = false;
    double partFan = 0;
    bool hasChamberFan = false;
    double chamberFan = 0;
    bool hasUsed = false;
    double usedMm = 0;
    int ai = -1;
    int aiChecks[4] = {-1, -1, -1, -1};
    std::string aiSensitivity[4];
    int exceptionCount = -1;
    ExceptionDetails exceptions[2];
    int map[32];
    unsigned int mapCount = 0;
};

struct JobMetadata {
    bool hasEstimatedTime = false;
    unsigned long estimatedTime = 0;
    bool hasTotalMm = false;
    double totalMm = 0;
    double weights[32] = {};
    unsigned int weightCount = 0;
    std::string thumbnailPath;
    int thumbnailSize = 0;
    double modified = 0;
};

inline int booleanState(JsonVariantConst value) {
    return value.is<bool>() ? (value.as<bool>() ? 1 : 0) : -1;
}

inline int nonnegativeInt(JsonVariantConst value) {
    return value.is<int>() && !value.is<bool>() && value.as<int>() >= 0
        ? value.as<int>() : -1;
}

inline std::string reportedText(JsonVariantConst value, size_t max = 80) {
    if (!value.is<const char *>()) return "";
    std::string text = value.as<const char *>();
    if (text == "NONE") return "";
    return text.substr(0, max);
}

inline std::string buildAdvancedQuery(JsonDocument &document) {
    JsonArrayConst objects = document["result"]["objects"].as<JsonArrayConst>();
    if (objects.isNull()) return "";
    const char *names[] = {"print_stats", "print_task_config", "extruder", "extruder1",
        "extruder2", "extruder3", "filament_motion_sensor e0_filament",
        "filament_motion_sensor e1_filament", "filament_motion_sensor e2_filament",
        "filament_motion_sensor e3_filament", "filament_feed left", "filament_feed right",
        "temperature_sensor cavity", "fan", "fan_generic cavity_fan", "defect_detection",
        "exception_manager"};
    std::string result;
    for (JsonVariantConst value : objects) {
        if (!value.is<const char *>()) continue;
        std::string name = value.as<const char *>();
        bool known = false;
        for (const char *candidate : names) if (name == candidate) { known = true; break; }
        if (!known) continue;
        if (!result.empty()) result += "&";
        for (char c : name) result += c == ' ' ? "%20" : std::string(1, c);
    }
    return result.empty() ? "" : "/printer/objects/query?" + result;
}

inline bool parseAdvancedStatus(JsonDocument &document, AdvancedStatus &out) {
    out = AdvancedStatus{};
    JsonObjectConst root = document["result"]["status"].as<JsonObjectConst>();
    if (root.isNull()) return false;
    JsonObjectConst config = root["print_task_config"];
    JsonArrayConst mapping = config["extruder_map_table"].as<JsonArrayConst>();
    if (!mapping.isNull() && mapping.size() <= 32) {
        bool valid = true;
        for (JsonVariantConst item : mapping) {
            int value = nonnegativeInt(item);
            if (value < 0 || value > 3) { valid = false; break; }
            out.map[out.mapCount++] = value;
        }
        if (!valid) out.mapCount = 0;
    }
    for (int i = 0; i < 4; ++i) {
        ToolDetails &tool = out.tools[i];
        char name[48];
        std::snprintf(name, sizeof(name), "filament_motion_sensor e%d_filament", i);
        JsonObjectConst sensor = root[name];
        int enabled = booleanState(sensor["enabled"]);
        int present = booleanState(sensor["filament_detected"]);
        if (enabled == 0) tool.sensor = 2;
        else if (enabled == 1) tool.sensor = present;
        tool.vendor = reportedText(config["filament_vendor"][i], 32);
        tool.material = reportedText(config["filament_type"][i], 24);
        std::snprintf(name, sizeof(name), "extruder%d", i);
        JsonObjectConst feed = root[i < 2 ? "filament_feed left" : "filament_feed right"][name];
        tool.feeder = booleanState(feed["module_exist"]);
        tool.automatic = booleanState(feed["disable_auto"]);
        tool.feederError = reportedText(feed["channel_error"], 32);
        std::snprintf(name, sizeof(name), i == 0 ? "extruder" : "extruder%d", i);
        JsonObjectConst nozzle = root[name];
        if (nonnegativeInt(nozzle["extruder_index"]) == i) {
            tool.switches = nonnegativeInt(nozzle["switch_count"]);
            tool.errors = nonnegativeInt(nozzle["error_count"]);
            tool.hasTemperature = jsonNumber(nozzle["temperature"], tool.temperature) &&
                tool.temperature >= -273 && tool.temperature <= 9999;
            tool.hasTarget = jsonNumber(nozzle["target"], tool.target) &&
                tool.target >= 0 && tool.target <= 9999;
        }
    }
    out.hasChamber = jsonNumber(root["temperature_sensor cavity"]["temperature"], out.chamber) &&
        out.chamber >= -273 && out.chamber <= 9999;
    out.hasPartFan = jsonNumber(root["fan"]["speed"], out.partFan) &&
        out.partFan >= 0 && out.partFan <= 1;
    out.hasChamberFan = jsonNumber(root["fan_generic cavity_fan"]["speed"], out.chamberFan) &&
        out.chamberFan >= 0 && out.chamberFan <= 1;
    out.hasUsed = jsonNumber(root["print_stats"]["filament_used"], out.usedMm) &&
        out.usedMm >= 0 && out.usedMm <= 1000000000;
    JsonObjectConst ai = root["defect_detection"];
    out.ai = booleanState(ai["main_enable"]);
    const char *checks[] = {"clean_bed", "noodle", "nozzle", "wraphead"};
    for (int i = 0; i < 4; ++i) {
        out.aiChecks[i] = booleanState(ai[checks[i]]["enable"]);
        out.aiSensitivity[i] = reportedText(ai[checks[i]]["sensitivity"], 12);
    }
    JsonArrayConst exceptions = root["exception_manager"]["exceptions"].as<JsonArrayConst>();
    if (!exceptions.isNull()) {
        out.exceptionCount = int(exceptions.size());
        for (int i = 0; i < 2 && i < out.exceptionCount; ++i) {
            JsonObjectConst entry = exceptions[i];
            out.exceptions[i].id = nonnegativeInt(entry["id"]);
            out.exceptions[i].index = nonnegativeInt(entry["index"]);
            out.exceptions[i].code = nonnegativeInt(entry["code"]);
            out.exceptions[i].level = nonnegativeInt(entry["level"]);
            out.exceptions[i].message = reportedText(entry["message"], 90);
        }
    }
    return true;
}

inline bool safeRelativePath(const std::string &path) {
    if (path.empty() || path.size() > 512 || path.front() == '/' || path.back() == '/') return false;
    std::string part;
    for (unsigned char c : path) {
        if (c < 32 || c == 127 || c == '\\') return false;
        if (c == '/') {
            if (part.empty() || part == "." || part == "..") return false;
            part.clear();
        } else part += char(c);
    }
    return !part.empty() && part != "." && part != "..";
}

inline std::string urlEncode(const std::string &value, bool keepSlashes) {
    const char *hex = "0123456789ABCDEF";
    std::string result;
    for (unsigned char c : value) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~' ||
            (keepSlashes && c == '/')) result += char(c);
        else { result += '%'; result += hex[c >> 4]; result += hex[c & 15]; }
    }
    return result;
}

inline bool validThumbnailPng(const uint8_t *bytes, size_t size) {
    static const uint8_t signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (!bytes || size < 45 || std::memcmp(bytes, signature, sizeof(signature)) != 0) return false;
    size_t pos = 8;
    bool first = true, idat = false;
    while (pos + 12 <= size) {
        uint32_t length = (uint32_t(bytes[pos]) << 24) | (uint32_t(bytes[pos + 1]) << 16) |
                          (uint32_t(bytes[pos + 2]) << 8) | uint32_t(bytes[pos + 3]);
        if (length > size - pos - 12) return false;
        const uint8_t *type = bytes + pos + 4;
        if (first) {
            if (length != 13 || std::memcmp(type, "IHDR", 4) != 0 ||
                bytes[pos + 8] || bytes[pos + 9] || bytes[pos + 10] || bytes[pos + 11] != 96 ||
                bytes[pos + 12] || bytes[pos + 13] || bytes[pos + 14] || bytes[pos + 15] != 96 ||
                bytes[pos + 16] != 8 || (bytes[pos + 17] != 2 && bytes[pos + 17] != 6) ||
                bytes[pos + 18] || bytes[pos + 19] || bytes[pos + 20]) return false;
            first = false;
        } else if (std::memcmp(type, "IHDR", 4) == 0) {
            return false;
        }
        if (std::memcmp(type, "PLTE", 4) == 0 || std::memcmp(type, "tRNS", 4) == 0) return false;
        if (std::memcmp(type, "IDAT", 4) == 0 && length) idat = true;
        if (std::memcmp(type, "IEND", 4) == 0)
            return idat && length == 0 && pos + 12 == size;
        pos += size_t(length) + 12;
    }
    return false;
}

inline bool parseJobMetadata(JsonDocument &document, const std::string &filename, JobMetadata &out) {
    out = JobMetadata{};
    JsonObjectConst root = document["result"];
    if (root.isNull() || !root["filename"].is<const char *>() ||
        filename != root["filename"].as<const char *>()) return false;
    double value;
    if (jsonNumber(root["estimated_time"], value) && value >= 0 && value <= 31536000) {
        out.hasEstimatedTime = true;
        out.estimatedTime = static_cast<unsigned long>(value);
    }
    if (jsonNumber(root["filament_total"], value) && value >= 0 && value <= 1000000000) {
        out.hasTotalMm = true;
        out.totalMm = value;
    }
    JsonArrayConst weights = root["filament_weight"].as<JsonArrayConst>();
    if (!weights.isNull() && weights.size() <= 32) {
        for (JsonVariantConst item : weights) {
            if (!jsonNumber(item, value) || value < 0 || value > 1000000) {
                out.weightCount = 0;
                break;
            }
            out.weights[out.weightCount++] = value;
        }
    }
    if (jsonNumber(root["modified"], value) && value >= 0) out.modified = value;
    for (JsonObjectConst image : root["thumbnails"].as<JsonArrayConst>()) {
        int width = nonnegativeInt(image["width"]);
        int height = nonnegativeInt(image["height"]);
        int size = nonnegativeInt(image["size"]);
        std::string path = image["relative_path"].is<const char *>()
            ? image["relative_path"].as<const char *>() : "";
        if (width == 96 && height == 96 && size > 0 && size <= 16384 &&
            safeRelativePath(path) && path.size() >= 4 &&
            path.substr(path.size() - 4) == ".png") {
            size_t slash = filename.find_last_of('/');
            std::string full = slash == std::string::npos ? path : filename.substr(0, slash + 1) + path;
            if (safeRelativePath(full)) { out.thumbnailPath = full; out.thumbnailSize = size; }
            break;
        }
    }
    return true;
}

inline bool plannedToolWeights(const JobMetadata &job, const AdvancedStatus &advanced, double (&weights)[4]) {
    if (!job.weightCount || advanced.mapCount < job.weightCount) return false;
    for (double &weight : weights) weight = 0;
    for (unsigned int i = 0; i < job.weightCount; ++i) {
        if (advanced.map[i] < 0 || advanced.map[i] > 3) return false;
        weights[advanced.map[i]] += job.weights[i];
    }
    return true;
}
