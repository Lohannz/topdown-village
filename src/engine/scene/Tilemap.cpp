#include "engine/scene/Tilemap.h"

#include "engine/core/Assets.h"
#include "engine/core/Log.h"
#include "engine/gfx/Renderer.h"
#include "engine/scene/Tmx.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>

namespace ue {
namespace {

/// Propriedade numérica do objeto do Tiled. Texto inválido cai no
/// fallback, que é o que permite tratar "faltou a propriedade".
float propertyFloat(const std::string& text, float fallback) {
    try {
        std::size_t used = 0;
        const float value = std::stof(text, &used);
        return used > 0 ? value : fallback;
    } catch (const std::exception&) {
        return fallback;
    }
}

} // namespace

void Tilemap::reset() {
    m_layers.clear();
    m_layerAtlas.clear();
    m_flip.clear();
    m_atlases.clear();
    m_atlasByName.clear();
    m_props.clear();
    m_doors.clear();
    m_width = 0;
    m_height = 0;
}

bool Tilemap::load(const std::string& mapPath, const std::string& fallbackTileset,
                   const std::string& fallbackRules, Renderer& renderer) {
    // Recarregar um mapa no mesmo Tilemap (troca de mapa) não pode herdar
    // camadas nem atlas do anterior: a casa usa outro atlas que a vila.
    reset();

    // `.tmx` é o formato do Tiled; `.map` é o formato de teste antigo.
    const bool isTmx = mapPath.size() > 4 &&
                       mapPath.compare(mapPath.size() - 4, 4, ".tmx") == 0;
    if (isTmx) {
        return loadTmx(mapPath, renderer);
    }

    std::ifstream file(mapPath);
    if (!file) {
        log::error("tilemap: nao foi possivel abrir '%s'", mapPath.c_str());
        return false;
    }

    std::vector<std::string> lines;
    for (std::string line; std::getline(file, line);) {
        lines.push_back(line);
    }

    // Primeiro passo: o header. Ler tudo antes das camadas permite que
    // `tileset` apareça em qualquer ordem e garante que `tilesize` já
    // esteja definido quando o primeiro atlas for carregado.
    std::string defaultTileset;
    std::size_t firstLayer = lines.size();
    int declaredLayers = 0;

    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::istringstream header(lines[i]);
        std::string token;
        if (!(header >> token)) {
            continue;
        }

        if (token == "size") {
            header >> m_width >> m_height;
        } else if (token == "tilesize") {
            header >> m_tileSize;
        } else if (token == "tileset") {
            header >> defaultTileset;
        } else if (token == "layers") {
            header >> declaredLayers;
        } else if (token == "layer") {
            firstLayer = i;
            break;
        }
    }

    if (m_width <= 0 || m_height <= 0) {
        log::error("tilemap: mapa sem 'size' valido em '%s'", mapPath.c_str());
        return false;
    }
    if (m_tileSize <= 0) {
        log::error("tilemap: 'tilesize' invalido (%d) em '%s'", m_tileSize, mapPath.c_str());
        return false;
    }

    // O atlas padrão atende toda camada que não nomeia o seu.
    int defaultAtlas = -1;
    if (!defaultTileset.empty()) {
        defaultAtlas = atlasIndex(defaultTileset,
                                  assets::path(m_tilesetDir + "/" + defaultTileset + ".png"),
                                  assets::path(m_tilesetDir + "/" + defaultTileset + ".rules"),
                                  renderer);
    } else {
        defaultAtlas = atlasIndex("(padrao)", fallbackTileset, fallbackRules, renderer);
    }
    if (defaultAtlas < 0) {
        return false;
    }

