#include "display_ui.h"
#include "thumbnail.h"
#include <cmath>
#include <cstdlib>

namespace {
constexpr uint16_t BG = 0x0843;
constexpr uint16_t PANEL = 0x10A6;
constexpr uint16_t MUTED = 0x8C92;
constexpr uint16_t ACCENT = 0x2E9C;
constexpr uint16_t WARM = 0xFC40;
constexpr uint16_t ERROR_COLOR = 0xF9AA;

String clean(const std::string &text) {
    String result;
    for (unsigned char c : text) {
        if (result.length() >= 80) break;
        result += c >= 32 && c <= 126 ? char(c) : (c >= 128 ? '?' : ' ');
    }
    return result;
}

String cut(const String &text, size_t max) {
    if (text.length() <= max) return text;
    return text.substring(0, max - 3) + "...";
}

void text(Arduino_GFX &d, int x, int y, const String &value, int size, uint16_t color) {
    d.setTextSize(size);
    d.setTextColor(color);
    d.setCursor(x, y);
    d.print(value);
}

String duration(unsigned long seconds) {
    char buffer[24];
    unsigned long minutes = seconds / 60;
    snprintf(buffer, sizeof(buffer), "%luh %02lum", minutes / 60, minutes % 60);
    return buffer;
}

String temperature(double number) {
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%.0f", number);
    return buffer;
}

String heaterState(bool valid, double target, bool hasPower, double power) {
    if (!valid) return "--";
    if (hasPower && power > 0.001) return "HEATING";
    if (target <= 0) return "OFF";
    if (!hasPower) return "POWER --";
    return "POWER 0";
}

uint16_t color565(const std::string &value) {
    unsigned long rgb = strtoul(value.c_str() + 1, nullptr, 16);
    return ((rgb >> 19) << 11) | (((rgb >> 10) & 0x3f) << 5) | ((rgb >> 3) & 0x1f);
}

void swatch(Arduino_GFX &d, int x, int y, int w, int h, const std::string &color) {
    d.drawRect(x, y, w, h, MUTED);
    if (color.empty()) {
        d.fillRect(x + 1, y + 1, w - 2, h - 2, PANEL);
        text(d, x + w / 2 - 6, y + h / 2 - 8, "?", 2, MUTED);
    } else {
        d.fillRect(x + 1, y + 1, w - 2, h - 2, color565(color));
    }
}

void header(Arduino_GFX &d, const char *title, const MonitorSnapshot &s, bool largeTitle = false) {
    d.fillScreen(BG);
    d.fillRect(0, 0, 320, 22, PANEL);
    text(d, 9, largeTitle ? 4 : 7, title, largeTitle ? 2 : 1, ACCENT);
    PrinterAlert alert = printerAlert(s.online, s.printer.state, s.printer.klipper_state);
    if (alert == PrinterAlert::None) {
        text(d, 266, 7, "ONLINE", 1, GREEN);
    } else {
        const char *label = alert == PrinterAlert::Offline ? "OFFLINE" :
                            alert == PrinterAlert::Paused ? "PAUSED" :
                            alert == PrinterAlert::Error ? "ERROR" :
                            alert == PrinterAlert::Complete ? "DONE" : "WAIT";
        uint16_t color = alert == PrinterAlert::Complete ? GREEN :
                         alert == PrinterAlert::Paused || alert == PrinterAlert::Starting ? WARM : ERROR_COLOR;
        d.fillRect(210, 0, 110, 22, color);
        text(d, 216, 4, label, 2, BLACK);
    }
    text(d, 8, 159, "NEXT: GPIO14 | BOOT: HOME | HOLD: SETUP", 1, MUTED);
}

void overview(Arduino_GFX &d, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    String state = s.online ? clean(p.state) : "OFFLINE";
    if (s.online && !p.klipper_state.empty() && p.klipper_state != "ready")
        state = "KLIPPER " + clean(p.klipper_state);
    state.toUpperCase();
    String filename = s.online && !p.filename.empty() ? clean(p.filename) : "--";
    String eta = s.online && p.has_remaining ? duration(p.remaining_seconds) : "--";
    String percent = s.online && p.has_progress ? String(int(p.progress * 100)) + "%" : "--";
    d.fillCircle(58, 89, 49, PANEL);
    if (s.online && p.has_progress && p.progress > 0) {
        d.fillArc(58, 89, 49, 40, -90, -90 + float(360 * p.progress), ACCENT);
    }
    d.fillCircle(58, 89, 38, BG);
    int x = 58 - int(percent.length()) * 9;
    text(d, x, 78, percent, 3, WHITE);
    text(d, 120, 35, cut(state, 16), 2, state == "PRINTING" ? ACCENT : WARM);
    text(d, 120, 65, "LEFT ~", 1, MUTED);
    text(d, 120, 80, cut(eta, 12), 2, WHITE);
    String tool = s.online && p.tool_index >= 0
        ? "T" + String(p.tool_index) + (p.tool_physically_active ? " ACT" : " SEL")
        : "TOOL ?";
    text(d, 269, 54, tool, 1, MUTED);
    swatch(d, 269, 64, 42, 32, s.online ? p.filament_color : std::string());
    String finish = "FIN -- UTC";
    if (s.online && s.finish.available) {
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "FIN ~%02u:%02u UTC", s.finish.hour, s.finish.minute);
        finish = buffer;
        if (s.finish.days) finish += " +" + String(s.finish.days) + "d";
    }
    text(d, 120, 100, finish, 1, MUTED);
    text(d, 120, 113, "FILE", 1, MUTED);
    text(d, 120, 128, cut(filename, 30), 1, WHITE);
}

