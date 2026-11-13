#include "game/TileTarget.h"

#include "engine/core/Log.h"
#include "engine/scene/Tilemap.h"

namespace game {

void TileTarget::aim(ue::Tilemap& map, int tileX, int tileY, int layer, int tileId, float duration) {
    m_map = &map;
    m_tileX = tileX;
    m_tileY = tileY;
    m_layer = layer;
    m_tileId = tileId;
    m_duration = duration;
}

bool TileTarget::canInteract() const {
    return m_map != nullptr && m_map->tileAt(m_tileX, m_tileY, m_layer) == m_tileId;
}

void TileTarget::onInteractComplete() {
    if (m_map == nullptr) {
        return;
    }
    m_map->setTile(m_tileX, m_tileY, -1, m_layer);
    ue::log::info("arvore derrubada em %d,%d", m_tileX, m_tileY);
}

} // namespace game