    // Segundo passo: as camadas.
    for (std::size_t i = firstLayer; i < lines.size(); ++i) {
        std::istringstream header(lines[i]);
        std::string token;
        header >> token;
        if (token != "layer") {
            continue;
        }

        std::string layerName;
        header >> layerName;

        std::string keyword;
        std::string layerTileset;
        if (header >> keyword && keyword == "tileset") {
            header >> layerTileset;
        }

        int atlas = defaultAtlas;
        if (!layerTileset.empty()) {
            atlas = atlasIndex(layerTileset,
                               assets::path(m_tilesetDir + "/" + layerTileset + ".png"),
                               assets::path(m_tilesetDir + "/" + layerTileset + ".rules"),
                               renderer);
            if (atlas < 0) {
                return false;
            }
        }

        const auto rows = static_cast<std::size_t>(m_height);
        if (i + rows >= lines.size()) {
            log::error("tilemap: arquivo termina no meio da camada '%s'", layerName.c_str());
            return false;
        }

        std::vector<int> layer(static_cast<std::size_t>(m_width) * m_height, -1);
        for (int y = 0; y < m_height; ++y) {
            std::istringstream row(lines[i + 1 + static_cast<std::size_t>(y)]);
            for (int x = 0; x < m_width; ++x) {
                int id = -1;
                if (!(row >> id)) {
                    break;
                }
                layer[static_cast<std::size_t>(y) * m_width + x] = id;
            }
        }

        i += rows; // o `for` avança mais um e cai na próxima diretiva
        m_layers.push_back(std::move(layer));
        m_layerAtlas.push_back(atlas);
        m_flip.emplace_back(); // .map não tem espelho
    }

    if (m_layers.empty()) {
        log::error("tilemap: nenhuma camada em '%s'", mapPath.c_str());
        return false;
    }

    // Props: sprites maiores que uma célula (`prop <nome> <tileX> <tileY>`).
    // A posição é o tile onde ficam os pés, não o canto do desenho: é a
    // mesma convenção de `Character::feet`, então casa e jogador se
    // comparam no mesmo referencial.
    for (const std::string& line : lines) {
        std::istringstream row(line);
        std::string token;
        if (!(row >> token) || token != "prop") {
            continue;
        }
        PropPlacement placement;
        if (!(row >> placement.name >> placement.tileX >> placement.tileY)) {
            log::warn("tilemap: linha 'prop' incompleta: %s", line.c_str());
            continue;
        }
        // Mesma conversão de `feetAt` no jogo: centro da base do tile.
        const float tile = static_cast<float>(m_tileSize);
        placement.feet = {static_cast<float>(placement.tileX) * tile + tile * 0.5f,
                          static_cast<float>(placement.tileY) * tile + tile};
        m_props.push_back(std::move(placement));
    }

    // Id fora do atlas desenharia outro tile em silêncio, porque
    // `SpriteSheet::uv` faz wrap do índice. Melhor avisar na carga, com
    // coordenada, do que mostrar arte errada sem explicação.
    for (int layer = 0; layer < layerCount(); ++layer) {
        const Atlas& sheet = *m_atlases[static_cast<std::size_t>(m_layerAtlas[static_cast<std::size_t>(layer)])];
        const int total = sheet.sheet.frameCount();
        int invalid = 0;
        int firstX = -1;
        int firstY = -1;
        int firstId = -1;
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                if (tileAt(x, y, layer) < total) {
                    continue;
                }
                if (invalid == 0) {
                    firstX = x;
                    firstY = y;
                    firstId = tileAt(x, y, layer);
                }
                ++invalid;
            }
        }
        if (invalid > 0) {
            log::warn("tilemap: camada %d tem %d ids fora do atlas '%s' (%d tiles); "
                      "primeiro em %d,%d (id %d)",
                      layer, invalid, sheet.name.c_str(), total, firstX, firstY, firstId);
        }
    }

    log::info("tilemap: %dx%d, tiles de %dpx, %d camadas (declaradas: %d), %d atlas, %d props",
              m_width, m_height, m_tileSize, layerCount(), declaredLayers, atlasCount(),
              static_cast<int>(m_props.size()));
    return true;
}

