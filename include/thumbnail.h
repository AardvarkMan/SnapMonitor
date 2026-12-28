#pragma once

#include <Arduino_GFX_Library.h>
#include "advanced.h"
#include "settings.h"

bool initializeThumbnail();
void clearThumbnail();
bool loadThumbnail(const Settings &settings, const std::string &filename, const JobMetadata &job);
void beginThumbnailFrame();
void endThumbnailFrame();
bool drawThumbnail(Arduino_GFX &display, const std::string &filename, int x, int y);
