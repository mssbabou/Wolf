#pragma once
#include <cmath>
#include <numbers>

constexpr float degToRad(float deg) { return deg * (std::numbers::pi_v<float> / 180.0f); }
constexpr float radToDeg(float rad) { return rad * (180.0f / std::numbers::pi_v<float>); }

struct Vec2 {
    float x = 0, y = 0;

    Vec2 operator+(Vec2 o) const { return { x + o.x, y + o.y }; }
    Vec2 operator-(Vec2 o) const { return { x - o.x, y - o.y }; }
    Vec2 operator*(float s) const { return { x * s, y * s }; }
    Vec2 operator/(float s) const { return { x / s, y / s }; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }

    float dot(Vec2 o) const { return x * o.x + y * o.y; }
    float cross(Vec2 o) const { return x * o.y - y * o.x; }
    float magnitude() const { return std::sqrt(dot(*this)); }
    float sqrMagnitude() const { return dot(*this); }
    Vec2 normalized() const { float l = magnitude(); return l > 0 ? *this / l : *this; }
    float angleTo(Vec2 o) const {
        return std::atan2(cross(o), dot(o));
    }
    Vec2 rotated(float rad) const {
        float c = std::cos(rad), s = std::sin(rad);
        return { x * c - y * s, x * s + y * c };
    }
    static Vec2 fromAngle(float rad) {
        return { std::sin(rad), -std::cos(rad) };
    }
};

inline Vec2 operator*(float s, Vec2 v) { return v * s; }
