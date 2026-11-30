#pragma once
#include "Input.h"
#include "MathUtils.h"

struct Player {
    Vec2 pos;
    Vec2 velocity;
    float rotation = 0.0f;
    float turnSpeedDeg = 100.0f;

    Vec2 dir() const { return Vec2::fromAngle(degToRad(rotation)); }

    void update(const Input& input, float dt);
};
