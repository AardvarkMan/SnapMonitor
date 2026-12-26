#include <unity.h>
#include "status.h"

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

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_printing_and_paused_estimates);
    RUN_TEST(test_missing_invalid_or_inactive_values);
    return UNITY_END();
}