void temperatures(Arduino_GFX &d, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    bool nozzle = s.online && p.has_nozzle;
    bool bed = s.online && p.has_bed;
    d.fillRoundRect(7, 29, 147, 119, 8, PANEL);
    d.fillRoundRect(166, 29, 147, 119, 8, PANEL);
    text(d, 16, 37, "NOZZLE", 1, ACCENT);
    text(d, 175, 37, "BED", 1, ACCENT);
    text(d, 16, 56, nozzle ? temperature(p.nozzle_temperature) + "C" : "--", 4, WHITE);
    text(d, 175, 56, bed ? temperature(p.bed_temperature) + "C" : "--", 4, WHITE);
    text(d, 16, 99, nozzle ? "TARGET " + temperature(p.nozzle_target) + "C" : "TARGET --", 1, MUTED);
    text(d, 175, 99, bed ? "TARGET " + temperature(p.bed_target) + "C" : "TARGET --", 1, MUTED);
    text(d, 16, 117, heaterState(nozzle, p.nozzle_target, p.has_nozzle_power, p.nozzle_power), 1, WARM);
    text(d, 175, 117, heaterState(bed, p.bed_target, p.has_bed_power, p.bed_power), 1, WARM);
    text(d, 16, 135, s.online && p.tool_index >= 0 ? "TOOL T" + String(p.tool_index) : "TOOL --", 1, MUTED);
}

void details(Arduino_GFX &d, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    String elapsed = s.online && p.has_elapsed ? duration(p.elapsed_seconds) : "--";
    String layer = s.online && p.has_layer ? String(p.current_layer) + "/" + String(p.total_layers) : "--";
    String speed = s.online && p.has_speed ? String(int(p.speed_factor * 100 + 0.5)) + "%" : "--";
    String tool = s.online && p.tool_index >= 0 ? "T" + String(p.tool_index) : "--";
    text(d, 10, 31, "ELAPSED", 1, MUTED);
    text(d, 10, 46, cut(elapsed, 8), 3, WHITE);
    text(d, 170, 31, "LAYER", 1, MUTED);
    text(d, 170, 46, cut(layer, 8), 3, WHITE);
    text(d, 10, 93, "SPEED OVERRIDE", 1, MUTED);
    text(d, 10, 109, speed, 3, ACCENT);
    text(d, 170, 93, p.tool_physically_active && s.online ? "ACTIVE TOOL" : "SELECTED TOOL", 1, MUTED);
    text(d, 170, 109, tool, 2, WHITE);
    String color = s.online && !p.filament_color.empty() ? clean(p.filament_color) : "--";
    swatch(d, 252, 98, 54, 40, s.online ? p.filament_color : std::string());
    text(d, 170, 142, color, 1, MUTED);
    String feedrate = s.online && p.has_feedrate ? temperature(p.feedrate) + " mm/min" : "--";
    text(d, 10, 142, "GCODE F " + feedrate, 1, MUTED);
}

