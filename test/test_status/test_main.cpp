#include <unity.h>
#include "status.h"
#include "settings.h"
#include "setup_policy.h"
#include "button.h"
#include "ui_state.h"

void setUp() {}
void tearDown() {}

static bool readStatus(const char *json, PrinterStatus &status) {
    DynamicJsonDocument doc(4096);
    if (deserializeJson(doc, json)) return false;
    return parseStatus(doc, status);
}

void test_printing_and_paused_estimates() {
    PrinterStatus s;
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"printing","filename":"part.gcode","print_duration":600,"info":{"current_layer":4,"total_layer":20}},"virtual_sdcard":{"progress":0.25},"webhooks":{"state":"ready"},"heater_bed":{"temperature":55.5,"target":60}}}})", s));
    TEST_ASSERT_EQUAL_STRING("part.gcode", s.filename.c_str());
    TEST_ASSERT_TRUE(s.has_progress);
    TEST_ASSERT_TRUE(s.has_remaining);
    TEST_ASSERT_EQUAL(1800, s.remaining_seconds);
    TEST_ASSERT_TRUE(s.has_bed);
    TEST_ASSERT_TRUE(s.has_layer);
    TEST_ASSERT_EQUAL(4, s.current_layer);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"paused","print_duration":600},"virtual_sdcard":{"progress":0.5}}}})", s));
    TEST_ASSERT_TRUE(s.has_remaining);
    TEST_ASSERT_EQUAL(600, s.remaining_seconds);
    TEST_ASSERT_FALSE(s.has_bed);
    TEST_ASSERT_FALSE(s.has_layer);
}

void test_missing_invalid_or_inactive_values() {
    PrinterStatus s;
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"printing","print_duration":600},"virtual_sdcard":{"progress":0}}}})", s));
    TEST_ASSERT_TRUE(s.has_progress);
    TEST_ASSERT_FALSE(s.has_remaining);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"printing","print_duration":600},"virtual_sdcard":{"progress":1.5}}}})", s));
    TEST_ASSERT_FALSE(s.has_progress);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"standby","print_duration":600},"virtual_sdcard":{"progress":0.5}}}})", s));
    TEST_ASSERT_FALSE(s.has_progress);
    TEST_ASSERT_FALSE(s.has_remaining);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"printing","print_duration":null},"virtual_sdcard":{"progress":0.5}}}})", s));
    TEST_ASSERT_FALSE(s.has_remaining);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"printing","print_duration":59},"virtual_sdcard":{"progress":0.5}}}})", s));
    TEST_ASSERT_FALSE(s.has_remaining);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"complete","print_duration":600},"virtual_sdcard":{"progress":1}}}})", s));
    TEST_ASSERT_TRUE(s.has_progress);
    TEST_ASSERT_FALSE(s.has_remaining);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"printing","print_duration":600},"virtual_sdcard":{"progress":true}}}})", s));
    TEST_ASSERT_FALSE(s.has_progress);
    TEST_ASSERT_FALSE(readStatus(R"({"result":{"status":{"virtual_sdcard":{"progress":0.5}}}})", s));
}

void test_settings_validation() {
    Settings s;
    s.ssid = "Home";
    s.wifiPassword = "password";
    s.printerHost = "192.168.1.42";
    TEST_ASSERT_TRUE(validSettings(s));
    s.wifiPassword = "short";
    TEST_ASSERT_FALSE(validSettings(s));
    s.wifiPassword.clear();
    TEST_ASSERT_TRUE(validSettings(s));
    s.printerHost = "http://printer";
    TEST_ASSERT_FALSE(validSettings(s));
    s.printerHost = "printer.local";
    s.printerPort = 0;
    TEST_ASSERT_FALSE(validSettings(s));
    s.printerPort = 65536;
    TEST_ASSERT_FALSE(validSettings(s));
    s.printerPort = 80;
    s.apiKey = "invalid\nheader";
    TEST_ASSERT_FALSE(validSettings(s));
    TEST_ASSERT_TRUE(validPortalHost("192.168.4.1", "192.168.4.1", ""));
    TEST_ASSERT_TRUE(validPortalHost("192.168.1.7:80", "", "192.168.1.7"));
    TEST_ASSERT_FALSE(validPortalHost("attacker.example", "192.168.4.1", "192.168.1.7"));
    TEST_ASSERT_FALSE(validPortalHost("192.168.4.1", "", "192.168.1.7"));
}

void test_settings_round_trip_and_corruption() {
    Settings original;
    original.ssid = "Network & home";
    original.wifiPassword = "pass\"word";
    original.printerHost = "printer.local";
    original.printerPort = 7125;
    original.apiKey = "secret";
    DynamicJsonDocument doc(2048);
    encodeSettings(doc, original);
    Settings decoded;
    TEST_ASSERT_TRUE(decodeSettings(doc, decoded));
    TEST_ASSERT_EQUAL_STRING(original.ssid.c_str(), decoded.ssid.c_str());
    TEST_ASSERT_EQUAL_STRING(original.wifiPassword.c_str(), decoded.wifiPassword.c_str());
    TEST_ASSERT_EQUAL_STRING(original.apiKey.c_str(), decoded.apiKey.c_str());
    TEST_ASSERT_EQUAL(7125, decoded.printerPort);
    doc.remove("wifiPassword");
    TEST_ASSERT_FALSE(decodeSettings(doc, decoded));
    TEST_ASSERT_EQUAL_STRING(original.ssid.c_str(), decoded.ssid.c_str());
}

