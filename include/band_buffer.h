#pragma once

#include <algorithm>
#include <stdint.h>

class BandBuffer {
public:
    static constexpr int width = 320;
    static constexpr int height = 170;
    static constexpr int bandHeight = 16;

    void setBand(int y) { top = y; }
    uint16_t *pixels() { return buffer; }

    void pixel(int x, int y, uint16_t color) {
        if (x >= 0 && x < width && y >= top && y < top + bandHeight && y < height)
            buffer[(y - top) * width + x] = color;
    }

    void fill(int x, int y, int w, int h, uint16_t color) {
        int left = std::max(0, x);
        int right = std::min(int(width), x + w);
        int first = std::max(top, y);
        int last = std::min(std::min(int(height), top + bandHeight), y + h);
        for (int row = first; row < last && left < right; ++row)
            std::fill(buffer + (row - top) * width + left,
                      buffer + (row - top) * width + right, color);
    }

    void bitmap(int x, int y, const uint16_t *bitmap, int w, int h) {
        int left = std::max(0, x);
        int right = std::min(int(width), x + w);
        int first = std::max(top, y);
        int last = std::min(std::min(int(height), top + bandHeight), y + h);
        for (int row = first; row < last && left < right; ++row) {
            const uint16_t *source = bitmap + (row - y) * w + left - x;
            std::copy(source, source + right - left, buffer + (row - top) * width + left);
        }
    }

private:
    int top = 0;
    uint16_t buffer[width * bandHeight];
};
