#include <unity.h>
#include "status.h"
#include "settings.h"
#include "setup_policy.h"
#include "button.h"
#include "ui_state.h"
#include "telemetry.h"
#include "advanced.h"
#include "band_buffer.h"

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

void test_confirmed_completion_and_final_statistics() {
    PrinterStatus s;
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"complete","filename":"part.gcode","print_duration":600,"total_duration":750,"filament_used":1234},"virtual_sdcard":{"progress":0},"webhooks":{"state":"ready"}}}})", s));
    TEST_ASSERT_TRUE(confirmedPrintComplete(s));
    TEST_ASSERT_TRUE(s.has_progress);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 1, s.progress);
    TEST_ASSERT_FALSE(s.has_remaining);
    TEST_ASSERT_TRUE(s.has_print_duration);
    TEST_ASSERT_EQUAL(600, s.print_seconds);
    TEST_ASSERT_TRUE(s.has_elapsed);
    TEST_ASSERT_EQUAL(750, s.elapsed_seconds);
    TEST_ASSERT_TRUE(s.has_filament_used);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 1234, s.filament_used_mm);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"complete","print_duration":null,"filament_used":-1}}}})", s));
    TEST_ASSERT_TRUE(s.has_progress);
    TEST_ASSERT_FLOAT_WITHIN(0.0001, 1, s.progress);
    TEST_ASSERT_FALSE(s.has_print_duration);
    TEST_ASSERT_FALSE(s.has_elapsed);
    TEST_ASSERT_FALSE(s.has_filament_used);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"complete"},"webhooks":{"state":"shutdown"},"virtual_sdcard":{"progress":1}}}})", s));
    TEST_ASSERT_FALSE(confirmedPrintComplete(s));
    TEST_ASSERT_FALSE(s.has_progress);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"cancelled"},"virtual_sdcard":{"progress":1}}}})", s));
    TEST_ASSERT_FALSE(confirmedPrintComplete(s));
    TEST_ASSERT_FALSE(s.has_progress);
    TEST_ASSERT_TRUE(readStatus(R"({"result":{"status":{"print_stats":{"state":"error"},"virtual_sdcard":{"progress":1}}}})", s));
    TEST_ASSERT_FALSE(confirmedPrintComplete(s));
    TEST_ASSERT_FALSE(s.has_progress);
}

void test_completion_navigation_is_one_shot() {
    UiState ui;
    PrinterStatus s;
    ui.next();
    s.state = "printing";
    s.klipper_state = "ready";
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(1, ui.screen);
    s.state = "complete";
    ui.observeStatus(false, s);
    TEST_ASSERT_EQUAL(1, ui.screen);
    s.klipper_state = "shutdown";
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(1, ui.screen);
    s.klipper_state = "ready";
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(0, ui.screen);
    ui.next();
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(1, ui.screen);
    ui.observeStatus(false, PrinterStatus{});
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(1, ui.screen);
    s.state = "cancelled";
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(1, ui.screen);
    s.state = "error";
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(1, ui.screen);
    s.state = "printing";
    ui.observeStatus(true, s);
    s.state = "complete";
    ui.observeStatus(true, s);
    TEST_ASSERT_EQUAL(0, ui.screen);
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
    TEST_ASSERT_FALSE(deserializeJson(list, R"({"result":{"objects":["toolhead","extruder","extruder2","gcode_move","display_status","print_task_config","extruder3&danger","unrelated"]}})"));
    bool hasFilamentConfig = false;
    std::string query = buildOptionalQuery(list, hasFilamentConfig);
    TEST_ASSERT_TRUE(hasFilamentConfig);
    TEST_ASSERT_EQUAL_STRING("/printer/objects/query?toolhead=extruder&extruder&extruder2&gcode_move=speed,speed_factor&display_status=message", query.c_str());
    list.clear();
    TEST_ASSERT_FALSE(deserializeJson(list, R"({"result":{"objects":["toolhead"]}})"));
    buildOptionalQuery(list, hasFilamentConfig);
    TEST_ASSERT_FALSE(hasFilamentConfig);
    DynamicJsonDocument extra(2048);
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder2"},"extruder":{"temperature":19,"target":0,"power":0},"extruder2":{"extruder_index":2,"temperature":215,"target":220,"power":0.8},"gcode_move":{"speed":6000,"speed_factor":0.8},"display_status":{"message":"Another message"}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL(2, s.tool_index);
    TEST_ASSERT_FALSE(s.tool_physically_active);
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
    TEST_ASSERT_EQUAL(-1, s.tool_index);
    extra.clear();
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder"},"extruder":{"temperature":201,"target":210,"power":null},"gcode_move":{"speed":true,"speed_factor":false}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL(-1, s.tool_index);
    TEST_ASSERT_TRUE(s.has_nozzle);
    TEST_ASSERT_FALSE(s.has_nozzle_power);
    TEST_ASSERT_FALSE(s.has_feedrate);
    TEST_ASSERT_FALSE(s.has_speed);
    extra.clear();
    TEST_ASSERT_FALSE(parseOptionalStatus(extra, s));
    TEST_ASSERT_FALSE(s.details_available);
}

