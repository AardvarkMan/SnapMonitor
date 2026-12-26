#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include "status.h"

#if __has_include("snapmonitor_config.h")
#include "snapmonitor_config.h"
#else
#include "config.example.h"
#endif

Arduino_DataBus *bus = new Arduino_ESP32PAR8Q(7, 6, 8, 9, 39, 40, 41, 42, 45, 46, 47, 48);
Arduino_GFX *display = new Arduino_ST7789(bus, 5, 0, true, 170, 320, 35, 0, 35, 0);

static const char *query = "/printer/objects/query?print_stats=state,filename,print_duration,info"
                           "&virtual_sdcard=progress&webhooks=state&heater_bed=temperature,target";
static unsigned long lastPoll = 0;
static unsigned long lastWifiAttempt = 0;
static bool firstPoll = true;
static bool wifiWasConnected = false;

static void line(int y, const String &text, uint16_t color = WHITE, int size = 2) {
    display->setTextSize(size);
    display->setTextColor(color);
    display->setCursor(8, y);
    display->print(text);
}

static String clipped(String text, unsigned int length) {
    if (text.length() > length) return text.substring(0, length - 3) + "...";
    return text;
}

static void showMessage(const String &title, const String &detail) {
    display->fillScreen(BLACK);
    line(8, "SnapMonitor", CYAN);
    line(45, clipped(title, 25), YELLOW);
    line(75, clipped(detail, 50), WHITE, 1);
}

static void showStatus(const PrinterStatus &s) {
    display->fillScreen(BLACK);
    line(5, "SnapMonitor", CYAN);
    String state(s.state.c_str());
    if (!s.klipper_state.empty() && s.klipper_state != "ready") {
        state = "Klipper: " + String(s.klipper_state.c_str());
    }
    line(27, clipped(state, 25), YELLOW);
    String filename(s.filename.c_str());
    if (filename.isEmpty()) filename = "No file";
    line(51, clipped(filename, 50), WHITE, 1);

    if (s.has_progress) {
        char text[24];
        snprintf(text, sizeof(text), "%.0f%%", s.progress * 100);
        line(68, text, WHITE, 3);
        display->drawRect(120, 73, 190, 18, WHITE);
        int width = static_cast<int>(186 * s.progress);
        if (width > 0) display->fillRect(122, 75, width, 14, GREEN);
    } else {
        line(70, "Progress: --", WHITE, 2);
    }

    if (s.has_remaining) {
        char text[32];
        unsigned long minutes = s.remaining_seconds / 60;
        snprintf(text, sizeof(text), "ETA ~%luh %02lum", minutes / 60, minutes % 60);
        line(101, text);
    } else {
        line(101, "ETA --");
    }
    if (s.has_bed) {
        char text[32];
        snprintf(text, sizeof(text), "Bed %.0f/%.0f C", s.bed_temperature, s.bed_target);
        line(126, text, WHITE, 1);
    } else {
        line(126, "Bed --", WHITE, 1);
    }
    if (s.has_layer) {
        char text[32];
        snprintf(text, sizeof(text), "Layer %d/%d", s.current_layer, s.total_layers);
        line(145, text, WHITE, 1);
    } else {
        line(145, "Layer --", WHITE, 1);
    }
}

static void pollPrinter() {
    WiFiClient client;
    HTTPClient http;
    String url = String("http://") + PRINTER_HOST + ":" + String(PRINTER_PORT) + query;
    http.setConnectTimeout(4000);
    http.setTimeout(4000);
    http.useHTTP10(true);
    if (!http.begin(client, url)) {
        showMessage("Printer unavailable", "Could not start HTTP request");
        return;
    }
    if (strlen(MOONRAKER_API_KEY)) http.addHeader("X-Api-Key", MOONRAKER_API_KEY);
    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        if (code == 401 || code == 403) {
            showMessage("Access denied", "Check API key / trusted clients");
        } else {
            showMessage("Printer unavailable", "HTTP error " + String(code));
        }
        http.end();
        return;
    }
    DynamicJsonDocument doc(16384);
    DeserializationError error = deserializeJson(doc, http.getStream());
    PrinterStatus status;
    if (error || !parseStatus(doc, status)) {
        showMessage("Invalid printer data", error ? String(error.c_str()) : "Missing print state");
    } else {
        showStatus(status);
    }
    http.end();
}

void setup() {
    pinMode(15, OUTPUT);
    digitalWrite(15, HIGH);
    pinMode(38, OUTPUT);
    digitalWrite(38, HIGH);
    Serial.begin(115200);
    display->begin();
    display->setRotation(1);
    display->setTextWrap(false);
    if (!CONFIG_READY) {
        showMessage("Configure first", "See README for config setup");
        return;
    }
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    lastWifiAttempt = millis();
    showMessage("Connecting Wi-Fi", "Please wait");
}

void loop() {
    if (!CONFIG_READY) {
        delay(1000);
        return;
    }
    unsigned long now = millis();
    if (WiFi.status() != WL_CONNECTED) {
        if (wifiWasConnected) {
            showMessage("Wi-Fi disconnected", "Reconnecting...");
            wifiWasConnected = false;
            firstPoll = true;
        }
        if (now - lastWifiAttempt >= 15000) {
            showMessage("Wi-Fi disconnected", "Reconnecting...");
            WiFi.disconnect();
            WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
            lastWifiAttempt = now;
        }
        delay(100);
        return;
    }
    wifiWasConnected = true;
    if (firstPoll || now - lastPoll >= POLL_INTERVAL_MS) {
        pollPrinter();
        lastPoll = millis();
        firstPoll = false;
    }
    delay(100);
}
