#include "Player.h"

#include <algorithm>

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

void Player::update(const Input& input, float dt) {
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
    pos += velocity * dt;
}
