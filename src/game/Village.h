#pragma once

#include "engine/core/Vec2.h"

#include <string>
#include <vector>

namespace ue {
class Input;
class Renderer;
class World;
} // namespace ue

namespace game {

/// Uma célula de chegada: em qual mapa, e em qual tile os pés ficam.
///
/// `tileX`/`tileY` são índices de tile, não pixels. Quem converte é
/// `feetAt`, dentro de Village.cpp.
struct Entrance {
    std::string mapId;
    int tileX;
    int tileY;
};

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

    /// Troca o mapa atual ("village", "house") chegando no spawn padrão
    /// do catálogo `kMaps`. É o caminho do boot e do comando `map`.
    /// Recarrega o tilemap, remove os objetos do mapa anterior,
    /// reposiciona o jogador e a câmera. False se o id ou o arquivo
    /// não existirem.
    bool enter(ue::World& world, ue::Renderer& renderer, const std::string& mapId);

    /// Troca de mapa chegando numa célula específica. É o caminho das
    /// portas: o mapa e o tile vêm da tabela, não do spawn padrão.
    bool enter(ue::World& world, ue::Renderer& renderer, const Entrance& target);

    /// Chegada da porta que fica em (`x`,`y`) do mapa `mapId`, ou
    /// nullptr se não há porta ali. O ponteiro aponta para a tabela
    /// estática (`kDoors`), então vale para sempre.
    [[nodiscard]] const Entrance* doorAt(const std::string& mapId, int x, int y) const;

    [[nodiscard]] ue::Vec2 spawn() const { return m_spawn; }
    [[nodiscard]] const std::string& mapId() const { return m_mapId; }

private:
    /// Porta que veio da object layer do `.tmx` do mapa atual. Fica num
    /// vetor próprio porque `kDoors` é estático e só conhece a vila.
    struct MapDoor {
        int x = 0;
        int y = 0;
        Entrance to;
    };

    /// Cria os objetos que pertencem só ao mapa atual.
    bool populate(ue::World& world, ue::Renderer& renderer);

    /// Cria os `prop` declarados no `.map` (casa, árvore, arbusto) e
    /// registra a pegada de cada um como obstáculo estático.
    bool spawnProps(ue::World& world, ue::Renderer& renderer);

    Player* m_player = nullptr;
    std::string m_mapId;
    ue::Vec2 m_spawn{0.0f, 0.0f};
    std::vector<MapDoor> m_mapDoors;
};

} // namespace game
