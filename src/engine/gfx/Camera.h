#pragma once

#include "engine/core/Mat4.h"
#include "engine/core/Rect.h"
#include "engine/core/Vec2.h"

namespace ue {

/// Câmera 2D ortográfica.
///
/// Com `pixelSnap` ligado, a translação é arredondada em passos de um
/// pixel de tela (1/zoom unidades de mundo). É o que mantém a pixel art
/// nítida sem impedir o scroll suave.
class Camera {
public:
    void setViewport(int width, int height);
    void setZoom(float zoom);
    void setPosition(const Vec2& position);
    void setPixelSnap(bool enabled) { m_pixelSnap = enabled; }
    void setWorldBounds(const Rect& bounds);

    /// Segue um alvo com suavização exponencial.
    /// `smoothing` alto = câmera mais "grudada" no alvo.
    void follow(const Vec2& target, float dt, float smoothing = 10.0f);

    /// Move instantaneamente, sem suavização.
    void snapTo(const Vec2& target);

    [[nodiscard]] Vec2 position() const { return m_position; }
    [[nodiscard]] float zoom() const { return m_zoom; }
    [[nodiscard]] int viewportWidth() const { return m_viewportWidth; }
    [[nodiscard]] int viewportHeight() const { return m_viewportHeight; }

    /// Tamanho do mundo visível, em unidades de mundo.
    [[nodiscard]] Vec2 size() const;

    [[nodiscard]] Mat4 viewProjection() const;
    [[nodiscard]] Rect visibleRect() const;

    [[nodiscard]] Vec2 screenToWorld(const Vec2& screen) const;
    [[nodiscard]] Vec2 worldToScreen(const Vec2& world) const;

private:
    void clampToBounds();

    Vec2 m_position{0.0f, 0.0f};
    float m_zoom = 3.0f;
    int m_viewportWidth = 1280;
    int m_viewportHeight = 720;
    bool m_pixelSnap = true;
    bool m_hasBounds = false;
    Rect m_bounds;
};

} // namespace ue
