#pragma once
#include <cstddef>
#include <optional>

#include "Level.h"

bool saveMap(const char* path, const Level& level);

std::optional<Level> loadMap(const char* path);
std::optional<Level> loadMapFromMemory(const void* data, size_t size);
