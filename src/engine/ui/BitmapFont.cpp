#include "engine/ui/BitmapFont.h"

#include "engine/core/Log.h"

namespace ue {

bool BitmapFont::load(const std::string& path) {
    if (!m_texture.load(path)) {
        log::error("fonte: falha ao carregar %s", path.c_str());
        return false;
    }

    if (m_texture.width() % m_columns != 0 || m_texture.height() % m_cellHeight != 0) {
        log::error("fonte: atlas %dx%d nao bate com a grade %dx%d",
                   m_texture.width(), m_texture.height(), m_columns, m_cellHeight);
        destroy();
        return false;
    }

    m_cellWidth = m_texture.width() / m_columns;
    return true;
}

void BitmapFont::destroy() {
    m_texture.destroy();
}

Rect BitmapFont::uvFor(char c) const {
    int index = static_cast<int>(static_cast<unsigned char>(c)) - m_firstChar;
    if (index < 0 || index >= m_glyphCount) {
        index = static_cast<int>('?') - m_firstChar;
    }

    const int column = index % m_columns;
    const int row = index / m_columns;

    const float invWidth = 1.0f / static_cast<float>(m_texture.width());
    const float invHeight = 1.0f / static_cast<float>(m_texture.height());

    return {static_cast<float>(column * m_cellWidth) * invWidth,
            static_cast<float>(row * m_cellHeight) * invHeight,
            static_cast<float>(m_cellWidth) * invWidth,
            static_cast<float>(m_cellHeight) * invHeight};
}

} // namespace ue
