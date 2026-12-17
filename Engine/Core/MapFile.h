#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Level.h"

std::vector<uint8_t> serializeMap(const Level& level);
bool saveMap(const char* path, const Level& level);

std::optional<Level> loadMap(const char* path);
std::optional<Level> loadMapFromMemory(const void* data, size_t size);
