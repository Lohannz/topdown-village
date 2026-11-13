#include "game/Village.h"

#include "engine/core/Assets.h"
#include "engine/core/Log.h"
#include "engine/platform/Input.h"
#include "engine/scene/Npc.h"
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
};

const MapEntry* findMap(const std::string& id) {
    for (const MapEntry& entry : kMaps) {
        if (id == entry.id) {
            return &entry;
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

    return enter(world, renderer, "village");
}

bool Village::enter(ue::World& world, ue::Renderer& renderer, const std::string& mapId) {
    const MapEntry* entry = findMap(mapId);
    if (entry == nullptr) {
        ue::log::error("vila: mapa desconhecido '%s'", mapId.c_str());
        return false;
    }

    if (!world.load(ue::assets::path(entry->file), ue::assets::path("tiles/tileset.png"),
                    ue::assets::path("tiles/tileset.rules"), renderer)) {
        return false;
    }

    // O mapa mudou: os objetos do mapa anterior (NPCs) saem. O jogador
    // fica, porque é o mesmo personagem.
    world.clearObjects();

    m_mapId = mapId;
    m_spawn = feetAt(entry->spawnTileX, entry->spawnTileY);
    if (m_player != nullptr) {
        m_player->setFeet(m_spawn);
    }
    world.camera().snapTo(m_spawn);

    if (!populate(world, renderer)) {
        return false;
    }

    ue::log::info("vila: mapa '%s' (%dx%d), spawn no tile %d,%d, %d objetos",
                  mapId.c_str(), world.tilemap().width(), world.tilemap().height(),
                  entry->spawnTileX, entry->spawnTileY,
                  static_cast<int>(world.objects().size()));
    return true;
}

bool Village::populate(ue::World& world, ue::Renderer& renderer) {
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