void test_u1_tool_and_filament_color() {
    PrinterStatus s;
    DynamicJsonDocument extra(4096);
    DynamicJsonDocument config(4096);
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder"},"extruder":{"extruder_index":0,"real_extruder_stats":["extruder2",0]},"extruder2":{"extruder_index":2,"temperature":215,"target":220}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL(2, s.tool_index);
    TEST_ASSERT_TRUE(s.tool_physically_active);
    TEST_ASSERT_TRUE(s.has_nozzle);
    TEST_ASSERT_FALSE(deserializeJson(config, R"({"result":{"status":{"print_task_config":{"filament_exist":[true,true,true,true],"filament_type":["PLA","PLA","PETG","NONE"],"filament_color_rgba":["112233FF","FFFFFFFF","A1B2C380","FFEEDDFF"]}}}})"));
    parseFilamentConfig(config, s);
    TEST_ASSERT_EQUAL_STRING("#A1B2C3", s.filament_color.c_str());
    TEST_ASSERT_EQUAL_STRING("#112233", s.filament_colors[0].c_str());
    TEST_ASSERT_EQUAL_STRING("#FFFFFF", s.filament_colors[1].c_str());
    TEST_ASSERT_TRUE(s.filament_colors[3].empty());
    s.tool_index = 3;
    parseFilamentConfig(config, s);
    TEST_ASSERT_TRUE(s.filament_color.empty());
    s.tool_index = 2;
    config["result"]["status"]["print_task_config"]["filament_exist"][2] = false;
    parseFilamentConfig(config, s);
    TEST_ASSERT_TRUE(s.filament_color.empty());
    config["result"]["status"]["print_task_config"]["filament_exist"][2] = true;
    config["result"]["status"]["print_task_config"]["filament_color_rgba"][2] = "XYZ123FF";
    parseFilamentConfig(config, s);
    TEST_ASSERT_TRUE(s.filament_color.empty());
    config["result"]["status"]["print_task_config"]["filament_color_rgba"][2] = "112233FF";
    config["result"]["status"]["print_task_config"].remove("filament_exist");
    parseFilamentConfig(config, s);
    TEST_ASSERT_TRUE(s.filament_color.empty());
    extra.clear();
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder"},"extruder":{"extruder_index":0,"real_extruder_stats":["extruder",1]}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL(-1, s.tool_index);
    TEST_ASSERT_FALSE(s.tool_physically_active);
    parseFilamentConfig(config, s);
    TEST_ASSERT_TRUE(s.filament_color.empty());
    extra.clear();
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder"},"extruder":{"extruder_index":0,"real_extruder_stats":["extruder",2]}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL(-1, s.tool_index);
    extra.clear();
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder"},"extruder":{"extruder_index":true}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL(-1, s.tool_index);
    extra.clear();
    TEST_ASSERT_FALSE(deserializeJson(extra, R"({"result":{"status":{"toolhead":{"extruder":"extruder"},"extruder":{"extruder_index":0}}}})"));
    TEST_ASSERT_TRUE(parseOptionalStatus(extra, s));
    TEST_ASSERT_EQUAL(0, s.tool_index);
    TEST_ASSERT_FALSE(s.tool_physically_active);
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
    ui.next();
    ui.next();
    ui.home();
    TEST_ASSERT_EQUAL(0, ui.screen);
    for (int i = 0; i < 12; ++i) ui.next();
    TEST_ASSERT_EQUAL(0, ui.screen);
    TEST_ASSERT_FALSE(printerDataStale(true, 30000, 0));
    TEST_ASSERT_TRUE(printerDataStale(true, 30001, 0));
    TEST_ASSERT_FALSE(printerDataStale(false, 50000, 0));
    TEST_ASSERT_TRUE(printerDataStale(true, 30000, UINT32_MAX));
}

