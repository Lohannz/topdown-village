#include "engine/scene/Tilemap.h"

#include "engine/core/Log.h"
#include "engine/gfx/Renderer.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace ue {

bool Tilemap::load(const std::string& mapPath, const std::string& tilesetPath, const std::string& rulesPath,
                   Renderer& renderer) {
    // Recarregar um mapa no mesmo Tilemap (troca de mapa) não pode herdar
    // as camadas do anterior: sem isso, cada troca empilha 2 camadas.
    m_layers.clear();
    m_width = 0;
    m_height = 0;

    if (!m_sheet.load(tilesetPath, m_tileSize, m_tileSize)) {
        log::error("tilemap: falha ao carregar o tileset '%s'", tilesetPath.c_str());
        return false;
    }
    m_material = renderer.createMaterial(&m_sheet.texture());

    if (!loadRules(rulesPath)) {
        log::warn("tilemap: regras de colisao ausentes em '%s', nada sera solido", rulesPath.c_str());
    }

    std::ifstream file(mapPath);
    if (!file) {
        log::error("tilemap: nao foi possivel abrir '%s'", mapPath.c_str());
        return false;
    }

    std::string line;
    int declaredLayers = 0;

    while (std::getline(file, line)) {
        std::istringstream header(line);
        std::string token;
        header >> token;

        if (token == "size") {
            header >> m_width >> m_height;
        } else if (token == "tilesize") {
            header >> m_tileSize;
        } else if (token == "layers") {
            header >> declaredLayers;
        } else if (token == "layer") {
            if (m_width <= 0 || m_height <= 0) {
                log::error("tilemap: camada antes do cabecalho 'size' em '%s'", mapPath.c_str());
                return false;
            }

            std::string layerName;
            header >> layerName;

            std::vector<int> layer(static_cast<std::size_t>(m_width) * m_height, -1);
            for (int y = 0; y < m_height; ++y) {
                if (!std::getline(file, line)) {
                    log::error("tilemap: arquivo termina no meio da camada '%s'", layerName.c_str());
                    return false;
                }
                std::istringstream row(line);
                for (int x = 0; x < m_width; ++x) {
                    int id = -1;
                    if (!(row >> id)) {
                        break;
                    }
                    layer[static_cast<std::size_t>(y) * m_width + x] = id;
                }
            }
            m_layers.push_back(std::move(layer));
        }
    }

    if (m_width <= 0 || m_height <= 0 || m_layers.empty()) {
        log::error("tilemap: mapa invalido '%s'", mapPath.c_str());
        return false;
    }

    log::info("tilemap: %dx%d, %d tiles, %d camadas (declaradas: %d)",
              m_width, m_height, m_tileSize, static_cast<int>(m_layers.size()), declaredLayers);
    return true;
}

bool Tilemap::loadRules(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        return false;
    }

    struct Rule {
        int id = 0;
        bool solid = false;
    };
    std::vector<Rule> rules;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::istringstream row(line);
        Rule rule;
        std::string name;
        int solid = 0;
        if (row >> rule.id >> name >> solid) {
            rule.solid = solid != 0;
            rules.push_back(rule);
        }
    }

    int highest = -1;
    for (const Rule& rule : rules) {
        highest = std::max(highest, rule.id);
    }
    m_solidById.assign(static_cast<std::size_t>(highest + 1), false);

    for (const Rule& rule : rules) {
        m_solidById[static_cast<std::size_t>(rule.id)] = rule.solid;
    }
    return true;
}

bool Tilemap::isSolidTile(int tileId) const {
    if (tileId < 0) {
        return false;
    }
    const auto index = static_cast<std::size_t>(tileId);
    return index < m_solidById.size() && m_solidById[index];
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

bool Tilemap::setTile(int tileX, int tileY, int tileId, int layer) {
    if (tileX < 0 || tileY < 0 || tileX >= m_width || tileY >= m_height) {
        return false;
    }
    if (layer < 0 || layer >= static_cast<int>(m_layers.size())) {
        return false;
    }
    m_layers[static_cast<std::size_t>(layer)][static_cast<std::size_t>(tileY) * m_width + tileX] = tileId;
    return true;
}

bool Tilemap::solidAt(int tileX, int tileY) const {
    if (tileX < 0 || tileY < 0 || tileX >= m_width || tileY >= m_height) {
        return true; // fora do mapa é parede
    }

    const std::size_t index = static_cast<std::size_t>(tileY) * m_width + tileX;
    for (const auto& layer : m_layers) {
        if (index < layer.size() && isSolidTile(layer[index])) {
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
    const int maxY = std::min(m_height - 1, static_cast<int>(std::ceil(visible.bottom() / tile)));

    if (minX > maxX || minY > maxY) {
        return;
    }

    for (const auto& layer : m_layers) {
        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const int id = layer[static_cast<std::size_t>(y) * m_width + x];
                if (id < 0) {
                    continue;
                }
                const Rect destination{static_cast<float>(x) * tile, static_cast<float>(y) * tile, tile, tile};
                renderer.drawSprite(m_material, destination, m_sheet.uv(id));
            }
        }
    }
}

Rect Tilemap::worldBounds() const {
    return {0.0f, 0.0f, static_cast<float>(m_width * m_tileSize), static_cast<float>(m_height * m_tileSize)};
}

} // namespace ue
