#include "game/Village.h"

#include "engine/core/Assets.h"
#include "engine/core/Log.h"
#include "engine/platform/Input.h"
#include "engine/scene/Npc.h"
#include "engine/scene/Prop.h"
#include "engine/scene/World.h"
#include "game/Player.h"

#include <memory>
#include <string>
#include <utility>

namespace game {
namespace {

constexpr int kTileSize = 16;
constexpr int kCharacterWidth = 16;
constexpr int kCharacterHeight = 24;

/// Compressão do eixo Y da câmera: 16 px de chão viram 12 px na tela
/// (tile de 4:3). É um 3/4 discreto de propósito: 0.66 também funciona,
/// mas achata mais as faces de parede, que nesta arte têm 1 tile só.
/// Personagens e objetos "em pé" crescem 1/tilt para manter a altura.
constexpr float kCameraTilt = 0.75f;

// Ritmo do relógio. A velocidade é kMinutesPerTick / kSecondsPerTick;
// para o dia passar mais rápido, diminua kSecondsPerTick (ou aumente
// kMinutesPerTick, que também muda o passo do mostrador).
constexpr double kMinutesPerTick = 10.0;
constexpr double kSecondsPerTick = 7.0;
constexpr double kDayStartMinutes = 6 * 60.0;
constexpr double kDayEndMinutes = 26 * 60.0;

/// Um mapa conhecido pelo jogo. `spawnTile` é o tile onde os pés do
/// jogador ficam ao entrar.
struct MapEntry {
    const char* id;
    const char* file;
    int spawnTileX;
    int spawnTileY;
};

/// Catálogo estático. Para um mapa novo, basta uma linha aqui e um
/// arquivo em assets/maps (mais o `.map` no formato do Tilemap).
constexpr MapEntry kMaps[] = {
    {"village", "maps/village.map", 40, 30},
    {"house", "maps/house.map", 6, 6},
    {"house_2", "maps/house_2.map", 6, 23},
    // Demonstração de dois atlas no mesmo mapa (tools/gen_demo_atlas.py).
    {"atlas_demo", "maps/atlas_demo.map", 8, 6},
    // Demonstração de sprites maiores que um tile (tools/gen_props_demo.py).
    {"props_demo", "maps/props_demo.map", 8, 8},
    // Mapa do Tiled: o usuário edita no editor, o jogo lê direto.
    {"tiled", "maps/map.tmx", 8, 8},
    {"beach", "maps/beach.tmx", 8, 8},
    {"forest", "maps/forest.tmx", 8, 8},
    // Demo de TMX com camadas, objetos e espelho (tools/gen_tiled_demo.py).
    {"tiled_demo", "maps/tiled_demo.tmx", 8, 8},

};

/// Um sprite grande do jogo: arquivo, pegada de colisão e se fica em pé.
///
/// A pegada é pequena de propósito: só o rodapé bloqueia. O telhado de
/// uma casa é atravessável, então o jogador pode andar por trás dela.
/// `upright` desenha sem a compressão Y da câmera 3/4: casa e árvore
/// ficam eretas; arbusto e pedra, deitados no chão.
struct PropDef {
    const char* name;
    const char* file;
    float colliderWidth;
    float colliderHeight;
    bool upright;
};

constexpr PropDef kProps[] = {
    {"house", "props/house.png", 40.0f, 10.0f, true},
    {"tree", "props/tree.png", 8.0f, 6.0f, true},
    {"bush", "props/bush.png", 12.0f, 5.0f, false},
    {"rock", "props/rock.png", 12.0f, 6.0f, false},
};

const PropDef* findProp(const std::string& name) {
    for (const PropDef& prop : kProps) {
        if (name == prop.name) {
            return &prop;
        }
    }
    return nullptr;
}

/// Uma linha da tabela de portas: a célula de origem e a chegada.
///
/// A origem é (mapa, tile) da porta em que o jogador pisa. A chegada é
/// outra célula, possivelmente em outro mapa — nunca a própria porta,
/// senão ele nasce dentro do gatilho.
struct Door {
    const char* fromMap;
    int fromX;
    int fromY;
    Entrance to; 
};

constexpr Door kDoors[] = {
    {"village", 15, 22, {"house", 6, 6}},
    {"house",    6,  7, {"village", 15, 23}},
    {"village", 55, 42, {"house_2", 6, 23}},
    {"house_2", 6,  24, {"village", 55, 43}},

};


const MapEntry* findMap(const std::string& id) {
    for (const MapEntry& entry : kMaps) {
        if (id == entry.id) {
            return &entry;
        }
    }
    return nullptr;
}

const Entrance* findDoor(const std::string& mapId, int x, int y) {
    for (const Door& door : kDoors) {
        if (mapId == door.fromMap && x == door.fromX && door.fromY == y) {
            return &door.to;
        }
    }
    return nullptr;
}

/// Converte coordenada de tile para o ponto dos pés no mundo.
ue::Vec2 feetAt(int tileX, int tileY) {
    return {static_cast<float>(tileX) * kTileSize + kTileSize * 0.5f,
            static_cast<float>(tileY) * kTileSize + kTileSize};
}

} // namespace

bool Village::build(ue::World& world, ue::Input& input, ue::Renderer& renderer) {
    world.setInput(&input);

    // Relógio Stardew-like: dia começa 06:00, termina 02:00, e o
    // mostrador anda 10 minutos a cada 7 segundos reais. O multiplicador
    // de velocidade é aplicado pelo Game (--time-scale / comando timescale).
    ue::GameTime::Config timeConfig;
    timeConfig.startMinutes = kDayStartMinutes;
    timeConfig.endMinutes = kDayEndMinutes;
    timeConfig.minutesPerTick = kMinutesPerTick;
    timeConfig.secondsPerTick = kSecondsPerTick;
    world.time().configure(timeConfig);

    // O jogador existe antes do primeiro `enter`: é ele quem atravessa
    // as portas, então não pode ser recriado a cada mapa.
    auto player = std::make_unique<Player>();
    if (!player->loadSprite(ue::assets::path("sprites/player.png"),
                            kCharacterWidth, kCharacterHeight, renderer)) {
        return false;
    }
    player->setSpeed(78.0f);
    m_player = player.get();
    world.add(std::move(player));
    world.setPlayer(m_player);

    world.camera().setZoom(3.0f);
    world.camera().setTilt(kCameraTilt);

    return enter(world, renderer, "village");
}

bool Village::enter(ue::World& world, ue::Renderer& renderer, const std::string& mapId) {
    const MapEntry* entry = findMap(mapId);
    if (entry == nullptr) {
        ue::log::error("vila: mapa desconhecido '%s'", mapId.c_str());
        return false;
    }
    // O spawn do catálogo é o padrão do mapa: é o que o boot e o
    // comando `map` usam, quando não existe uma porta envolvida.
    return enter(world, renderer, Entrance{mapId, entry->spawnTileX, entry->spawnTileY});
}

bool Village::enter(ue::World& world, ue::Renderer& renderer, const Entrance& target) {
    const MapEntry* entry = findMap(target.mapId);
    if (entry == nullptr) {
        ue::log::error("vila: mapa desconhecido '%s'", target.mapId.c_str());
        return false;
    }

    if (!world.load(ue::assets::path(entry->file), ue::assets::path("tiles/tileset.png"),
                    ue::assets::path("tiles/tileset.rules"), renderer)) {
        return false;
    }

    // O mapa mudou: os objetos do mapa anterior (NPCs) saem. O jogador
    // fica, porque é o mesmo personagem.
    world.clearObjects();

    // Portas autoradas no próprio `.tmx`. Os mapas `.map` antigos não
    // têm object layer: a tabela estática `kDoors` cobre esses casos.
    m_mapDoors.clear();
    for (const ue::Tilemap::DoorPlacement& door : world.tilemap().doors()) {
        m_mapDoors.push_back({door.tileX, door.tileY,
                              Entrance{door.toMap, door.toTileX, door.toTileY}});
    }

    m_mapId = target.mapId;

    // `target` está em tiles; `m_spawn` é pixel. `feetAt` é a única
    // conversão — os pés ficam na base do tile, não no canto.
    m_spawn = feetAt(target.tileX, target.tileY);
    if (m_player != nullptr) {
        m_player->setFeet(m_spawn);
    }
    world.camera().snapTo(m_spawn);

    if (!populate(world, renderer)) {
        return false;
    }

    ue::log::info("vila: mapa '%s' (%dx%d), pes no tile %d,%d, %d objetos",
                  m_mapId.c_str(), world.tilemap().width(), world.tilemap().height(),
                  target.tileX, target.tileY,
                  static_cast<int>(world.objects().size()));
    return true;
}

const Entrance* Village::doorAt(const std::string& mapId, int x, int y) const {
    if (const Entrance* fixed = findDoor(mapId, x, y)) {
        return fixed;
    }
    if (mapId != m_mapId) {
        return nullptr;
    }
    for (const MapDoor& door : m_mapDoors) {
        if (door.x == x && door.y == y) {
            return &door.to;
        }
    }
    return nullptr;
}

bool Village::spawnProps(ue::World& world, ue::Renderer& renderer) {
    for (const ue::Tilemap::PropPlacement& placement : world.tilemap().props()) {
        auto prop = std::make_unique<ue::Prop>();

        float colliderWidth = placement.colliderWidth;
        float colliderHeight = placement.colliderHeight;
        bool upright = placement.upright;

        if (!placement.image.empty()) {
            // Veio do Tiled: o objeto já traz imagem, recorte e tamanho.
            if (!prop->loadRegion(placement.image, placement.uv, placement.size, renderer)) {
                return false;
            }
        } else {
            // Veio do `.map` antigo: o catálogo do jogo decide.
            const PropDef* def = findProp(placement.name);
            if (def == nullptr) {
                ue::log::warn("vila: prop desconhecido '%s' em %d,%d", placement.name.c_str(),
                              placement.tileX, placement.tileY);
                continue;
            }
            if (!prop->load(ue::assets::path(def->file), renderer)) {
                return false;
            }
            if (colliderWidth <= 0.0f) {
                colliderWidth = def->colliderWidth;
            }
            if (colliderHeight <= 0.0f) {
                colliderHeight = def->colliderHeight;
            }
            upright = def->upright;
        }

        prop->setCollisionSize({colliderWidth, colliderHeight});
        prop->setUpright(upright);
        prop->setFlip(placement.flags);
        prop->setFeet(placement.feet);

        // A pegada entra na colisão do mundo; o desenho entra no y-sort
        // como qualquer objeto. São coisas separadas: o telhado da casa
        // não bloqueia, o rodapé sim.
        if (placement.solid && colliderWidth > 0.0f && colliderHeight > 0.0f) {
            world.addStaticCollider(prop->collider());
        } else if (placement.solid && !placement.image.empty()) {
            // Objeto do Tiled marcado como sólido mas sem pegada: é o
            // caso do tile arrastado para a object layer sem
            // `collider_w`/`collider_h`. Sem isso ele atravessa.
            ue::log::warn("vila: prop '%s' em %d,%d e solido mas sem collider_w/collider_h;"
                          " nao bloqueia",
                          placement.name.c_str(), placement.tileX, placement.tileY);
        }
        world.add(std::move(prop));
    }
    return true;
}

bool Village::populate(ue::World& world, ue::Renderer& renderer) {
    // Props valem para qualquer mapa: são o cenário grande, não um
    // detalhe da vila.
    if (!spawnProps(world, renderer)) {
        return false;
    }

    if (m_mapId != "village") {
        return true; // a casa ainda não tem NPCs
    }

    auto marta = std::make_unique<ue::Npc>();
    if (!marta->loadSprite(ue::assets::path("sprites/npc_marta.png"),
                           kCharacterWidth, kCharacterHeight, renderer)) {
        return false;
    }
    marta->setFeet(feetAt(37, 29));
    marta->configure("Marta", {"A praca fica quieta a esta hora."}, ue::Direction::Down);
    world.add(std::move(marta));

    auto padre = std::make_unique<ue::Npc>();
    if (!padre->loadSprite(ue::assets::path("sprites/npc_padre.png"),
                           kCharacterWidth, kCharacterHeight, renderer)) {
        return false;
    }
    padre->setFeet(feetAt(43, 33));
    padre->configure("Padre", {"Ninguem mais sobe a colina.", "So voce."}, ue::Direction::Left);
    world.add(std::move(padre));

    return true;
}

} // namespace game