void test_finish_time_and_alerts() {
    FinishTime finish = estimateFinishUtc("Sat, 26 Dec 2026 23:50:30 GMT", true, true, 1200);
    TEST_ASSERT_TRUE(finish.available);
    TEST_ASSERT_EQUAL(0, finish.hour);
    TEST_ASSERT_EQUAL(10, finish.minute);
    TEST_ASSERT_EQUAL(1, finish.days);
    TEST_ASSERT_FALSE(estimateFinishUtc("Sat, 26 Dec 2026 23:50:30 GMT", false, true, 60).available);
    TEST_ASSERT_FALSE(estimateFinishUtc("Sat, 26 Dec 2026 23:50:30 GMT", true, false, 60).available);
    TEST_ASSERT_FALSE(estimateFinishUtc("Sat, 31 Feb 2026 23:50:30 GMT", true, true, 60).available);
    TEST_ASSERT_FALSE(estimateFinishUtc("Sat, 26 Dec 1970 23:50:30 GMT", true, true, 60).available);
    TEST_ASSERT_FALSE(estimateFinishUtc("Sat, 26 Dec 2026 23:50:30 PST", true, true, 60).available);
    TEST_ASSERT_FALSE(estimateFinishUtc("", true, true, 60).available);
    TEST_ASSERT_TRUE(estimateFinishUtc("Thu, 29 Feb 2024 12:00:00 GMT", true, true, 0).available);
    TEST_ASSERT_TRUE(printerAlert(false, "printing", "ready") == PrinterAlert::Offline);
    TEST_ASSERT_TRUE(printerAlert(true, "paused", "ready") == PrinterAlert::Paused);
    TEST_ASSERT_TRUE(printerAlert(true, "printing", "shutdown") == PrinterAlert::Error);
    TEST_ASSERT_TRUE(printerAlert(true, "complete", "ready") == PrinterAlert::Complete);
    TEST_ASSERT_TRUE(printerAlert(true, "printing", "ready") == PrinterAlert::None);
}

void test_temperature_history_and_idle_policy() {
    TemperatureHistory history;
    history.add(1000, 0, true, 205, true, 60);
    history.add(6000, 0, true, 210, true, 61);
    TEST_ASSERT_EQUAL(2, history.count);
    TEST_ASSERT_TRUE(history.at(0).hasNozzle);
    history.add(11000, 1, true, 220, true, 62);
    TEST_ASSERT_FALSE(history.at(0).hasNozzle);
    TEST_ASSERT_TRUE(history.at(0).hasBed);
    TEST_ASSERT_TRUE(history.at(2).hasNozzle);
    history.add(16000, -1, true, 200, false, 0);
    TEST_ASSERT_FALSE(history.at(2).hasNozzle);
    TEST_ASSERT_FALSE(history.at(3).hasNozzle);
    history.add(47001, 1, true, 210, true, 60);
    TEST_ASSERT_EQUAL(1, history.count);
    history.clear();
    for (unsigned int i = 0; i < 50; ++i) history.add(i * 5000, 0, true, float(i), true, 50);
    TEST_ASSERT_EQUAL(48, history.count);
    TEST_ASSERT_EQUAL(10000, history.at(0).at);
    TEST_ASSERT_TRUE(idleDisplay(true, 59999, 0) == IdleDisplay::Awake);
    TEST_ASSERT_TRUE(idleDisplay(true, 60000, 0) == IdleDisplay::Dim);
    TEST_ASSERT_TRUE(idleDisplay(true, 180000, 0) == IdleDisplay::Screensaver);
    TEST_ASSERT_TRUE(idleDisplay(false, 180000, 0) == IdleDisplay::Awake);
    TEST_ASSERT_TRUE(idleDisplay(true, 59999, UINT32_MAX) == IdleDisplay::Dim);
}

