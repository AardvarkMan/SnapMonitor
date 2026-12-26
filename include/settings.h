#pragma once

#include <ArduinoJson.h>
#include <string>

struct Settings {
    std::string ssid;
    std::string wifiPassword;
    std::string printerHost;
    unsigned int printerPort = 80;
    std::string apiKey;
};

inline bool validPortalHost(const std::string &host, const std::string &ap,
                            const std::string &station) {
    return (!ap.empty() && (host == ap || host == ap + ":80")) ||
           (!station.empty() && (host == station || host == station + ":80"));
}

inline bool cleanText(const std::string &text) {
    for (unsigned char c : text) {
        if (c < 32 || c == 127) return false;
    }
    return true;
}

inline bool validSettings(const Settings &s) {
    if (s.ssid.empty() || s.ssid.size() > 32 || !cleanText(s.ssid) ||
        s.wifiPassword.size() > 63 ||
        (!s.wifiPassword.empty() && s.wifiPassword.size() < 8) ||
        !cleanText(s.wifiPassword) || s.printerHost.empty() ||
        s.printerHost.size() > 253 || s.printerPort < 1 || s.printerPort > 65535 ||
        s.apiKey.size() > 128 || !cleanText(s.apiKey)) return false;
    for (unsigned char c : s.printerHost) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
    }
    return true;
}

inline bool decodeSettings(JsonDocument &doc, Settings &out) {
    if (!doc["ssid"].is<const char *>() || !doc["wifiPassword"].is<const char *>() ||
        !doc["printerHost"].is<const char *>() || !doc["printerPort"].is<unsigned int>() ||
        !doc["apiKey"].is<const char *>()) return false;
    Settings s;
    s.ssid = doc["ssid"].as<const char *>();
    s.wifiPassword = doc["wifiPassword"].as<const char *>();
    s.printerHost = doc["printerHost"].as<const char *>();
    s.printerPort = doc["printerPort"].as<unsigned int>();
    s.apiKey = doc["apiKey"].as<const char *>();
    if (!validSettings(s)) return false;
    out = s;
    return true;
}

inline void encodeSettings(JsonDocument &doc, const Settings &s) {
    doc["ssid"] = s.ssid;
    doc["wifiPassword"] = s.wifiPassword;
    doc["printerHost"] = s.printerHost;
    doc["printerPort"] = s.printerPort;
    doc["apiKey"] = s.apiKey;
}
