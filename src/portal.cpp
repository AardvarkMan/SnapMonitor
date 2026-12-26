#include "portal.h"
#include <WiFi.h>
#include <esp_system.h>

static String randomToken(size_t length) {
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    String value;
    for (size_t i = 0; i < length; ++i) value += alphabet[esp_random() & 31];
    return value;
}

static String htmlEscape(const String &value) {
    String result;
    for (size_t i = 0; i < value.length(); ++i) {
        switch (value[i]) {
            case '&': result += "&amp;"; break;
            case '<': result += "&lt;"; break;
            case '>': result += "&gt;"; break;
            case '"': result += "&quot;"; break;
            case '\'': result += "&#39;"; break;
            default: result += value[i]; break;
        }
    }
    return result;
}

bool Portal::begin() {
    if (!storage.begin("snapmonitor", false)) return false;
    accessPassword = storage.getString("access", "");
    if (accessPassword.length() != 16) {
        accessPassword = randomToken(16);
        if (storage.putString("access", accessPassword) != accessPassword.length()) return false;
    }
    csrf = randomToken(24);
    String saved = storage.getString("settings", "");
    if (!saved.isEmpty()) {
        DynamicJsonDocument doc(2048);
        corruptSettings = deserializeJson(doc, saved) || !decodeSettings(doc, current);
        hasSettings = !corruptSettings;
    }
    uint64_t mac = ESP.getEfuseMac();
    char name[24];
    snprintf(name, sizeof(name), "SnapMonitor-%06X", static_cast<unsigned int>(mac & 0xFFFFFF));
    apName = name;
    const char *headers[] = {"Host"};
    server.collectHeaders(headers, 1);
    server.on("/", HTTP_GET, [this]() { page(); });
    server.on("/save", HTTP_POST, [this]() { save(); });
    server.onNotFound([this]() {
        if (authorize()) server.send(404, "text/plain", "Not found");
    });
    server.begin();
    return true;
}

bool Portal::startSetup() {
    if (apActive) return true;
    if (!WiFi.mode(WIFI_AP_STA)) return false;
    if (!WiFi.softAP(apName.c_str(), nullptr, 1, false, 2)) {
        WiFi.mode(WIFI_STA);
        return false;
    }
    apActive = true;
    return true;
}

bool Portal::stopSetup() {
    if (!apActive) return true;
    WiFi.softAPdisconnect(true);
    if (!WiFi.mode(WIFI_STA) || WiFi.getMode() != WIFI_STA) return false;
    apActive = false;
    return true;
}

void Portal::handle() {
    server.handleClient();
}

bool Portal::authorize() {
    String host = server.header("Host");
    String ap = apActive ? WiFi.softAPIP().toString() : "";
    String sta = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "";
    if (!validPortalHost(host.c_str(), ap.c_str(), sta.c_str())) {
        server.send(400, "text/plain", "Use the device IP address.");
        return false;
    }
    if (!server.authenticate("admin", accessPassword.c_str())) {
        server.requestAuthentication(BASIC_AUTH, "SnapMonitor", "Authentication required");
        return false;
    }
    return true;
}

void Portal::page() {
    if (!authorize()) return;
    String html = F("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
                    "<title>SnapMonitor setup</title><style>body{font:16px sans-serif;max-width:34em;margin:2em auto;padding:0 1em}"
                    "label{display:block;margin:1em 0}input:not([type=checkbox]){display:block;width:100%;padding:.5em;box-sizing:border-box}"
                    "button{padding:.7em}small{color:#444}</style></head><body><h1>SnapMonitor setup</h1>"
                    "<p>Use a trusted network. Credentials are sent over HTTP and stored on the device.</p>"
                    "<form method='post' action='/save' autocomplete='off'><input type='hidden' name='csrf' value='");
    html += csrf;
    html += F("'><label>Wi-Fi network (2.4 GHz)<input name='ssid' maxlength='32' required value=\"");
    html += htmlEscape(current.ssid.c_str());
    html += F("\"></label><label>Wi-Fi password<input type='password' name='wifiPassword' maxlength='63' autocomplete='new-password'>"
              "<small>Leave blank to keep the current password, or select open network below.</small></label>"
              "<label><input type='checkbox' name='openWifi' value='1'> Use an open Wi-Fi network</label>"
              "<label>Printer IP address or hostname<input name='host' maxlength='253' required value=\"");
    html += htmlEscape(current.printerHost.c_str());
    html += F("\"></label><label>Moonraker port<input type='number' name='port' min='1' max='65535' required value='");
    html += String(current.printerPort);
    html += F("'></label><label>Moonraker API key<input type='password' name='apiKey' maxlength='128' autocomplete='new-password'>"
              "<small>Leave blank to keep the current key.</small></label>"
              "<label><input type='checkbox' name='clearKey' value='1'> Clear API key</label>"
              "<button type='submit'>Save and restart</button></form></body></html>");
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("Content-Security-Policy", "default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'");
    server.send(200, "text/html; charset=utf-8", html);
}

void Portal::save() {
    if (!authorize()) return;
    if (!server.hasArg("csrf") || server.arg("csrf") != csrf) {
        server.send(403, "text/plain", "Invalid form token. Reload the page.");
        return;
    }
    Settings next = current;
    next.ssid = server.arg("ssid").c_str();
    next.printerHost = server.arg("host").c_str();
    String port = server.arg("port");
    if (port.isEmpty() || port.length() > 5) {
        server.send(400, "text/plain", "Invalid port.");
        return;
    }
    for (size_t i = 0; i < port.length(); ++i) {
        if (port[i] < '0' || port[i] > '9') {
            server.send(400, "text/plain", "Invalid port.");
            return;
        }
    }
    next.printerPort = static_cast<unsigned int>(port.toInt());
    if (!hasSettings && !server.hasArg("openWifi") && server.arg("wifiPassword").isEmpty()) {
        server.send(400, "text/plain", "Enter a Wi-Fi password or select an open network.");
        return;
    }
    if (server.hasArg("openWifi")) next.wifiPassword.clear();
    else if (!server.arg("wifiPassword").isEmpty()) next.wifiPassword = server.arg("wifiPassword").c_str();
    if (server.hasArg("clearKey")) next.apiKey.clear();
    else if (!server.arg("apiKey").isEmpty()) next.apiKey = server.arg("apiKey").c_str();
    if (!validSettings(next)) {
        server.send(400, "text/plain", "Invalid settings. Check SSID, password, printer host and port.");
        return;
    }
    DynamicJsonDocument doc(2048);
    encodeSettings(doc, next);
    String encoded;
    serializeJson(doc, encoded);
    if (doc.overflowed() || storage.putString("settings", encoded) != encoded.length()) {
        server.send(500, "text/plain", "Could not save settings. Retry setup.");
        return;
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", "Saved. The device is restarting; reconnect to your Wi-Fi.");
    delay(500);
    ESP.restart();
}
