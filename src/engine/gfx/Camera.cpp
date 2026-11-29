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

void Camera::setTilt(float tilt) {
    // Abaixo de 0.25 o chão vira uma linha e o billboard estoura;
    // acima de 1 não é 3/4, é top-down esticado.
    m_tilt = std::clamp(tilt, 0.25f, 1.0f);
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
    const float scaleY = m_zoom * m_tilt;
    return {static_cast<float>(m_viewportWidth) / m_zoom,
            static_cast<float>(m_viewportHeight) / scaleY};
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
    const float scaleY = m_zoom * m_tilt;

    Vec2 cam = m_position;
    if (m_pixelSnap) {
        cam.x = std::floor(cam.x * m_zoom) / m_zoom;
        cam.y = std::floor(cam.y * scaleY) / scaleY;
    }

    const float halfW = static_cast<float>(m_viewportWidth) * 0.5f;
    const float halfH = static_cast<float>(m_viewportHeight) * 0.5f;

    const Mat4 view = Mat4::translation(halfW, halfH) * Mat4::scale(m_zoom, scaleY) *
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
    const float scaleY = m_zoom * m_tilt;
    return {(screen.x - halfW) / m_zoom + m_position.x,
            (screen.y - halfH) / scaleY + m_position.y};
}

Vec2 Camera::worldToScreen(const Vec2& world) const {
    const float halfW = static_cast<float>(m_viewportWidth) * 0.5f;
    const float halfH = static_cast<float>(m_viewportHeight) * 0.5f;
    const float scaleY = m_zoom * m_tilt;
    return {(world.x - m_position.x) * m_zoom + halfW,
            (world.y - m_position.y) * scaleY + halfH};
}

Rect Camera::uprightScreenRect(const Rect& worldBounds) const {
    // O sprite é desenhado com altura `h / tilt` para voltar ao tamanho
    // original depois da projeção. O topo sobe, a base fica parada.
    const float extra = worldBounds.h * (1.0f / m_tilt - 1.0f);
    const Vec2 topLeft = worldToScreen({worldBounds.x, worldBounds.y - extra});
    const Vec2 bottomRight = worldToScreen({worldBounds.right(), worldBounds.bottom()});
    return {topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y};
}

} // namespace ue
