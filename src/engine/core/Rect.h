#pragma once

#include "engine/core/Vec2.h"

namespace ue {

/// Retângulo alinhado aos eixos, com origem no canto superior esquerdo.
struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    constexpr Rect() = default;
    constexpr Rect(float x_, float y_, float w_, float h_) : x(x_), y(y_), w(w_), h(h_) {}
    constexpr Rect(const Vec2& pos, const Vec2& size) : x(pos.x), y(pos.y), w(size.x), h(size.y) {}

    [[nodiscard]] float right() const { return x + w; }
    [[nodiscard]] float bottom() const { return y + h; }
    [[nodiscard]] Vec2 position() const { return {x, y}; }
    [[nodiscard]] Vec2 size() const { return {w, h}; }
    [[nodiscard]] Vec2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    [[nodiscard]] Vec2 topLeft() const { return {x, y}; }

    void setPosition(const Vec2& p) { x = p.x; y = p.y; }
    void setSize(const Vec2& s) { w = s.x; h = s.y; }

    [[nodiscard]] bool intersects(const Rect& o) const {
        return x < o.right() && right() > o.x && y < o.bottom() && bottom() > o.y;
    }

    [[nodiscard]] bool contains(const Vec2& p) const {
        return p.x >= x && p.x < right() && p.y >= y && p.y < bottom();
    }

    [[nodiscard]] Rect expanded(float amount) const {
        return {x - amount, y - amount, w + amount * 2.0f, h + amount * 2.0f};
    }

    [[nodiscard]] Rect offset(const Vec2& d) const { return {x + d.x, y + d.y, w, h}; }
};

} // namespace ue
