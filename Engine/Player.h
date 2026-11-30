#pragma once
#include "Input.h"
#include "MathUtils.h"

struct Grid;

struct Player {
    Vec2 pos;
    Vec2 velocity;
    float rotation = 0.0f;
    float turnSpeedDeg = 100.0f;
    float radius = 0.2f;

    Vec2 dir() const { return Vec2::fromAngle(degToRad(rotation)); }

    void update(const Input& input, const Grid& grid, float dt);
};
