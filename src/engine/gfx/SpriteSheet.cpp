#include "engine/gfx/SpriteSheet.h"

#include "engine/core/Log.h"

#include <utility>

namespace ue {

bool SpriteSheet::load(const std::string& path, int frameWidth, int frameHeight) {
    Texture texture;
    if (!texture.load(path)) {
        return false;
    }
    setTexture(std::move(texture), frameWidth, frameHeight);
    return m_columns > 0 && m_rows > 0;
}

void SpriteSheet::setTexture(Texture texture, int frameWidth, int frameHeight) {
    m_texture = std::move(texture);
    m_frameWidth = frameWidth > 0 ? frameWidth : 16;
    m_frameHeight = frameHeight > 0 ? frameHeight : 16;
    recompute();
}

void SpriteSheet::recompute() {
    if (!m_texture.valid()) {
        m_columns = m_rows = 1;
        return;
    }
    m_columns = m_texture.width() / m_frameWidth;
    m_rows = m_texture.height() / m_frameHeight;
    if (m_columns <= 0 || m_rows <= 0) {
        log::error("sprite sheet: textura %dx%d menor que a celula %dx%d",
                   m_texture.width(), m_texture.height(), m_frameWidth, m_frameHeight);
        m_columns = m_rows = 1;
    }
}

Rect SpriteSheet::uv(int index) const {
    if (m_columns <= 0 || m_rows <= 0) {
        return {0.0f, 0.0f, 1.0f, 1.0f};
    }
    const int total = m_columns * m_rows;
    const int wrapped = ((index % total) + total) % total;
    const int col = wrapped % m_columns;
    const int row = wrapped / m_columns;

    const float texW = static_cast<float>(m_texture.width());
    const float texH = static_cast<float>(m_texture.height());

    return {static_cast<float>(col * m_frameWidth) / texW,
            static_cast<float>(row * m_frameHeight) / texH,
            static_cast<float>(m_frameWidth) / texW,
            static_cast<float>(m_frameHeight) / texH};
}

} // namespace ue