void test_printer_idle_sleep_and_wake() {
    TEST_ASSERT_TRUE(sleepEligible(true, false, "standby", "ready", 0));
    TEST_ASSERT_TRUE(sleepEligible(true, false, "complete", "ready", -1));
    TEST_ASSERT_TRUE(sleepEligible(true, false, "cancelled", "", 0));
    TEST_ASSERT_FALSE(sleepEligible(true, false, "printing", "ready", 0));
    TEST_ASSERT_FALSE(sleepEligible(true, false, "paused", "ready", 0));
    TEST_ASSERT_FALSE(sleepEligible(true, false, "error", "ready", 0));
    TEST_ASSERT_FALSE(sleepEligible(true, false, "complete", "shutdown", 0));
    TEST_ASSERT_FALSE(sleepEligible(true, false, "complete", "ready", 1));
    TEST_ASSERT_FALSE(sleepEligible(false, false, "standby", "ready", 0));
    TEST_ASSERT_FALSE(sleepEligible(true, true, "standby", "ready", 0));

    IdleSleep sleep;
    TEST_ASSERT_FALSE(sleep.update(true, false, 100));
    TEST_ASSERT_FALSE(sleep.update(true, true, 1800000));
    TEST_ASSERT_FALSE(sleep.update(true, false, 3600099));
    TEST_ASSERT_TRUE(sleep.update(true, false, 3600100));
    TEST_ASSERT_FALSE(sleep.update(true, true, 3600200));
    TEST_ASSERT_FALSE(sleep.update(true, false, 3660199));
    TEST_ASSERT_TRUE(sleep.update(true, false, 3660200));
    TEST_ASSERT_FALSE(sleep.update(false, false, 3660201));
    TEST_ASSERT_FALSE(sleep.update(true, false, 3660202));
    TEST_ASSERT_FALSE(sleep.update(true, false, 7260201));
    TEST_ASSERT_TRUE(sleep.update(true, false, 7260202));
    TEST_ASSERT_TRUE(sleep.update(true, false, 100));
    TEST_ASSERT_FALSE(sleep.update(false, false, 101));

    IdleSleep wrap;
    TEST_ASSERT_FALSE(wrap.update(true, false, UINT32_MAX - 100));
    TEST_ASSERT_FALSE(wrap.update(true, false, 3599898));
    TEST_ASSERT_TRUE(wrap.update(true, false, 3599899));
    TEST_ASSERT_FALSE(wrap.update(true, true, UINT32_MAX - 20));
    TEST_ASSERT_FALSE(wrap.update(true, false, 59978));
    TEST_ASSERT_TRUE(wrap.update(true, false, 59979));
}

void test_band_buffer_clipping_and_bitmap() {
    BandBuffer band;
    band.setBand(16);
    band.fill(0, 0, 320, 170, 1);
    band.fill(-2, 14, 5, 5, 2);
    TEST_ASSERT_EQUAL(2, band.pixels()[0]);
    TEST_ASSERT_EQUAL(2, band.pixels()[2]);
    TEST_ASSERT_EQUAL(1, band.pixels()[3]);
    TEST_ASSERT_EQUAL(2, band.pixels()[2 * 320 + 2]);
    TEST_ASSERT_EQUAL(1, band.pixels()[3 * 320 + 2]);
    band.pixel(319, 31, 3);
    band.pixel(319, 32, 4);
    TEST_ASSERT_EQUAL(3, band.pixels()[15 * 320 + 319]);
    uint16_t bitmap[] = {10, 11, 12, 13, 14, 15, 16, 17, 18};
    band.bitmap(-1, 15, bitmap, 3, 3);
    TEST_ASSERT_EQUAL(14, band.pixels()[0]);
    TEST_ASSERT_EQUAL(15, band.pixels()[1]);
    TEST_ASSERT_EQUAL(17, band.pixels()[320]);
    TEST_ASSERT_EQUAL(18, band.pixels()[321]);
    band.setBand(160);
    band.fill(0, 0, 320, 170, 7);
    band.pixel(0, 170, 8);
    TEST_ASSERT_EQUAL(7, band.pixels()[9 * 320]);
}

