#pragma once
#include "MathUtils.h"

struct Billboard {
    Vec2 pos;
    float width;
    int sprite;
    float flash = 0.0f;
};
