#include "engine/gfx/Camera.h"

#include <algorithm>
#include <cmath>

namespace ue {

void Camera::setViewport(int width, int height) {
    m_viewportWidth = std::max(1, width);
    m_viewportHeight = std::max(1, height);
    clampToBounds();
}

void Camera::setZoom(float zoom) {
    m_zoom = std::max(0.25f, zoom);
    clampToBounds();
}

void Camera::setPosition(const Vec2& position) {
    m_position = position;
    clampToBounds();
}

void Camera::snapTo(const Vec2& target) { setPosition(target); }

void Camera::follow(const Vec2& target, float dt, float smoothing) {
    // Interpolação independente de framerate.
    const float t = 1.0f - std::exp(-smoothing * dt);
    m_position = Vec2::lerp(m_position, target, std::clamp(t, 0.0f, 1.0f));
    clampToBounds();
}

void Camera::setWorldBounds(const Rect& bounds) {
    m_bounds = bounds;
    m_hasBounds = bounds.w > 0.0f && bounds.h > 0.0f;
    clampToBounds();
}

Vec2 Camera::size() const {
    return {static_cast<float>(m_viewportWidth) / m_zoom, static_cast<float>(m_viewportHeight) / m_zoom};
}

void Camera::clampToBounds() {
    if (!m_hasBounds) {
        return;
    }

    const Vec2 view = size();
    const float halfW = view.x * 0.5f;
    const float halfH = view.y * 0.5f;

    // Se o mundo for menor que a tela, centraliza em vez de travar na borda.
    if (m_bounds.w <= view.x) {
        m_position.x = m_bounds.x + m_bounds.w * 0.5f;
    } else {
        m_position.x = std::clamp(m_position.x, m_bounds.x + halfW, m_bounds.right() - halfW);
    }

    if (m_bounds.h <= view.y) {
        m_position.y = m_bounds.y + m_bounds.h * 0.5f;
    } else {
        m_position.y = std::clamp(m_position.y, m_bounds.y + halfH, m_bounds.bottom() - halfH);
    }
}

Mat4 Camera::viewProjection() const {
    Vec2 cam = m_position;
    if (m_pixelSnap) {
        cam.x = std::floor(cam.x * m_zoom) / m_zoom;
        cam.y = std::floor(cam.y * m_zoom) / m_zoom;
    }

    const float halfW = static_cast<float>(m_viewportWidth) * 0.5f;
    const float halfH = static_cast<float>(m_viewportHeight) * 0.5f;

    const Mat4 view = Mat4::translation(halfW, halfH) * Mat4::scale(m_zoom, m_zoom) *
                      Mat4::translation(-cam.x, -cam.y);

    return Mat4::ortho(0.0f, static_cast<float>(m_viewportWidth),
                       static_cast<float>(m_viewportHeight), 0.0f) * view;
}

Rect Camera::visibleRect() const {
    const Vec2 view = size();
    return {m_position.x - view.x * 0.5f, m_position.y - view.y * 0.5f, view.x, view.y};
}

Vec2 Camera::screenToWorld(const Vec2& screen) const {
    const float halfW = static_cast<float>(m_viewportWidth) * 0.5f;
    const float halfH = static_cast<float>(m_viewportHeight) * 0.5f;
    return {(screen.x - halfW) / m_zoom + m_position.x, (screen.y - halfH) / m_zoom + m_position.y};
}

Vec2 Camera::worldToScreen(const Vec2& world) const {
    const float halfW = static_cast<float>(m_viewportWidth) * 0.5f;
    const float halfH = static_cast<float>(m_viewportHeight) * 0.5f;
    return {(world.x - m_position.x) * m_zoom + halfW, (world.y - m_position.y) * m_zoom + halfH};
}

} // namespace ue
