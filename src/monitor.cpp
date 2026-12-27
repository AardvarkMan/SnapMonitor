#include "monitor.h"
#include "thumbnail.h"
#include <HTTPClient.h>
#include <WiFi.h>

static const char *coreQuery = "/printer/objects/query?print_stats=state,filename,print_duration,total_duration,filament_used,info,message"
                               "&virtual_sdcard=progress&webhooks=state,state_message&heater_bed=temperature,target,power";

static int getJson(const Settings &settings, const String &path, JsonDocument &doc, String *date = nullptr) {
    WiFiClient client;
    HTTPClient http;
    String url = String("http://") + settings.printerHost.c_str() + ":" + String(settings.printerPort) + path;
    http.setConnectTimeout(4000);
    http.setTimeout(4000);
    http.useHTTP10(true);
    if (!http.begin(client, url)) return -1;
    if (!settings.apiKey.empty()) http.addHeader("X-Api-Key", settings.apiKey.c_str());
    const char *headers[] = {"Date"};
    if (date) http.collectHeaders(headers, 1);
    int code = http.GET();
    if (date) *date = http.header("Date");
    if (code == HTTP_CODE_OK && deserializeJson(doc, http.getStream())) code = -2;
    http.end();
    return code;
}

bool Monitor::start(const Settings &newSettings) {
    settings.printerHost = newSettings.printerHost;
    settings.printerPort = newSettings.printerPort;
    settings.apiKey = newSettings.apiKey;
    initializeThumbnail();
    mutex = xSemaphoreCreateMutex();
    if (!mutex) return false;
    if (xTaskCreatePinnedToCore(taskEntry, "printer-poll", 8192, this, 1, nullptr, 1) != pdPASS) {
        vSemaphoreDelete(mutex);
        mutex = nullptr;
        return false;
    }
    return true;
}

bool Monitor::read(MonitorSnapshot &out, uint32_t &lastSequence) {
    if (!mutex || xSemaphoreTake(mutex, 0) != pdTRUE) return false;
    bool changed = sequence != lastSequence;
    if (changed) {
        out = snapshot;
        lastSequence = sequence;
    }
    xSemaphoreGive(mutex);
    return changed;
}

void Monitor::taskEntry(void *arg) {
    static_cast<Monitor *>(arg)->run();
}

void Monitor::run() {
    String optional;
    String advancedQuery;
    bool hasFilamentConfig = false;
    uint32_t discoveredAt = 0;
    bool attemptedDiscovery = false;
    std::string lastMessage;
    std::string previousMessage;
    TemperatureHistory history;
    JobMetadata cachedJob;
    std::string metadataFilename;
    bool metadataValid = false;
    bool metadataAttempted = false;
    uint32_t metadataAttemptAt = 0;
    for (;;) {
        MonitorSnapshot next;
        next.lastMessage = lastMessage;
        next.previousMessage = previousMessage;
        if (WiFi.status() != WL_CONNECTED) {
            next.connection = "Wi-Fi disconnected";
        } else {
            DynamicJsonDocument core(16384);
            String date;
            int code = getJson(settings, coreQuery, core, &date);
            if (code == HTTP_CODE_OK && parseStatus(core, next.printer)) {
                next.online = true;
                next.sampledAt = millis();
                next.finish = estimateFinishUtc(date.c_str(), next.printer.state == "printing",
                                                next.printer.has_remaining, next.printer.remaining_seconds);
                next.connection = "Printer online";
                uint32_t now = millis();
                if (!attemptedDiscovery || uint32_t(now - discoveredAt) >= 60000) {
                    DynamicJsonDocument list(16384);
                    int listCode = getJson(settings, "/printer/objects/list", list);
                    hasFilamentConfig = false;
                    optional = listCode == HTTP_CODE_OK ? buildOptionalQuery(list, hasFilamentConfig).c_str() : "";
                    advancedQuery = listCode == HTTP_CODE_OK ? buildAdvancedQuery(list).c_str() : "";
                    discoveredAt = millis();
                    attemptedDiscovery = true;
                }
                if (!optional.isEmpty()) {
                    DynamicJsonDocument extra(16384);
                    String query = optional;
                    if (hasFilamentConfig) query += "&print_task_config=filament_color_rgba,filament_type,filament_exist";
                    int extraCode = getJson(settings, query, extra);
                    if (extraCode != HTTP_CODE_OK && hasFilamentConfig) {
                        extra.clear();
                        extraCode = getJson(settings, optional, extra);
                    }
                    if (extraCode != HTTP_CODE_OK || !parseOptionalStatus(extra, next.printer)) {
                        optional = "";
                        attemptedDiscovery = false;
                    } else if (hasFilamentConfig) {
                        parseFilamentConfig(extra, next.printer);
                    }
                }
                if (!advancedQuery.isEmpty()) {
                    DynamicJsonDocument advanced(32768);
                    if (getJson(settings, advancedQuery, advanced) == HTTP_CODE_OK)
                        parseAdvancedStatus(advanced, next.advanced);
                }
                if (metadataFilename != next.printer.filename) {
                    metadataFilename = next.printer.filename;
                    metadataValid = false;
                    metadataAttempted = false;
                    clearThumbnail();
                }
                uint32_t metadataNow = millis();
                if (safeRelativePath(metadataFilename) &&
                    (!metadataAttempted || uint32_t(metadataNow - metadataAttemptAt) >= 60000)) {
                    metadataAttempted = true;
                    metadataAttemptAt = metadataNow;
                    DynamicJsonDocument metadata(16384);
                    String path = "/server/files/metadata?filename=" + String(urlEncode(metadataFilename, false).c_str());
                    metadataValid = getJson(settings, path, metadata) == HTTP_CODE_OK &&
                                    parseJobMetadata(metadata, metadataFilename, cachedJob);
                    if (metadataValid && !cachedJob.thumbnailPath.empty())
                        loadThumbnail(settings, metadataFilename, cachedJob);
                    else
                        clearThumbnail();
                }
                if (metadataValid) {
                    next.hasJobMetadata = true;
                    next.job = cachedJob;
                }
                if (WiFi.status() != WL_CONNECTED) {
                    next.online = false;
                    next.printer = PrinterStatus{};
                    next.connection = "Wi-Fi disconnected";
                } else if (!next.printer.message.empty() && next.printer.message.substr(0, 200) != lastMessage) {
                    previousMessage = lastMessage;
                    lastMessage = next.printer.message.substr(0, 200);
                    next.lastMessage = lastMessage;
                    next.previousMessage = previousMessage;
                }
            } else if (code == 401 || code == 403) {
                next.connection = "Access denied";
            } else if (code == HTTP_CODE_OK || code == -2) {
                next.connection = "Invalid printer data";
            } else if (code > 0) {
                next.connection = "Printer HTTP " + std::to_string(code);
            } else {
                next.connection = "Printer unavailable";
            }
        }
        if (next.online) {
            history.add(next.sampledAt, next.printer.tool_index, next.printer.has_nozzle,
                        float(next.printer.nozzle_temperature), next.printer.has_bed,
                        float(next.printer.bed_temperature));
            next.history = history;
        } else {
            history.clear();
            metadataValid = false;
            metadataAttempted = false;
            clearThumbnail();
        }
        if (!next.online) next.sampledAt = millis();
        if (xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) {
            snapshot = next;
            ++sequence;
            xSemaphoreGive(mutex);
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
