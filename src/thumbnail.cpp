#include "thumbnail.h"
#include <HTTPClient.h>
#include <PNGdec.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace {
constexpr int SIDE = 96;
constexpr int MAX_BYTES = 16384;
SemaphoreHandle_t mutex = nullptr;
uint16_t pixels[SIDE * SIDE];
uint8_t encoded[MAX_BYTES];
PNG decoder;
std::string cachedFilename;
bool ready = false;
bool frameLocked = false;
int decodedLines = 0;

int drawLine(PNGDRAW *line) {
    if (line->y < 0 || line->y >= SIDE || line->iWidth != SIDE) return 0;
    decoder.getLineAsRGB565(line, pixels + line->y * SIDE, PNG_RGB565_LITTLE_ENDIAN, 0x00180808);
    ++decodedLines;
    return 1;
}
}

bool initializeThumbnail() {
    mutex = xSemaphoreCreateMutex();
    return mutex != nullptr;
}

void clearThumbnail() {
    if (mutex && xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) {
        ready = false;
        cachedFilename.clear();
        xSemaphoreGive(mutex);
    }
}

bool loadThumbnail(const Settings &settings, const std::string &filename, const JobMetadata &job) {
    if (!mutex || !safeRelativePath(job.thumbnailPath) || job.thumbnailSize <= 0 ||
        job.thumbnailSize > MAX_BYTES) return false;
    clearThumbnail();
    WiFiClient client;
    HTTPClient http;
    String url = String("http://") + settings.printerHost.c_str() + ":" + String(settings.printerPort) +
                 "/server/files/gcodes/" + urlEncode(job.thumbnailPath, true).c_str();
    http.setConnectTimeout(4000);
    http.setTimeout(4000);
    http.useHTTP10(true);
    if (!http.begin(client, url)) return false;
    if (!settings.apiKey.empty()) http.addHeader("X-Api-Key", settings.apiKey.c_str());
    int code = http.GET();
    int length = http.getSize();
    bool ok = code == HTTP_CODE_OK && (length < 0 || length == job.thumbnailSize);
    size_t read = 0;
    uint32_t started = millis();
    while (ok && read < size_t(job.thumbnailSize) && uint32_t(millis() - started) < 4000) {
        int available = client.available();
        if (available > 0) {
            size_t remaining = size_t(job.thumbnailSize) - read;
            size_t count = size_t(available) < remaining ? size_t(available) : remaining;
            int amount = client.read(encoded + read, count);
            if (amount > 0) read += size_t(amount);
            else ok = false;
        } else if (!client.connected()) {
            break;
        } else {
            delay(1);
        }
    }
    http.end();
    if (!ok || read != size_t(job.thumbnailSize) || !validThumbnailPng(encoded, read)) return false;
    if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE) return false;
    decodedLines = 0;
    int opened = decoder.openRAM(encoded, job.thumbnailSize, drawLine);
    ok = opened == PNG_SUCCESS && decoder.getWidth() == SIDE && decoder.getHeight() == SIDE &&
         !decoder.isInterlaced() && decoder.decode(nullptr, PNG_CHECK_CRC) == PNG_SUCCESS &&
         decodedLines == SIDE;
    decoder.close();
    if (ok) { cachedFilename = filename; ready = true; }
    xSemaphoreGive(mutex);
    return ok;
}

void beginThumbnailFrame() {
    frameLocked = mutex && xSemaphoreTake(mutex, 0) == pdTRUE;
}

void endThumbnailFrame() {
    if (frameLocked) xSemaphoreGive(mutex);
    frameLocked = false;
}

bool drawThumbnail(Arduino_GFX &display, const std::string &filename, int x, int y) {
    if (!frameLocked) return false;
    bool matches = ready && filename == cachedFilename;
    if (matches) display.draw16bitRGBBitmap(x, y, pixels, SIDE, SIDE);
    return matches;
}
