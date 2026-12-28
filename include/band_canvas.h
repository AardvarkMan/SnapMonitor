#pragma once

#include <Arduino_GFX_Library.h>
#include "band_buffer.h"

class BandCanvas : public Arduino_GFX {
public:
    static constexpr int width = BandBuffer::width;
    static constexpr int height = BandBuffer::height;
    static constexpr int bandHeight = BandBuffer::bandHeight;

    BandCanvas() : Arduino_GFX(width, height) {}
    bool begin(int32_t = GFX_NOT_DEFINED) override { return true; }

    void setBand(int y) { buffer.setBand(y); }
    uint16_t *pixels() { return buffer.pixels(); }

    void writePixelPreclipped(int16_t x, int16_t y, uint16_t color) override {
        buffer.pixel(x, y, color);
    }

    void writeFillRectPreclipped(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override {
        buffer.fill(x, y, w, h, color);
    }

    void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override {
        writeFillRectPreclipped(x, y, w, 1, color);
    }

    void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override {
        writeFillRectPreclipped(x, y, 1, h, color);
    }

    void draw16bitRGBBitmap(int16_t x, int16_t y, uint16_t *bitmap,
                            int16_t w, int16_t h) override {
        buffer.bitmap(x, y, bitmap, w, h);
    }

private:
    BandBuffer buffer;
};