void graph(Arduino_GFX &d, const TemperatureHistory &history, bool nozzle, int top) {
    const int left = 96, right = 304, bottom = top + 39;
    d.drawRect(left, top, right - left + 1, bottom - top + 1, MUTED);
    bool any = false;
    float low = 0, high = 0;
    for (unsigned int i = 0; i < history.count; ++i) {
        const TemperatureSample &point = history.at(i);
        bool valid = nozzle ? point.hasNozzle : point.hasBed;
        float value = nozzle ? point.nozzle : point.bed;
        if (!valid) continue;
        if (!any) low = high = value;
        else { if (value < low) low = value; if (value > high) high = value; }
        any = true;
    }
    if (!any) {
        text(d, left + 72, top + 13, "--", 2, MUTED);
        return;
    }
    if (high - low < 2) { low -= 1; high += 1; }
    text(d, 60, top, temperature(high), 1, MUTED);
    text(d, 60, bottom - 7, temperature(low), 1, MUTED);
    uint32_t first = history.at(0).at;
    uint32_t span = history.at(history.count - 1).at - first;
    bool prior = false;
    int lastX = 0, lastY = 0;
    for (unsigned int i = 0; i < history.count; ++i) {
        const TemperatureSample &point = history.at(i);
        bool valid = nozzle ? point.hasNozzle : point.hasBed;
        if (!valid) { prior = false; continue; }
        float value = nozzle ? point.nozzle : point.bed;
        int x = left + 1 + (span ? int((uint64_t(point.at - first) * (right - left - 2)) / span) : 0);
        int y = bottom - 1 - int((value - low) * (bottom - top - 2) / (high - low));
        if (prior) d.drawLine(lastX, lastY, x, y, nozzle ? WARM : ACCENT);
        else d.fillRect(x, y, 2, 2, nozzle ? WARM : ACCENT);
        lastX = x; lastY = y; prior = true;
    }
}

void temperatureHistory(Arduino_GFX &d, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    text(d, 8, 31, "NOZZLE", 1, WARM);
    text(d, 8, 47, s.online && p.has_nozzle ? temperature(p.nozzle_temperature) + "C" : "--", 2, WHITE);
    if (s.online) graph(d, s.history, true, 31);
    else text(d, 170, 44, "--", 2, MUTED);
    text(d, 8, 91, "BED", 1, ACCENT);
    text(d, 8, 107, s.online && p.has_bed ? temperature(p.bed_temperature) + "C" : "--", 2, WHITE);
    if (s.online) graph(d, s.history, false, 91);
    else text(d, 170, 104, "--", 2, MUTED);
    text(d, 96, 142, "RECENT / MAX 5 MIN", 1, MUTED);
}

void toolOverview(Arduino_GFX &d, const MonitorSnapshot &s) {
    for (int i = 0; i < 4; ++i) {
        int x = 8 + i * 78;
        bool selected = s.online && s.printer.tool_index == i;
        bool active = selected && s.printer.tool_physically_active;
        if (active) d.drawRoundRect(x, 29, 70, 120, 4, ACCENT);
        text(d, x + 7, 37, "T" + String(i), 2, WHITE);
        swatch(d, x + 7, 59, 54, 48, s.online ? s.printer.filament_colors[i] : std::string());
        text(d, x + 7, 113, s.online && !s.printer.filament_colors[i].empty()
             ? clean(s.printer.filament_colors[i]) : "--", 1, MUTED);
        if (selected) text(d, x + 7, 132, active ? "ACTIVE" : "SELECT", 1, active ? ACCENT : WARM);
    }
}

