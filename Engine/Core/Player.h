#pragma once
#include "Input.h"
#include "MathUtils.h"

struct Grid;

struct Player {
    Vec2 pos;
    Vec2 velocity;
    float rotation = 0.0f;
    float turnSpeedDeg = 100.0f;
    float radius = 0.3f;

    static constexpr int MaxHealth = 100;
    int health = MaxHealth;
    float hurtTimer = 0.0f;
    float gunCooldown = 0.0f;
    float gunKick = 0.0f;

    Vec2 dir() const { return Vec2::fromAngle(degToRad(rotation)); }

    void update(const Input& input, const Grid& grid, float dt);
    void resolveCollisions(const Grid& grid);
};
