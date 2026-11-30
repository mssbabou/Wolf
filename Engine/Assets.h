#pragma once
#include <cstddef>

struct Asset {
    const unsigned char* data = nullptr;
    size_t size = 0;
};

const Asset* findAsset(const char* name);
