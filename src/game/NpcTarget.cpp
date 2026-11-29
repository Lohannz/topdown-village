#include "game/NpcTarget.h"

#include "engine/core/Log.h"
#include "engine/scene/Npc.h"
#include "engine/scene/Object.h"
#include "engine/scene/World.h"

#include <cmath>
#include <cstddef>

namespace game {

void NpcTarget::aim(ue::Npc& npc, ue::World& world) {
    const int today = world.time().day();

    // Reset só quando muda o interlocutor ou o dia. Comparar ANTES de
    // atribuir: depois do `m_npc = &npc` a comparação seria sempre falsa.
    if (&npc != m_npc || today != m_day) {
        m_line = 0;
        m_day = today;
    }

    m_npc = &npc;
    m_world = &world;

    // Nenhuma fala foi dita nesta mira ainda.
    m_speaker.clear();
    m_said.clear();
}

bool NpcTarget::hasLineToday() const {
    return m_npc != nullptr && m_line < static_cast<int>(m_npc->lines().size());
}

const char* NpcTarget::blockReason() const {
    if (m_npc == nullptr || m_world == nullptr) {
        return "sem alvo";
    }

    const ue::Object* player = m_world->player();
    if (player == nullptr) {
        return "sem jogador";
    }

    // Mesma regra do `inReach` do Game: um passo = tile vizinho,
    // diagonal incluída. Aqui a conta é feita em tiles porque o
    // collider é a caixa dos pés, não o sprite.
    const float tile = static_cast<float>(m_world->tilemap().tileSize());
    const int playerX = static_cast<int>(std::floor(player->collider().center().x / tile));
    const int playerY = static_cast<int>(std::floor(player->collider().center().y / tile));
    const int npcX = static_cast<int>(std::floor(m_npc->collider().center().x / tile));
    const int npcY = static_cast<int>(std::floor(m_npc->collider().center().y / tile));

    if (std::abs(npcX - playerX) > 1 || std::abs(npcY - playerY) > 1) {
        return "longe: chegue mais perto";
    }

    if (!hasLineToday()) {
        return "ja conversou hoje";
    }

    return nullptr;
}

bool NpcTarget::canInteract() const {
    return blockReason() == nullptr;
}

void NpcTarget::onInteractComplete() {
    if (m_npc == nullptr || !hasLineToday()) {
        return;
    }

    const auto line = static_cast<std::size_t>(m_line);
    m_speaker = m_npc->name();
    m_said = m_npc->lines()[line];
    ue::log::info("%s: %s", m_speaker.c_str(), m_said.c_str());
    ++m_line;
}

} // namespace game
