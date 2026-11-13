#pragma once

#include <cmath>

namespace ue {

/// Vetor 2D. Usado para posição, tamanho, direção e UV.
struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator/(float s) const { return {x / s, y / s}; }
    Vec2 operator-() const { return {-x, -y}; }

    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(float s) { x *= s; y *= s; return *this; }

    bool operator==(const Vec2& o) const { return x == o.x && y == o.y; }

    [[nodiscard]] float dot(const Vec2& o) const { return x * o.x + y * o.y; }
    [[nodiscard]] float length() const { return std::sqrt(x * x + y * y); }
    [[nodiscard]] float lengthSquared() const { return x * x + y * y; }

    [[nodiscard]] Vec2 normalized() const {
        const float len = length();
        return len > 0.00001f ? Vec2{x / len, y / len} : Vec2{0.0f, 0.0f};
    }

    [[nodiscard]] Vec2 floored() const { return {std::floor(x), std::floor(y)}; }

    static Vec2 lerp(const Vec2& a, const Vec2& b, float t) { return a + (b - a) * t; }
};

} // namespace ue