String stateWord(int state) {
    return state == 1 ? "ON" : state == 0 ? "OFF" : "--";
}

void filamentDetails(Arduino_GFX &d, const MonitorSnapshot &s) {
    for (int i = 0; i < 4; ++i) {
        int y = 27 + i * 32;
        const ToolDetails &tool = s.advanced.tools[i];
        int sensor = s.online ? tool.sensor : -1;
        String sensorText = sensor == 1 ? "OK" : sensor == 0 ? "OUT" : sensor == 2 ? "DIS" : "--";
        text(d, 8, y, "T" + String(i) + " " + sensorText, 2, sensor == 0 ? ERROR_COLOR : WHITE);
        String feed = "FEED --";
        if (s.online && !tool.feederError.empty() && tool.feederError != "ok")
            feed = "FEED ERR " + clean(tool.feederError);
        else if (s.online && tool.feeder == 0) feed = "FEED N/A";
        else if (s.online && tool.feeder == 1) {
            if (tool.automatic == 1) feed = "FEED MANUAL";
            else if (tool.feederError == "ok") feed = "FEED OK";
        }
        text(d, 150, y + 3, cut(feed, 27), 1,
             feed.startsWith("FEED ERR") ? ERROR_COLOR : MUTED);
        String material = s.online && !tool.material.empty() ? clean(tool.material) : "--";
        String vendor = s.online && !tool.vendor.empty() ? clean(tool.vendor) : "--";
        text(d, 10, y + 18, cut(vendor + " / " + material, 49), 1, MUTED);
    }
}

void environment(Arduino_GFX &d, const MonitorSnapshot &s) {
    const AdvancedStatus &a = s.advanced;
    text(d, 10, 34, "CHAMBER", 1, MUTED);
    text(d, 150, 30, s.online && a.hasChamber ? temperature(a.chamber) + "C" : "--", 3, WHITE);
    text(d, 10, 75, "PART FAN", 1, MUTED);
    text(d, 150, 69, s.online && a.hasPartFan ? String(int(a.partFan * 100 + 0.5)) + "%" : "--", 3, ACCENT);
    text(d, 10, 116, "CHAMBER FAN", 1, MUTED);
    text(d, 150, 110, s.online && a.hasChamberFan ? String(int(a.chamberFan * 100 + 0.5)) + "%" : "--", 3, ACCENT);
}

void aiDetails(Arduino_GFX &d, const MonitorSnapshot &s) {
    const AdvancedStatus &a = s.advanced;
    text(d, 10, 29, "AI DETECTION", 1, MUTED);
    text(d, 155, 27, s.online ? stateWord(a.ai) : "--", 2, WHITE);
    const char *names[] = {"BED", "NOODLE", "NOZZLE", "WRAP"};
    for (int i = 0; i < 4; ++i) {
        int x = 10 + (i % 2) * 155;
        int y = 61 + (i / 2) * 48;
        String value = s.online ? stateWord(a.aiChecks[i]) : "--";
        text(d, x, y, String(names[i]) + " " + value, 2, WHITE);
        String sensitivity = s.online && !a.aiSensitivity[i].empty() ? clean(a.aiSensitivity[i]) : "--";
        sensitivity.toUpperCase();
        text(d, x, y + 18, "SENS " + sensitivity, 1, MUTED);
    }
}

String exceptionNumber(int value) {
    return value >= 0 ? String(value) : "--";
}

