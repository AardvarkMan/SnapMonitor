#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include "settings.h"

class Portal {
public:
    bool begin();
    void handle();
    bool startSetup();
    void stopSetup();
    bool active() const { return apActive; }
    bool configured() const { return hasSettings; }
    bool invalidStorage() const { return corruptSettings; }
    const Settings &settings() const { return current; }
    const String &setupName() const { return apName; }
    const String &setupPassword() const { return accessPassword; }

private:
    Preferences storage;
    WebServer server{80};
    Settings current;
    String accessPassword;
    String csrf;
    String apName;
    bool hasSettings = false;
    bool corruptSettings = false;
    bool apActive = false;

    bool authorize();
    void page();
    void save();
};