bool Tilemap::loadTmx(const std::string& mapPath, Renderer& renderer) {
    TmxMap tmx;
    if (!tmx.load(mapPath)) {
        log::error("tilemap: %s", tmx.error().c_str());
        return false;
    }

    m_width = tmx.width;
    m_height = tmx.height;
    m_tileSize = tmx.tileWidth;

    if (tmx.tileWidth != tmx.tileHeight) {
        log::warn("tilemap: tiles nao quadrados (%dx%d) em '%s'; o desenho usa a largura",
                  tmx.tileWidth, tmx.tileHeight, mapPath.c_str());
    }

    // Atlas: só os tilesets de grade têm uma imagem recortável. Image
    // collection (cada tile é um PNG) serve para objetos, não para a
    // camada de tiles.
    std::vector<int> atlasOf(tmx.tilesets.size(), -1);
    for (std::size_t i = 0; i < tmx.tilesets.size(); ++i) {
        const TmxTileset& tileset = tmx.tilesets[i];
        if (tileset.image.empty()) {
            continue;
        }

        auto atlas = std::make_unique<Atlas>();
        atlas->name = tileset.name;
        if (!atlas->sheet.load(tileset.image, tileset.tileWidth, tileset.tileHeight)) {
            log::error("tilemap: atlas '%s' nao carregou de '%s'", atlas->name.c_str(),
                       tileset.image.c_str());
            return false;
        }
        atlas->material = renderer.createMaterial(&atlas->sheet.texture());

        const int total = std::max(tileset.tileCount, atlas->sheet.frameCount());
        const auto size = static_cast<std::size_t>(std::max(total, 0));
        atlas->solid.assign(size, false);
        atlas->upright.assign(size, false);
        for (const TmxTile& tile : tileset.tiles) {
            if (tile.id < 0 || tile.id >= total) {
                continue;
            }
            const auto id = static_cast<std::size_t>(tile.id);
            atlas->solid[id] = tile.solid;
            atlas->upright[id] = tile.upright;
            if (!tile.name.empty()) {
                atlas->idsByName[tile.name] = tile.id;
            }
        }

        const int index = atlasCount();
        atlasOf[i] = index;
        m_atlasByName[atlas->name] = index;
        m_atlases.push_back(std::move(atlas));
    }

    // Uma camada do TMX pode misturar tilesets. O motor desenha um atlas
    // por camada, então a camada é dividida em uma sub-camada por atlas.
    // Células dos outros atlas ficam -1 (vazias) na sub-camada.
    for (const TmxLayer& layer : tmx.layers) {
        if (!layer.visible) {
            continue;
        }

        std::map<int, std::vector<int>> ids;
        std::map<int, std::vector<std::uint8_t>> flips;
        int noAtlas = 0;

        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                const auto index = static_cast<std::size_t>(y) * m_width + x;
                if (index >= layer.gids.size()) {
                    continue;
                }

                const TmxGid ref = resolveGid(tmx.tilesets, layer.gids[index]);
                if (ref.local < 0) {
                    continue;
                }
                const int atlas =
                    ref.tileset >= 0 ? atlasOf[static_cast<std::size_t>(ref.tileset)] : -1;
                if (atlas < 0) {
                    ++noAtlas;
                    continue;
                }

                auto& grid = ids[atlas];
                if (grid.empty()) {
                    grid.assign(static_cast<std::size_t>(m_width) * m_height, -1);
                }
                auto& flip = flips[atlas];
                if (flip.empty()) {
                    flip.assign(static_cast<std::size_t>(m_width) * m_height, 0);
                }
                grid[index] = ref.local;
                flip[index] = ref.flags;
            }
        }

        if (noAtlas > 0) {
            log::warn("tilemap: camada '%s' tem %d celulas sem atlas (image collection nao desenha)",
                      layer.name.c_str(), noAtlas);
        }

        for (auto& [atlas, grid] : ids) {
            m_layers.push_back(std::move(grid));
            m_layerAtlas.push_back(atlas);
            m_flip.push_back(std::move(flips[atlas]));
        }
    }

    // Objetos do Tiled: imagem, recorte e colisor vêm do próprio mapa.
    // Objeto sem gid é marcação (porta); com gid é sprite.
    for (const TmxObject& object : tmx.objects) {
        const std::string kind = !object.type.empty() ? object.type : object.name;

        if (object.gid == 0) {
            if (kind != "door") {
                continue; // outros retangulos sao ignorados
            }

            const auto value = [&object](const char* key) {
                const auto found = object.properties.find(key);
                return found == object.properties.end() ? std::string() : found->second;
            };
            const std::string toMap = value("to_map");
            const int toX = static_cast<int>(std::lround(propertyFloat(value("to_x"), -1.0f)));
            const int toY = static_cast<int>(std::lround(propertyFloat(value("to_y"), -1.0f)));
            if (toMap.empty() || toX < 0 || toY < 0) {
                log::warn("tilemap: porta '%s' sem to_map/to_x/to_y; ignorada",
                          object.name.c_str());
                continue;
            }

            const float tile = static_cast<float>(m_tileSize);
            DoorPlacement door;
            door.toMap = toMap;
            door.toTileX = toX;
            door.toTileY = toY;

            // O Tiled ancora o retângulo no canto superior esquerdo.
            // TODA célula coberta pelo retângulo é gatilho: uma faixa de
            // 2 tiles num buraco da cerca funciona com um objeto só, em
            // vez de exigir um por célula.
            const int x0 = static_cast<int>(std::floor(object.x / tile));
            const int y0 = static_cast<int>(std::floor(object.y / tile));
            const int x1 = object.width > 0.0f
                               ? static_cast<int>(
                                     std::floor((object.x + object.width - 0.001f) / tile))
                               : x0;
            const int y1 = object.height > 0.0f
                               ? static_cast<int>(
                                     std::floor((object.y + object.height - 0.001f) / tile))
                               : y0;
            for (int y = std::max(0, y0); y <= std::min(m_height - 1, y1); ++y) {
                for (int x = std::max(0, x0); x <= std::min(m_width - 1, x1); ++x) {
                    door.tileX = x;
                    door.tileY = y;
                    m_doors.push_back(door);
                }
            }
            continue;
        }

        PropPlacement placement;
        placement.name = object.name;
        placement.image = object.image;
        placement.uv = object.uv;
        placement.size = {object.width, object.height};
        placement.colliderWidth = object.colliderWidth;
        placement.colliderHeight = object.colliderHeight;
        placement.upright = object.upright;
        placement.solid = object.solid;
        placement.flags = object.flags;
        placement.feet = {object.x + object.width * 0.5f, object.y};

        const float tile = static_cast<float>(m_tileSize);
        placement.tileX = static_cast<int>(std::floor(placement.feet.x / tile));
        placement.tileY = static_cast<int>(std::floor((placement.feet.y - 0.001f) / tile));
        m_props.push_back(std::move(placement));
    }

    // Mesma validação do `.map`: id fora do atlas desenharia outro tile
    // em silêncio por causa do wrap do `SpriteSheet`.
    for (int layer = 0; layer < layerCount(); ++layer) {
        const Atlas& sheet =
            *m_atlases[static_cast<std::size_t>(m_layerAtlas[static_cast<std::size_t>(layer)])];
        const int total = sheet.sheet.frameCount();
        int invalid = 0;
        int firstX = -1;
        int firstY = -1;
        int firstId = -1;
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                const int id = tileAt(x, y, layer);
                if (id < 0 || id < total) {
                    continue;
                }
                if (invalid == 0) {
                    firstX = x;
                    firstY = y;
                    firstId = id;
                }
                ++invalid;
            }
        }
        if (invalid > 0) {
            log::warn("tilemap: camada %d tem %d ids fora do atlas '%s' (%d tiles); "
                      "primeiro em %d,%d (id %d)",
                      layer, invalid, sheet.name.c_str(), total, firstX, firstY, firstId);
        }
    }

    log::info("tilemap: %s (tmx) %dx%d, tiles de %dpx, %d camadas, %d atlas, %d props, %d portas",
              mapPath.c_str(), m_width, m_height, m_tileSize, layerCount(), atlasCount(),
              static_cast<int>(m_props.size()), static_cast<int>(m_doors.size()));
    return true;
}