void test_advanced_discovery_and_status() {
    DynamicJsonDocument doc(8192);
    TEST_ASSERT_FALSE(deserializeJson(doc, R"({"result":{"objects":["extruder","filament_motion_sensor e0_filament","filament_feed left","fan","fan&danger","defect_detection","unknown"]}})"));
    TEST_ASSERT_EQUAL_STRING("/printer/objects/query?extruder&filament_motion_sensor%20e0_filament&filament_feed%20left&fan&defect_detection", buildAdvancedQuery(doc).c_str());
    doc.clear();
    TEST_ASSERT_FALSE(deserializeJson(doc, R"({"result":{"status":{
        "filament_motion_sensor e0_filament":{"enabled":true,"filament_detected":false},
        "filament_motion_sensor e1_filament":{"enabled":false,"filament_detected":true},
        "filament_motion_sensor e2_filament":{"enabled":true},
        "filament_feed left":{"extruder0":{"module_exist":true,"disable_auto":false,"channel_error":"jam"}},
        "print_task_config":{"filament_vendor":["Vendor"],"filament_type":["PLA"]},
        "extruder":{"extruder_index":0,"temperature":212,"switch_count":12,"error_count":2},
        "extruder1":{"extruder_index":2,"temperature":200,"target":210},
        "temperature_sensor cavity":{"temperature":36.5},"fan":{"speed":0.5},
        "fan_generic cavity_fan":{"speed":1.1},"print_stats":{"filament_used":1234},
        "defect_detection":{"main_enable":true,"clean_bed":{"enable":false,"sensitivity":"high"},"noodle":{"enable":true}},
        "exception_manager":{"exceptions":[{"id":1,"index":2,"code":3,"level":4,"message":"blocked"}]}
    }}})"));
    AdvancedStatus s;
    TEST_ASSERT_TRUE(parseAdvancedStatus(doc, s));
    TEST_ASSERT_EQUAL(0, s.tools[0].sensor);
    TEST_ASSERT_EQUAL(2, s.tools[1].sensor);
    TEST_ASSERT_EQUAL(-1, s.tools[2].sensor);
    TEST_ASSERT_EQUAL(1, s.tools[0].feeder);
    TEST_ASSERT_EQUAL(0, s.tools[0].automatic);
    TEST_ASSERT_EQUAL_STRING("jam", s.tools[0].feederError.c_str());
    TEST_ASSERT_EQUAL_STRING("Vendor", s.tools[0].vendor.c_str());
    TEST_ASSERT_EQUAL_STRING("PLA", s.tools[0].material.c_str());
    TEST_ASSERT_TRUE(s.tools[0].hasTemperature);
    TEST_ASSERT_FALSE(s.tools[0].hasTarget);
    TEST_ASSERT_FALSE(s.tools[1].hasTemperature);
    TEST_ASSERT_EQUAL(12, s.tools[0].switches);
    TEST_ASSERT_EQUAL(2, s.tools[0].errors);
    TEST_ASSERT_TRUE(s.hasChamber);
    TEST_ASSERT_TRUE(s.hasPartFan);
    TEST_ASSERT_FALSE(s.hasChamberFan);
    TEST_ASSERT_TRUE(s.hasUsed);
    TEST_ASSERT_EQUAL(1, s.ai);
    TEST_ASSERT_EQUAL(0, s.aiChecks[0]);
    TEST_ASSERT_EQUAL(1, s.aiChecks[1]);
    TEST_ASSERT_EQUAL(-1, s.aiChecks[2]);
    TEST_ASSERT_EQUAL_STRING("high", s.aiSensitivity[0].c_str());
    TEST_ASSERT_EQUAL(1, s.exceptionCount);
    TEST_ASSERT_EQUAL(3, s.exceptions[0].code);
    TEST_ASSERT_EQUAL_STRING("blocked", s.exceptions[0].message.c_str());
    doc.clear();
    TEST_ASSERT_FALSE(parseAdvancedStatus(doc, s));
    TEST_ASSERT_EQUAL(-1, s.tools[0].sensor);
    TEST_ASSERT_EQUAL(-1, s.exceptionCount);
}

