#include "display_ui.h"
#include <cmath>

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

void header(Arduino_GFX &d, const char *title, bool online) {
    d.fillScreen(BG);
    d.fillRect(0, 0, 320, 22, PANEL);
    text(d, 9, 7, title, 1, ACCENT);
    text(d, 239, 7, online ? "ONLINE" : "OFFLINE", 1, online ? GREEN : ERROR_COLOR);
    text(d, 8, 159, "NEXT: GPIO14  |  BOOT: SIZE  HOLD: SETUP", 1, MUTED);
}

void overview(Arduino_GFX &d, const UiState &ui, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    String state = s.online ? clean(p.state) : "OFFLINE";
    if (s.online && !p.klipper_state.empty() && p.klipper_state != "ready")
        state = "KLIPPER " + clean(p.klipper_state);
    state.toUpperCase();
    String filename = s.online && !p.filename.empty() ? clean(p.filename) : "--";
    String eta = s.online && p.has_remaining ? duration(p.remaining_seconds) : "--";
    String percent = s.online && p.has_progress ? String(int(p.progress * 100)) + "%" : "--";
    if (ui.large) {
        text(d, 10, 30, cut(state, 16), 2, state == "PRINTING" ? ACCENT : WARM);
        text(d, 10, 57, percent, 4, WHITE);
        text(d, 155, 64, "LEFT ~", 2, MUTED);
        text(d, 155, 88, cut(eta, 13), 2, WHITE);
        text(d, 10, 130, cut(filename, 24), 2, WHITE);
        return;
    }
    d.fillCircle(58, 89, 49, PANEL);
    if (s.online && p.has_progress && p.progress > 0) {
        d.fillArc(58, 89, 49, 40, -90, -90 + float(360 * p.progress), ACCENT);
    }
    d.fillCircle(58, 89, 38, BG);
    int x = 58 - int(percent.length()) * 9;
    text(d, x, 78, percent, 3, WHITE);
    text(d, 120, 35, cut(state, 16), 2, state == "PRINTING" ? ACCENT : WARM);
    text(d, 120, 65, "LEFT ~", 1, MUTED);
    text(d, 120, 80, cut(eta, 16), 2, WHITE);
    text(d, 120, 113, "FILE", 1, MUTED);
    text(d, 120, 128, cut(filename, 30), 1, WHITE);
}

void temperatures(Arduino_GFX &d, const UiState &ui, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    bool nozzle = s.online && p.has_nozzle;
    bool bed = s.online && p.has_bed;
    d.fillRoundRect(7, 29, 147, 119, 8, PANEL);
    d.fillRoundRect(166, 29, 147, 119, 8, PANEL);
    text(d, 16, 37, "NOZZLE", 1, ACCENT);
    text(d, 175, 37, "BED", 1, ACCENT);
    text(d, 16, 56, nozzle ? temperature(p.nozzle_temperature) + "C" : "--", ui.large ? 4 : 3, WHITE);
    text(d, 175, 56, bed ? temperature(p.bed_temperature) + "C" : "--", ui.large ? 4 : 3, WHITE);
    text(d, 16, 99, nozzle ? "TARGET " + temperature(p.nozzle_target) + "C" : "TARGET --", 1, MUTED);
    text(d, 175, 99, bed ? "TARGET " + temperature(p.bed_target) + "C" : "TARGET --", 1, MUTED);
    text(d, 16, 117, heaterState(nozzle, p.nozzle_target, p.has_nozzle_power, p.nozzle_power), 1, WARM);
    text(d, 175, 117, heaterState(bed, p.bed_target, p.has_bed_power, p.bed_power), 1, WARM);
    text(d, 16, 135, s.online && !p.active_tool.empty() ? cut(clean(p.active_tool), 20) : "TOOL --", 1, MUTED);
}

void details(Arduino_GFX &d, const UiState &ui, const MonitorSnapshot &s) {
    const PrinterStatus &p = s.printer;
    String elapsed = s.online && p.has_elapsed ? duration(p.elapsed_seconds) : "--";
    String layer = s.online && p.has_layer ? String(p.current_layer) + "/" + String(p.total_layers) : "--";
    String speed = s.online && p.has_speed ? String(int(p.speed_factor * 100 + 0.5)) + "%" : "--";
    String tool = s.online && !p.active_tool.empty() ? clean(p.active_tool) : "--";
    text(d, 10, 31, "ELAPSED", 1, MUTED);
    text(d, 10, 46, cut(elapsed, ui.large ? 8 : 13), ui.large ? 3 : 2, WHITE);
    text(d, 170, 31, "LAYER", 1, MUTED);
    text(d, 170, 46, cut(layer, ui.large ? 8 : 12), ui.large ? 3 : 2, WHITE);
    text(d, 10, 93, "SPEED OVERRIDE", 1, MUTED);
    text(d, 10, 109, speed, ui.large ? 3 : 2, ACCENT);
    text(d, 170, 93, "ACTIVE TOOL", 1, MUTED);
    text(d, 170, 111, cut(tool, 12), 2, WHITE);
    String feedrate = s.online && p.has_feedrate ? temperature(p.feedrate) + " mm/min" : "--";
    text(d, 10, 142, "GCODE F " + feedrate, 1, MUTED);
}

void health(Arduino_GFX &d, const UiState &ui, const MonitorSnapshot &s,
            bool wifiConnected, int rssi, const String &ip) {
    String wifi = wifiConnected ? String(rssi) + " dBm" : "OFFLINE";
    text(d, 10, 31, "WI-FI", 1, MUTED);
    text(d, 10, 45, wifi, ui.large ? 3 : 2, wifiConnected ? ACCENT : ERROR_COLOR);
    text(d, 180, 31, "PRINTER", 1, MUTED);
    text(d, 180, 45, s.online ? "ONLINE" : "OFFLINE", 2, s.online ? ACCENT : ERROR_COLOR);
    text(d, 10, 75, wifiConnected ? ip : "No network", 1, MUTED);
    text(d, 10, 91, cut(clean(s.connection), 49), 1, s.online ? WHITE : ERROR_COLOR);
    text(d, 10, 108, "RECENT PRINTER MESSAGES", 1, MUTED);
    String message = s.lastMessage.empty() ? "--" : clean(s.lastMessage);
    size_t width = ui.large ? 24 : 49;
    text(d, 10, 122, cut(message, width), ui.large ? 2 : 1, WHITE);
    if (!ui.large && !s.previousMessage.empty()) text(d, 10, 136, cut(clean(s.previousMessage), 49), 1, MUTED);
    if (s.online && !s.printer.details_available) text(d, 10, 147, "Extra fields unavailable", 1, WARM);
}
}

void renderMonitor(Arduino_GFX &display, const UiState &ui, const MonitorSnapshot &snapshot,
                   bool wifiConnected, int wifiRssi, const String &ipAddress) {
    MonitorSnapshot visible = snapshot;
    if (!wifiConnected) {
        visible.online = false;
        visible.printer = PrinterStatus{};
        visible.connection = "Wi-Fi disconnected";
    }
    static const char *titles[] = {"01  PRINT", "02  TEMPERATURES", "03  PRINT DETAILS", "04  HEALTH"};
    header(display, titles[ui.screen], visible.online);
    switch (ui.screen) {
        case 0: overview(display, ui, visible); break;
        case 1: temperatures(display, ui, visible); break;
        case 2: details(display, ui, visible); break;
        case 3: health(display, ui, visible, wifiConnected, wifiRssi, ipAddress); break;
    }
}
