#include "Player.h"
#include "Grid.h"

#include <algorithm>
#include <cmath>

static Vec2 WishDir(Vec2 input, Vec2 forward) {
    forward = forward.normalized();
    Vec2 right = Vec2(forward.y, -forward.x);

    Vec2 wishDir = forward * input.y + right * input.x;
    return wishDir.sqrMagnitude() > 0.0f ? wishDir.normalized() : Vec2(0, 0);
}

static Vec2 Accelerate(Vec2 velocity, Vec2 wishDir, float wishSpeed, float accel, float dt) {
    float currentSpeed = velocity.dot(wishDir);
    float addSpeed = wishSpeed - currentSpeed;

    if (addSpeed <= 0.0f) return velocity;

    float accelSpeed = std::min(accel * wishSpeed * dt, addSpeed);
    return velocity + wishDir * accelSpeed;
}

static Vec2 ApplyFriction(Vec2 velocity, float friction, float stopSpeed, float dt) {
    float speed = velocity.magnitude();
    if (speed < 0.0001f) return Vec2(0, 0);

    float control = std::max(speed, stopSpeed);
    float newSpeed = std::max(speed - control * friction * dt, 0.0f);
    return velocity * (newSpeed / speed);
}

void Player::update(const Input& input, const Grid& grid, float dt) {
    if (input.held(SDL_SCANCODE_RIGHT)) rotation += turnSpeedDeg * dt;
    if (input.held(SDL_SCANCODE_LEFT)) rotation -= turnSpeedDeg * dt;

    Vec2 wishDir;
    if (input.held(SDL_SCANCODE_W)) wishDir.y += 1;
    if (input.held(SDL_SCANCODE_A)) wishDir.x += 1;
    if (input.held(SDL_SCANCODE_S)) wishDir.y -= 1;
    if (input.held(SDL_SCANCODE_D)) wishDir.x -= 1;
    wishDir = WishDir(wishDir, dir());

    velocity = ApplyFriction(velocity, 6.0f, 1.0f, dt);
    velocity = Accelerate(velocity, wishDir, 2.0f, 10.0f, dt);

    Vec2 delta = velocity * dt;
    int steps = std::max(1, (int)std::ceil(delta.magnitude() / (radius * 0.5f)));
    Vec2 step = delta / (float)steps;
    for (int s = 0; s < steps; s++) {
        pos += step;
        resolveCollisions(grid);
    }
}

void Player::resolveCollisions(const Grid& grid) {
    int minX = (int)std::floor(pos.x - radius), maxX = (int)std::floor(pos.x + radius);
    int minY = (int)std::floor(pos.y - radius), maxY = (int)std::floor(pos.y + radius);

    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            if (grid.inBounds(x, y) && !grid.filled(x, y)) continue;

            Vec2 closest{ std::clamp(pos.x, (float)x, (float)x + 1.0f),
                          std::clamp(pos.y, (float)y, (float)y + 1.0f) };
            Vec2 d = pos - closest;
            float dist2 = d.sqrMagnitude();
            if (dist2 >= radius * radius || dist2 == 0.0f) continue;

            float dist = std::sqrt(dist2);
            Vec2 n = d / dist;
            pos += n * (radius - dist);

            float vn = velocity.dot(n);
            if (vn < 0.0f) velocity -= n * vn;
        }
    }
}