void test_job_metadata_mapping_and_paths() {
    DynamicJsonDocument doc(4096);
    TEST_ASSERT_FALSE(deserializeJson(doc, R"({"result":{"filename":"jobs/a b.gcode","estimated_time":1200,"filament_total":4321,"filament_weight":[1.5,2,3,4],"thumbnails":[{"width":96,"height":96,"size":6608,"relative_path":".thumbs/a b.png"}]}})"));
    JobMetadata job;
    TEST_ASSERT_FALSE(parseJobMetadata(doc, "other.gcode", job));
    TEST_ASSERT_TRUE(parseJobMetadata(doc, "jobs/a b.gcode", job));
    TEST_ASSERT_TRUE(job.hasEstimatedTime);
    TEST_ASSERT_EQUAL(1200, job.estimatedTime);
    TEST_ASSERT_TRUE(job.hasTotalMm);
    TEST_ASSERT_EQUAL_STRING("jobs/.thumbs/a b.png", job.thumbnailPath.c_str());
    TEST_ASSERT_EQUAL_STRING("jobs/.thumbs/a%20b.png", urlEncode(job.thumbnailPath, true).c_str());
    TEST_ASSERT_EQUAL_STRING("jobs%2Fa%20b.gcode", urlEncode("jobs/a b.gcode", false).c_str());
    AdvancedStatus advanced{};
    advanced.mapCount = 4;
    advanced.map[0] = 2; advanced.map[1] = 1; advanced.map[2] = 2; advanced.map[3] = 0;
    double weights[4];
    TEST_ASSERT_TRUE(plannedToolWeights(job, advanced, weights));
    TEST_ASSERT_FLOAT_WITHIN(0.001, 4, weights[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 2, weights[1]);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 4.5, weights[2]);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 0, weights[3]);
    advanced.mapCount = 3;
    TEST_ASSERT_FALSE(plannedToolWeights(job, advanced, weights));
    doc["result"]["thumbnails"][0]["relative_path"] = "../secret.png";
    doc["result"]["filament_weight"][1] = -1;
    TEST_ASSERT_TRUE(parseJobMetadata(doc, "jobs/a b.gcode", job));
    TEST_ASSERT_TRUE(job.thumbnailPath.empty());
    TEST_ASSERT_EQUAL(0, job.weightCount);
    TEST_ASSERT_FALSE(safeRelativePath("/absolute"));
    TEST_ASSERT_FALSE(safeRelativePath("a/../b"));
    TEST_ASSERT_FALSE(safeRelativePath("a//b"));
    TEST_ASSERT_FALSE(safeRelativePath("a\\b"));
    TEST_ASSERT_TRUE(safeRelativePath("a/.thumbs/b.png"));
}

void test_thumbnail_structure_validation() {
    uint8_t png[] = {
        137,80,78,71,13,10,26,10,
        0,0,0,13,'I','H','D','R',0,0,0,96,0,0,0,96,8,6,0,0,0,0,0,0,0,
        0,0,0,1,'I','D','A','T',0,0,0,0,0,
        0,0,0,0,'I','E','N','D',0,0,0,0
    };
    TEST_ASSERT_TRUE(validThumbnailPng(png, sizeof(png)));
    TEST_ASSERT_FALSE(validThumbnailPng(png, sizeof(png) - 1));
    png[19] = 95;
    TEST_ASSERT_FALSE(validThumbnailPng(png, sizeof(png)));
    png[19] = 96;
    png[28] = 1;
    TEST_ASSERT_FALSE(validThumbnailPng(png, sizeof(png)));
    png[28] = 0;
    png[25] = 3;
    TEST_ASSERT_FALSE(validThumbnailPng(png, sizeof(png)));
    png[25] = 6;
    png[33] = 255;
    TEST_ASSERT_FALSE(validThumbnailPng(png, sizeof(png)));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_printing_and_paused_estimates);
    RUN_TEST(test_missing_invalid_or_inactive_values);
    RUN_TEST(test_confirmed_completion_and_final_statistics);
    RUN_TEST(test_completion_navigation_is_one_shot);
    RUN_TEST(test_settings_validation);
    RUN_TEST(test_settings_round_trip_and_corruption);
    RUN_TEST(test_setup_timeout_and_recovery);
    RUN_TEST(test_optional_printer_fields_and_discovery);
    RUN_TEST(test_u1_tool_and_filament_color);
    RUN_TEST(test_navigation_and_setup_button);
    RUN_TEST(test_finish_time_and_alerts);
    RUN_TEST(test_temperature_history_and_idle_policy);
    RUN_TEST(test_printer_idle_sleep_and_wake);
    RUN_TEST(test_band_buffer_clipping_and_bitmap);
    RUN_TEST(test_advanced_discovery_and_status);
    RUN_TEST(test_job_metadata_mapping_and_paths);
    RUN_TEST(test_thumbnail_structure_validation);
    return UNITY_END();
}