void test_setup_timeout_and_recovery() {
    TEST_ASSERT_FALSE(autoSetupDue(false, false, false, 30000, 0));
    TEST_ASSERT_FALSE(autoSetupDue(true, false, false, 29999, 0));
    TEST_ASSERT_TRUE(autoSetupDue(true, false, false, 30000, 0));
    TEST_ASSERT_FALSE(autoSetupDue(true, true, true, 600001, 0));
    TEST_ASSERT_FALSE(autoSetupDue(true, false, true, 600001, 0));
    TEST_ASSERT_TRUE(autoSetupDue(true, false, false, 30000, 0));
    TEST_ASSERT_FALSE(setupExpired(true, 599999, 0));
    TEST_ASSERT_TRUE(setupExpired(true, 600000, 0));
    TEST_ASSERT_FALSE(setupExpired(false, 600000, 0));
    TEST_ASSERT_TRUE(setupExpired(true, 599990, UINT32_MAX - 9));
}

void test_optional_printer_fields_and_discovery() {
    PrinterStatus s;
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"printing","total_duration":750,"message":"Paused by user"},"heater_bed":{"temperature":55.5,"target":60,"power":0.4}}}})", s));
    TEST_ASSERT_TRUE(s.has_elapsed);
    TEST_ASSERT_EQUAL(750, s.elapsed_seconds);
    TEST_ASSERT_TRUE(s.has_bed_power);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 0.4, s.bed_power);
    DynamicJsonDocument list(2048);
    TEST_ASSERT_FALSE(deserializeJson(list, R"({"result":{"objects":["toolhead","extruder","extruder2","gcode_move","display_status","extruder3&danger","unrelated"]}})"));
    std::string query = buildOptionalQuery(list);
    TEST_ASSERT_EQUAL_STRING("/printer/objects/query?toolhead=extruder&extruder=temperature,target,power&extruder2=temperature,target,power&gcode_move=speed,speed_factor&display_status=message", query.c_str());
    DynamicJsonDocument extra(2048);
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder2"},"extruder":{"temperature":19,"target":0,"power":0},"extruder2":{"temperature":215,"target":220,"power":0.8},"gcode_move":{"speed":6000,"speed_factor":0.8},"display_status":{"message":"Another message"}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL_STRING("extruder2", s.active_tool.c_str());
    TEST_ASSERT_TRUE(s.has_nozzle);
    TEST_ASSERT_EQUAL(215, int(s.nozzle_temperature));
    TEST_ASSERT_TRUE(s.has_nozzle_power);
    TEST_ASSERT_TRUE(s.has_speed);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 0.8, s.speed_factor);
    TEST_ASSERT_TRUE(s.has_feedrate);
    TEST_ASSERT_EQUAL(6000, int(s.feedrate));
    TEST_ASSERT_EQUAL_STRING("Paused by user", s.message.c_str());
    extra.clear();
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"unknown"},"gcode_move":{"speed_factor":null}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_FALSE(s.has_nozzle);
    TEST_ASSERT_FALSE(s.has_speed);
    TEST_ASSERT_FALSE(s.has_feedrate);
    TEST_ASSERT_TRUE(s.active_tool.empty());
    extra.clear();
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder"},"extruder":{"temperature":201,"target":210,"power":null},"gcode_move":{"speed":true,"speed_factor":false}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL_STRING("extruder", s.active_tool.c_str());
    TEST_ASSERT_TRUE(s.has_nozzle);
    TEST_ASSERT_FALSE(s.has_nozzle_power);
    TEST_ASSERT_FALSE(s.has_feedrate);
    TEST_ASSERT_FALSE(s.has_speed);
    extra.clear();
    TEST_ASSERT_FALSE(parseOptionalStatus(extra, s));
    TEST_ASSERT_FALSE(s.details_available);
}

void test_navigation_and_setup_button() {
    Button boot(5000);
    TEST_ASSERT_TRUE(boot.update(true, 0) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(true, 40) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(false, 100) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(false, 140) == ButtonEvent::Short);
    TEST_ASSERT_TRUE(boot.update(true, 1000) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(true, 1040) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(true, 6039) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(true, 6040) == ButtonEvent::Long);
    TEST_ASSERT_TRUE(boot.update(true, 7000) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(false, 7100) == ButtonEvent::None);
    TEST_ASSERT_TRUE(boot.update(false, 7140) == ButtonEvent::None);
    Button next;
    TEST_ASSERT_TRUE(next.update(true, 0) == ButtonEvent::None);
    TEST_ASSERT_TRUE(next.update(false, 10) == ButtonEvent::None);
    TEST_ASSERT_TRUE(next.update(true, 20) == ButtonEvent::None);
    TEST_ASSERT_TRUE(next.update(true, 60) == ButtonEvent::None);
    TEST_ASSERT_TRUE(next.update(false, 70) == ButtonEvent::None);
    TEST_ASSERT_TRUE(next.update(false, 110) == ButtonEvent::Short);
    UiState ui;
    ui.toggleSize();
    for (int i = 0; i < 4; ++i) ui.next();
    TEST_ASSERT_EQUAL(0, ui.screen);
    TEST_ASSERT_TRUE(ui.large);
    TEST_ASSERT_FALSE(printerDataStale(true, 30000, 0));
    TEST_ASSERT_TRUE(printerDataStale(true, 30001, 0));
    TEST_ASSERT_FALSE(printerDataStale(false, 50000, 0));
    TEST_ASSERT_TRUE(printerDataStale(true, 30000, UINT32_MAX));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_printing_and_paused_estimates);
    RUN_TEST(test_missing_invalid_or_inactive_values);
    RUN_TEST(test_settings_validation);
    RUN_TEST(test_settings_round_trip_and_corruption);
    RUN_TEST(test_setup_timeout_and_recovery);
    RUN_TEST(test_optional_printer_fields_and_discovery);
    RUN_TEST(test_navigation_and_setup_button);
    return UNITY_END();
}