int Tilemap::atlasIndex(const std::string& name, const std::string& imagePath,
                        const std::string& rulesPath, Renderer& renderer) {
    if (const auto found = m_atlasByName.find(name); found != m_atlasByName.end()) {
        return found->second;
    }

    auto atlas = std::make_unique<Atlas>();
    atlas->name = name;

    if (!atlas->sheet.load(imagePath, m_tileSize, m_tileSize)) {
        log::error("tilemap: atlas '%s' nao carregou de '%s'", name.c_str(), imagePath.c_str());
        return -1;
    }

    atlas->material = renderer.createMaterial(&atlas->sheet.texture());

    if (!loadRules(*atlas, rulesPath)) {
        log::warn("tilemap: atlas '%s' sem regras em '%s', nada sera solido",
                  name.c_str(), rulesPath.c_str());
    }

    const int index = static_cast<int>(m_atlases.size());
    m_atlases.push_back(std::move(atlas));
    m_atlasByName.emplace(name, index);
    return index;
}

bool Tilemap::loadRules(Atlas& atlas, const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        return false;
    }

    struct Rule {
        int id = 0;
        std::string name;
        bool solid = false;
        bool upright = false;
    };
    std::vector<Rule> rules;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::istringstream row(line);
        Rule rule;
        int solid = 0;
        int upright = 0;
        if (row >> rule.id >> rule.name >> solid) {
            row >> upright;  // coluna opcional: ausente = 0
            rule.solid = solid != 0;
            rule.upright = upright != 0;
            if (rule.id >= 0) {
                rules.push_back(rule);
            }
        }
    }

    int highest = -1;
    for (const Rule& rule : rules) {
        highest = std::max(highest, rule.id);
    }
    atlas.solid.assign(static_cast<std::size_t>(highest + 1), false);
    atlas.upright.assign(static_cast<std::size_t>(highest + 1), false);

    for (const Rule& rule : rules) {
        const auto index = static_cast<std::size_t>(rule.id);
        atlas.solid[index] = rule.solid;
        atlas.upright[index] = rule.upright;
        atlas.idsByName[rule.name] = rule.id;
    }
    return true;
}