void exceptionDetails(Arduino_GFX &d, const MonitorSnapshot &s) {
    const AdvancedStatus &a = s.advanced;
    int count = s.online ? a.exceptionCount : -1;
    text(d, 10, 29, "REPORTED EXCEPTIONS", 1, MUTED);
    text(d, 230, 27, count >= 0 ? String(count) : "--", 2, count > 0 ? ERROR_COLOR : WHITE);
    if (count == 0) { text(d, 10, 64, "NONE", 2, ACCENT); return; }
    if (count < 0) { text(d, 10, 64, "--", 2, MUTED); return; }
    for (int i = 0; i < 2 && i < count; ++i) {
        const ExceptionDetails &e = a.exceptions[i];
        int y = 49 + i * 48;
        text(d, 10, y, cut("ID " + exceptionNumber(e.id) + "/" + exceptionNumber(e.index), 12), 2, WARM);
        text(d, 160, y, cut("C " + exceptionNumber(e.code) + " L " + exceptionNumber(e.level), 12), 2, WARM);
        text(d, 10, y + 19, e.message.empty() ? "--" : cut(clean(e.message), 25), 2, WHITE);
    }
    if (count > 2) text(d, 10, 146, "+" + String(count - 2) + " MORE", 1, MUTED);
}

void nozzleDetails(Arduino_GFX &d, const MonitorSnapshot &s) {
    for (int i = 0; i < 4; ++i) {
        const ToolDetails &tool = s.advanced.tools[i];
        int y = 27 + i * 32;
        String temp = s.online && tool.hasTemperature ? temperature(tool.temperature) : "--";
        temp += "/";
        temp += s.online && tool.hasTarget ? temperature(tool.target) + "C" : "--";
        text(d, 8, y, "T" + String(i), 2, WHITE);
        text(d, 44, y, cut(temp, 12), 2, WHITE);
        text(d, 208, y, "SW " + (s.online ? exceptionNumber(tool.switches) : "--"), 1, MUTED);
        text(d, 208, y + 13, "ERR " + (s.online ? exceptionNumber(tool.errors) : "--"), 1,
             s.online && tool.errors > 0 ? ERROR_COLOR : MUTED);
    }
}

String meters(double mm) {
    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%.2fm", mm / 1000.0);
    return buffer;
}

void printComplete(Arduino_GFX &d, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    text(d, 10, 30, "100%", 3, ACCENT);
    text(d, 10, 61, cut(p.filename.empty() ? "--" : clean(p.filename), 33), 1, WHITE);
    text(d, 10, 78, "PRINT TIME", 1, MUTED);
    text(d, 110, 78, "ELAPSED", 1, MUTED);
    text(d, 10, 89, p.has_print_duration ? cut(duration(p.print_seconds), 8) : "--", 2, WHITE);
    text(d, 110, 89, p.has_elapsed ? cut(duration(p.elapsed_seconds), 8) : "--", 2, WHITE);
    text(d, 10, 112, "FILAMENT USED", 1, MUTED);
    text(d, 10, 124, p.has_filament_used ? cut(meters(p.filament_used_mm), 8) : "--", 2, WHITE);
    if (!(s.hasJobMetadata && drawThumbnail(d, p.filename, 214, 32))) {
        d.drawRect(214, 32, 96, 96, MUTED);
        text(d, 226, 73, "NO IMAGE", 1, MUTED);
    }
}

void jobDetails(Arduino_GFX &d, const MonitorSnapshot &s) {
    const JobMetadata &job = s.job;
    bool available = s.online && s.hasJobMetadata;
    text(d, 10, 27, "SLICER TIME", 1, MUTED);
    text(d, 10, 39, available && job.hasEstimatedTime ? cut(duration(job.estimatedTime), 15) : "--", 2, WHITE);
    text(d, 10, 64, "LIVE USED", 1, MUTED);
    text(d, 110, 64, "PLAN TOTAL", 1, MUTED);
    text(d, 10, 76, s.online && s.advanced.hasUsed ? cut(meters(s.advanced.usedMm), 8) : "--", 2, WHITE);
    text(d, 110, 76, available && job.hasTotalMm ? cut(meters(job.totalMm), 8) : "--", 2, WHITE);
    text(d, 10, 101, "PLANNED TOOL WEIGHTS (g)", 1, MUTED);
    double weights[4];
    bool hasWeights = available && plannedToolWeights(job, s.advanced, weights);
    for (int i = 0; i < 4; ++i) {
        char buffer[20];
        if (hasWeights) snprintf(buffer, sizeof(buffer), "T%d:%.1f", i, weights[i]);
        else snprintf(buffer, sizeof(buffer), "T%d:--", i);
        text(d, 10 + (i % 2) * 100, 113 + (i / 2) * 20, cut(buffer, 8), 2, WHITE);
    }
    if (!(available && drawThumbnail(d, s.printer.filename, 214, 32))) {
        d.drawRect(214, 32, 96, 96, MUTED);
        text(d, 226, 73, "NO IMAGE", 1, MUTED);
    }
    text(d, 218, 134, "THUMBNAIL", 1, MUTED);
}

