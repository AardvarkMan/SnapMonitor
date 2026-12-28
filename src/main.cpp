#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include "portal.h"
#include "setup_policy.h"
#include "button.h"
#include "display_ui.h"
#include "band_canvas.h"
#include "thumbnail.h"

Arduino_DataBus *bus = new Arduino_ESP32PAR8Q(7, 6, 8, 9, 39, 40, 41, 42, 45, 46, 47, 48);
Arduino_GFX *display = new Arduino_ST7789(bus, 5, 0, true, 170, 320, 35, 0, 35, 0);

static unsigned long lastWifiAttempt = 0;
static unsigned long disconnectedAt = 0;
static unsigned long setupStarted = 0;
static unsigned long wifiConnectedAt = 0;
static bool wifiWasConnected = false;
static bool autoSetupAttempted = false;
static bool portalReady = false;
static bool monitorReady = false;
static bool renderedStale = false;
static Portal portal;
static Monitor monitor;
static MonitorSnapshot latest;
static uint32_t snapshotSequence = 0;
static UiState ui;
static Button bootButton(5000);
static Button nextButton;
static IdleDisplay idleState = IdleDisplay::Awake;
static IdleSleep idleSleep;
static BandCanvas canvas;
static uint32_t lastInput = 0;

static bool isStale() {
    return printerDataStale(latest.online, millis(), latest.sampledAt);
}

static void drawCurrent() {
    if (idleState == IdleDisplay::Asleep) return;
    bool wifi = WiFi.status() == WL_CONNECTED;
    MonitorSnapshot visible = latest;
    if (isStale()) {
        visible.online = false;
        visible.printer = PrinterStatus{};
        visible.connection = "Printer data stale";
    }
    if (!wifi) {
        visible.online = false;
        visible.printer = PrinterStatus{};
        visible.connection = "Wi-Fi disconnected";
    }
    if (portal.configured() && !monitorReady) visible.connection = "Monitor task failed";
    int rssi = wifi ? WiFi.RSSI() : 0;
    String ip = wifi ? WiFi.localIP().toString() : "";
    uint32_t now = millis();
    beginThumbnailFrame();
    // Compose each band before sending it, rather than clearing the physical display.
    for (int y = 0; y < BandCanvas::height; y += BandCanvas::bandHeight) {
        canvas.setBand(y);
        if (idleState == IdleDisplay::Screensaver)
            renderScreensaver(canvas, now);
        else
            renderMonitor(canvas, ui, visible, wifi, rssi, ip);
        int rows = std::min(int(BandCanvas::bandHeight), int(BandCanvas::height) - y);
        display->draw16bitRGBBitmap(0, y, canvas.pixels(), BandCanvas::width, rows);
    }
    endThumbnailFrame();
    renderedStale = isStale();
}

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

static void showSetup() {
    display->fillScreen(BLACK);
    line(5, "Setup hotspot", CYAN);
    line(30, portal.setupName(), WHITE, 1);
    line(44, "Open Wi-Fi (no password)", WHITE, 1);
    line(55, "Page password:", WHITE, 1);
    line(68, portal.setupPassword(), YELLOW, 2);
    line(94, "http://192.168.4.1", WHITE, 1);
    line(111, "Login: admin", WHITE, 1);
    if (portal.invalidStorage()) line(130, "Saved settings invalid", YELLOW, 1);
    else line(130, "Connect, then open URL", WHITE, 1);
}

static void openSetup() {
    lastInput = millis();
    idleSleep.update(false, false, lastInput);
    idleState = IdleDisplay::Awake;
    ledcWrite(0, 255);
    autoSetupAttempted = true;
    if (portal.startSetup()) {
        setupStarted = millis();
        showSetup();
    } else {
        showMessage("Hotspot failed", "Restart device and retry");
    }
}