int Tilemap::layerAtlas(int layer) const {
    if (layer < 0 || layer >= static_cast<int>(m_layerAtlas.size())) {
        return -1;
    }
    return m_layerAtlas[static_cast<std::size_t>(layer)];
}

const Tilemap::Atlas* Tilemap::atlas(int index) const {
    if (index < 0 || index >= atlasCount()) {
        return nullptr;
    }
    return m_atlases[static_cast<std::size_t>(index)].get();
}

bool Tilemap::isSolidTile(int tileId, int layer) const {
    if (tileId < 0) {
        return false;
    }
    const int index = layerAtlas(layer);
    if (index < 0) {
        return false;
    }
    const auto& solid = m_atlases[static_cast<std::size_t>(index)]->solid;
    const auto at = static_cast<std::size_t>(tileId);
    return at < solid.size() && solid[at];
}

bool Tilemap::isUprightTile(int tileId, int layer) const {
    if (tileId < 0) {
        return false;
    }
    const int index = layerAtlas(layer);
    if (index < 0) {
        return false;
    }
    const auto& upright = m_atlases[static_cast<std::size_t>(index)]->upright;
    const auto at = static_cast<std::size_t>(tileId);
    return at < upright.size() && upright[at];
}

int Tilemap::tileIdByName(const std::string& name, int layer) const {
    const int index = layerAtlas(layer);
    if (index < 0) {
        return -1;
    }
    const auto& ids = m_atlases[static_cast<std::size_t>(index)]->idsByName;
    const auto found = ids.find(name);
    return found == ids.end() ? -1 : found->second;
}

int Tilemap::tileAt(int tileX, int tileY, int layer) const {
    if (tileX < 0 || tileY < 0 || tileX >= m_width || tileY >= m_height) {
        return -1;
    }
    if (layer < 0 || layer >= static_cast<int>(m_layers.size())) {
        return -1;
    }
    return m_layers[static_cast<std::size_t>(layer)][static_cast<std::size_t>(tileY) * m_width + tileX];
}

