#include <unity.h>
#include "status.h"
#include "settings.h"
#include "setup_policy.h"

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

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_printing_and_paused_estimates);
    RUN_TEST(test_missing_invalid_or_inactive_values);
    RUN_TEST(test_settings_validation);
    RUN_TEST(test_settings_round_trip_and_corruption);
    RUN_TEST(test_setup_timeout_and_recovery);
    return UNITY_END();
}
