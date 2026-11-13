#pragma once

#include "engine/core/Vec2.h"

#include <string>

namespace ue {
class Input;
class Renderer;
class World;
} // namespace ue

namespace game {

class Player;

/// Monta a cena: dono do catálogo de mapas e da população de cada um.
///
/// Fica em `game/` e não em `engine/` de propósito: só aqui existem
/// conceitos como "Marta", "vila" e "casa".
///
/// O jogador é criado uma vez e **sobrevive** à troca de mapas; os NPCs
/// são recriados a cada `enter`.
class Village {
public:
    bool build(ue::World& world, ue::Input& input, ue::Renderer& renderer);

    /// Troca o mapa atual ("village", "house"). Recarrega o tilemap,
    /// remove os objetos do mapa anterior, reposiciona o jogador e a
    /// câmera. Retorna false se o id ou o arquivo não existirem.
    bool enter(ue::World& world, ue::Renderer& renderer, const std::string& mapId);

    [[nodiscard]] ue::Vec2 spawn() const { return m_spawn; }
    [[nodiscard]] const std::string& mapId() const { return m_mapId; }

private:
    /// Cria os objetos que pertencem só ao mapa atual.
    bool populate(ue::World& world, ue::Renderer& renderer);

    Player* m_player = nullptr;
    std::string m_mapId;
    ue::Vec2 m_spawn{0.0f, 0.0f};
};

} // namespace game
