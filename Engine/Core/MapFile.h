#pragma once
#include <optional>

#include "Level.h"

bool saveMap(const char* path, const Level& level);

std::optional<Level> loadMap(const char* path);