int Tilemap::tileFlip(int tileX, int tileY, int layer) const {
    if (tileX < 0 || tileY < 0 || tileX >= m_width || tileY >= m_height) {
        return 0;
    }
    if (layer < 0 || layer >= static_cast<int>(m_flip.size())) {
        return 0;
    }
    const auto& flips = m_flip[static_cast<std::size_t>(layer)];
    const auto index = static_cast<std::size_t>(tileY) * m_width + tileX;
    return index < flips.size() ? flips[index] : 0;
}

bool Tilemap::setTile(int tileX, int tileY, int tileId, int layer) {
    if (tileX < 0 || tileY < 0 || tileX >= m_width || tileY >= m_height) {
        return false;
    }
    if (layer < 0 || layer >= static_cast<int>(m_layers.size())) {
        return false;
    }
    const auto index = static_cast<std::size_t>(tileY) * m_width + tileX;
    m_layers[static_cast<std::size_t>(layer)][index] = tileId;

    // Editar a célula descarta a rotação que veio do mapa: o id novo
    // não tem por que herdar o espelho do antigo.
    if (layer < static_cast<int>(m_flip.size()) &&
        index < m_flip[static_cast<std::size_t>(layer)].size()) {
        m_flip[static_cast<std::size_t>(layer)][index] = 0;
    }
    return true;
}

bool Tilemap::solidAt(int tileX, int tileY) const {
    if (tileX < 0 || tileY < 0 || tileX >= m_width || tileY >= m_height) {
        return true; // fora do mapa é parede
    }

    const std::size_t index = static_cast<std::size_t>(tileY) * m_width + tileX;
    for (int layer = 0; layer < layerCount(); ++layer) {
        const auto& cells = m_layers[static_cast<std::size_t>(layer)];
        if (index < cells.size() && isSolidTile(cells[index], layer)) {
            return true;
        }
    }
    return false;
}

void Tilemap::draw(Renderer& renderer, const Rect& visible) const {
    const float tile = static_cast<float>(m_tileSize);

    const int minX = std::max(0, static_cast<int>(std::floor(visible.x / tile)));
    const int minY = std::max(0, static_cast<int>(std::floor(visible.y / tile)));
    const int maxX = std::min(m_width - 1, static_cast<int>(std::ceil(visible.right() / tile)));
    // Uma linha extra embaixo: um tile "em pé" da linha seguinte tem o
    // topo dentro da tela e precisa ser desenhado.
    const int maxY = std::min(m_height - 1, static_cast<int>(std::ceil(visible.bottom() / tile)) + 1);

    if (minX > maxX || minY > maxY) {
        return;
    }

    for (int layer = 0; layer < layerCount(); ++layer) {
        const Atlas& sheet = *m_atlases[static_cast<std::size_t>(m_layerAtlas[static_cast<std::size_t>(layer)])];
        const auto& cells = m_layers[static_cast<std::size_t>(layer)];
        const auto& flips = m_flip[static_cast<std::size_t>(layer)];
        const int total = sheet.sheet.frameCount();

        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const auto index = static_cast<std::size_t>(y) * m_width + x;
                const int id = cells[index];
                if (id < 0 || id >= total) {
                    continue;
                }
                const Rect destination{static_cast<float>(x) * tile, static_cast<float>(y) * tile,
                                       tile, tile};
                const auto at = static_cast<std::size_t>(id);
                const bool upright = at < sheet.upright.size() && sheet.upright[at];
                const int flags = index < flips.size() ? flips[index] : 0;
                if (upright) {
                    renderer.drawSpriteUprightFlags(sheet.material, destination, sheet.sheet.uv(id), flags);
                } else {
                    renderer.drawSpriteFlags(sheet.material, destination, sheet.sheet.uv(id), flags);
                }
            }
        }
    }
}

Rect Tilemap::worldBounds() const {
    return {0.0f, 0.0f, static_cast<float>(m_width * m_tileSize), static_cast<float>(m_height * m_tileSize)};
}

} // namespace ue
