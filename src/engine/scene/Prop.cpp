#include "engine/scene/Prop.h"

#include "engine/core/Log.h"
#include "engine/gfx/Renderer.h"

namespace ue {

bool Prop::load(const std::string& imagePath, Renderer& renderer) {
    return loadRegion(imagePath, {0.0f, 0.0f, 1.0f, 1.0f}, {}, renderer);
}

bool Prop::loadRegion(const std::string& imagePath, const Rect& uv, const Vec2& sizePixels,
                      Renderer& renderer) {
    if (!m_texture.load(imagePath)) {
        log::error("prop: nao foi possivel carregar '%s'", imagePath.c_str());
        return false;
    }

    m_material = renderer.createMaterial(&m_texture);
    m_uv = uv;

    if (sizePixels.x > 0.0f && sizePixels.y > 0.0f) {
        size = sizePixels;
    } else {
        size = {static_cast<float>(m_texture.width()), static_cast<float>(m_texture.height())};
    }
    return true;
}

void Prop::update(float, World&) {
    // Estático de propósito: não simula nada. Existe para cumprir o
    // contrato de `Object` e poder conviver com NPCs e jogador na mesma
    // lista, com o mesmo y-sort.
}

void Prop::draw(Renderer& renderer) {
    if (!visible) {
        return;
    }

    const Rect uv = m_uv;
    if (m_upright) {
        renderer.drawSpriteUprightFlags(m_material, bounds(), uv, m_flip);
    } else {
        renderer.drawSpriteFlags(m_material, bounds(), uv, m_flip);
    }
}

Rect Prop::collider() const {
    if (m_collisionSize.x <= 0.0f || m_collisionSize.y <= 0.0f) {
        return {};
    }

    const Vec2 base = feet();
    return {base.x - m_collisionSize.x * 0.5f, base.y - m_collisionSize.y,
            m_collisionSize.x, m_collisionSize.y};
}

void Prop::setFeet(const Vec2& worldFeet) {
    position = {worldFeet.x - size.x * 0.5f, worldFeet.y - size.y};
}

} // namespace ue