void health(Arduino_GFX &d, const MonitorSnapshot &s,
            bool wifiConnected, int rssi, const String &ip) {
    String wifi = wifiConnected ? String(rssi) + " dBm" : "OFFLINE";
    text(d, 10, 31, "WI-FI", 1, MUTED);
    text(d, 10, 45, wifi, 3, wifiConnected ? ACCENT : ERROR_COLOR);
    text(d, 180, 31, "PRINTER", 1, MUTED);
    text(d, 180, 45, s.online ? "ONLINE" : "OFFLINE", 2, s.online ? ACCENT : ERROR_COLOR);
    text(d, 10, 75, wifiConnected ? ip : "No network", 1, MUTED);
    text(d, 10, 91, cut(clean(s.connection), 49), 1, s.online ? WHITE : ERROR_COLOR);
    text(d, 10, 108, "RECENT PRINTER MESSAGES", 1, MUTED);
    String message = s.lastMessage.empty() ? "--" : clean(s.lastMessage);
    text(d, 10, 122, cut(message, 24), 2, WHITE);
    if (s.online && !s.printer.details_available) text(d, 10, 147, "Extra fields unavailable", 1, WARM);
}
}

void renderMonitor(Arduino_GFX &display, const UiState &ui, const MonitorSnapshot &snapshot,
                   bool wifiConnected, int wifiRssi, const String &ipAddress) {
    const MonitorSnapshot &visible = snapshot;
    static const char *titles[] = {"01  PRINT", "02  TEMPERATURES", "03  PRINT DETAILS",
                                   "04  HEALTH", "05  TEMP HISTORY", "06  TOOLS", "07  FILAMENT",
                                   "08  ENVIRONMENT", "09  AI SETTINGS", "10  EXCEPTIONS",
                                   "11  NOZZLES", "12  JOB"};
    bool complete = ui.screen == 0 && visible.online && confirmedPrintComplete(visible.printer);
    header(display, complete ? "PRINT COMPLETE" : titles[ui.screen], visible, complete);
    switch (ui.screen) {
        case 0: if (complete) printComplete(display, visible); else overview(display, visible); break;
        case 1: temperatures(display, visible); break;
        case 2: details(display, visible); break;
        case 3: health(display, visible, wifiConnected, wifiRssi, ipAddress); break;
        case 4: temperatureHistory(display, visible); break;
        case 5: toolOverview(display, visible); break;
        case 6: filamentDetails(display, visible); break;
        case 7: environment(display, visible); break;
        case 8: aiDetails(display, visible); break;
        case 9: exceptionDetails(display, visible); break;
        case 10: nozzleDetails(display, visible); break;
        case 11: jobDetails(display, visible); break;
    }
}

void renderScreensaver(Arduino_GFX &display, uint32_t now) {
    display.fillScreen(BG);
    int x = 30 + int((now / 30000) % 4) * 20;
    int y = 40 + int((now / 120000) % 3) * 12;
    text(display, x, y, "PRINTER IDLE", 2, MUTED);
    text(display, x, y + 25, "PRESS A BUTTON", 1, MUTED);
}