void setup() {
    pinMode(15, OUTPUT);
    digitalWrite(15, HIGH);
    pinMode(38, OUTPUT);
    digitalWrite(38, HIGH);
    ledcSetup(0, 5000, 8);
    ledcAttachPin(38, 0);
    ledcWrite(0, 255);
    Serial.begin(115200);
    display->begin();
    display->setRotation(1);
    display->setTextWrap(false);
    canvas.setTextWrap(false);
    pinMode(0, INPUT_PULLUP);
    pinMode(14, INPUT_PULLUP);
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    WiFi.setAutoReconnect(false);
    lastInput = millis();
    portalReady = portal.begin();
    if (!portalReady) {
        showMessage("Storage error", "Cannot start setup safely");
        return;
    }
    disconnectedAt = lastWifiAttempt = millis();
    if (portal.configured()) {
        monitorReady = monitor.start(portal.settings());
        if (!monitorReady) latest.connection = "Monitor task failed";
        WiFi.begin(portal.settings().ssid.c_str(), portal.settings().wifiPassword.c_str());
        showMessage("Connecting Wi-Fi", "Please wait");
    } else {
        latest.connection = "Not configured";
        openSetup();
    }
}

void loop() {
    if (!portalReady) {
        delay(1000);
        return;
    }
    unsigned long now = millis();
    bool bootDown = digitalRead(0) == LOW;
    bool nextDown = digitalRead(14) == LOW;
    if (bootDown || nextDown) lastInput = now;
    bool eligible = portal.configured() && WiFi.status() == WL_CONNECTED &&
        sleepEligible(latest.online && !isStale(), portal.active(), latest.printer.state,
                      latest.printer.klipper_state, latest.advanced.exceptionCount);
    bool asleep = idleSleep.update(eligible, bootDown || nextDown, now);
    IdleDisplay nextIdle = asleep ? IdleDisplay::Asleep :
        idleDisplay(eligible && latest.printer.state == "standby", now, lastInput);
    if (nextIdle != idleState) {
        idleState = nextIdle;
        if (idleState == IdleDisplay::Asleep) ledcWrite(0, 0);
        else {
            if (!portal.active()) drawCurrent();
            ledcWrite(0, idleState == IdleDisplay::Awake ? 255 : 32);
        }
    }
    ButtonEvent boot = bootButton.update(bootDown, now);
    ButtonEvent next = nextButton.update(nextDown, now);
    if (boot == ButtonEvent::Long) openSetup();
    else if (!portal.active() && boot == ButtonEvent::Short) {
        ui.home();
        drawCurrent();
    }
    if (!portal.active() && next == ButtonEvent::Short) {
        ui.next();
        drawCurrent();
    }

    if (setupExpired(portal.active(), now, setupStarted)) {
        if (!portal.stopSetup()) {
            showMessage("Hotspot still active", "Restart device now");
            delay(1000);
            return;
        }
        if (WiFi.status() != WL_CONNECTED) {
            showMessage("Setup timed out", "Hold BOOT 5 seconds to retry");
        } else {
            drawCurrent();
        }
    }
    portal.handle();

    if (WiFi.status() != WL_CONNECTED) {
        if (wifiWasConnected) {
            if (!portal.active()) showMessage("Wi-Fi disconnected", "Reconnecting...");
            wifiWasConnected = false;
            latest.online = false;
            latest.printer = PrinterStatus{};
            latest.connection = "Wi-Fi disconnected";
            disconnectedAt = now;
            autoSetupAttempted = portal.active();
        }
        if (autoSetupDue(portal.configured(), portal.active(), autoSetupAttempted, now, disconnectedAt)) {
            openSetup();
        }
        if (portal.configured() && now - lastWifiAttempt >= 15000) {
            WiFi.disconnect();
            WiFi.begin(portal.settings().ssid.c_str(), portal.settings().wifiPassword.c_str());
            lastWifiAttempt = now;
        }
        delay(10);
        return;
    }
    if (!wifiWasConnected) {
        wifiWasConnected = true;
        wifiConnectedAt = millis();
        latest.online = false;
        latest.printer = PrinterStatus{};
        latest.connection = "Waiting for printer";
        if (!portal.active()) drawCurrent();
    }
    static MonitorSnapshot incoming;
    if (monitorReady && monitor.read(incoming, snapshotSequence) &&
        int32_t(incoming.sampledAt - wifiConnectedAt) >= 0) {
        latest = incoming;
        ui.observeStatus(latest.online && !isStale(), latest.printer);
        if (!portal.active()) drawCurrent();
    }
    if (!portal.active() && isStale() != renderedStale) {
        drawCurrent();
    }
    delay(10);
}
