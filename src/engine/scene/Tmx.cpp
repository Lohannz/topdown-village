#include "engine/scene/Tmx.h"

#include "engine/core/Log.h"

#include "tinyxml2.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>

namespace ue {
namespace {

using tinyxml2::XMLElement;

constexpr std::uint32_t kFlipH = 0x80000000u;
constexpr std::uint32_t kFlipV = 0x40000000u;
constexpr std::uint32_t kFlipD = 0x20000000u;
constexpr std::uint32_t kGidMask = 0x0FFFFFFFu;

std::string dirOf(const std::string& path) {
    return std::filesystem::path(path).parent_path().string();
}

std::string stemOf(const std::string& path) {
    return std::filesystem::path(path).stem().string();
}

/// Resolve `relative` contra a pasta `base`. Caminho absoluto passa
/// direto, o que deixa o loader aceitar mapa fora da árvore de assets.
std::string joinPath(const std::string& base, const std::string& relative) {
    const std::filesystem::path path(relative);
    if (path.is_absolute()) {
        return path.lexically_normal().string();
    }
    return (std::filesystem::path(base) / path).lexically_normal().string();
}

int intAttr(const XMLElement& element, const char* name, int fallback) {
    int value = fallback;
    if (element.QueryIntAttribute(name, &value) != tinyxml2::XML_SUCCESS) {
        return fallback;
    }
    return value;
}

unsigned unsignedAttr(const XMLElement& element, const char* name, unsigned fallback) {
    unsigned value = fallback;
    if (element.QueryUnsignedAttribute(name, &value) != tinyxml2::XML_SUCCESS) {
        return fallback;
    }
    return value;
}

float floatAttr(const XMLElement& element, const char* name, float fallback) {
    float value = fallback;
    if (element.QueryFloatAttribute(name, &value) != tinyxml2::XML_SUCCESS) {
        return fallback;
    }
    return value;
}

std::string textAttr(const XMLElement& element, const char* name, const char* fallback = "") {
    const char* value = element.Attribute(name);
    return value != nullptr ? value : fallback;
}

bool boolValue(const std::string& text, bool fallback) {
    if (text == "true" || text == "1") {
        return true;
    }
    if (text == "false" || text == "0") {
        return false;
    }
    return fallback;
}

bool boolAttr(const XMLElement& element, const char* name, bool fallback) {
    const char* value = element.Attribute(name);
    return value != nullptr ? boolValue(value, fallback) : fallback;
}

float floatValue(const std::string& text, float fallback) {
    try {
        std::size_t used = 0;
        const float value = std::stof(text, &used);
        return used > 0 ? value : fallback;
    } catch (const std::exception&) {
        return fallback;
    }
}

/// `<properties><property name="solid" value="true"/></properties>`.
/// Aceita `value` como atributo ou como texto do elemento.
std::map<std::string, std::string> readProperties(const XMLElement& element) {
    std::map<std::string, std::string> values;
    const XMLElement* properties = element.FirstChildElement("properties");
    if (properties == nullptr) {
        return values;
    }
    for (const XMLElement* property = properties->FirstChildElement("property"); property != nullptr;
         property = property->NextSiblingElement("property")) {
        const char* name = property->Attribute("name");
        if (name == nullptr) {
            continue;
        }
        const char* value = property->Attribute("value");
        if (value == nullptr) {
            value = property->GetText();
        }
        values[name] = value != nullptr ? value : "";
    }
    return values;
}

void applyTileProperties(const std::map<std::string, std::string>& values, TmxTile& tile) {
    const auto get = [&values](const char* key) -> const std::string* {
        const auto found = values.find(key);
        return found == values.end() ? nullptr : &found->second;
    };
    if (const std::string* value = get("name")) {
        tile.name = *value;
    }
    if (const std::string* value = get("solid")) {
        tile.solid = boolValue(*value, tile.solid);
    }
    if (const std::string* value = get("upright")) {
        tile.upright = boolValue(*value, tile.upright);
    }
    if (const std::string* value = get("collider_w")) {
        tile.colliderWidth = floatValue(*value, tile.colliderWidth);
    }
    if (const std::string* value = get("collider_h")) {
        tile.colliderHeight = floatValue(*value, tile.colliderHeight);
    }
}

/// Regras no formato do motor (`<id> <nome> <solido> <em_pe>`), usado
/// como fallback quando o `.tsx` não declara propriedades.
void applyRules(const std::string& path, std::vector<TmxTile>& tiles) {
    std::ifstream file(path);
    if (!file) {
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::istringstream row(line);
        int id = -1;
        std::string name;
        int solid = 0;
        int upright = 0;
        if (!(row >> id >> name >> solid)) {
            continue;
        }
        row >> upright; // coluna opcional
        if (id < 0) {
            continue;
        }
        if (static_cast<std::size_t>(id) >= tiles.size()) {
            tiles.resize(static_cast<std::size_t>(id) + 1);
        }
        TmxTile& tile = tiles[static_cast<std::size_t>(id)];
        tile.id = id;
        tile.name = name;
        tile.solid = solid != 0;
        tile.upright = upright != 0;
    }
}

void applyRulesIfExists(const std::string& path, std::vector<TmxTile>& tiles) {
    if (std::filesystem::exists(path)) {
        applyRules(path, tiles);
    }
}

/// O Tiled grava o CSV com vírgula final e quebras de linha. Qualquer
/// caractere que não seja dígito separa números. Célula vazia é `0`;
/// um valor negativo (mapa feito à mão) vira 0 em vez de perder o sinal.
bool parseCsv(const char* text, std::vector<std::uint32_t>& cells) {
    cells.clear();
    if (text == nullptr) {
        return false;
    }

    std::uint64_t value = 0;
    bool hasDigits = false;
    bool negative = false;
    for (const char* cursor = text; *cursor != '\0'; ++cursor) {
        const char ch = *cursor;
        if (ch >= '0' && ch <= '9') {
            value = value * 10 + static_cast<std::uint64_t>(ch - '0');
            hasDigits = true;
        } else if (hasDigits) {
            cells.push_back(negative ? 0u : static_cast<std::uint32_t>(value));
            value = 0;
            hasDigits = false;
            negative = false;
        } else if (ch == '-') {
            negative = true;
        }
    }
    if (hasDigits) {
        cells.push_back(negative ? 0u : static_cast<std::uint32_t>(value));
    }
    return !cells.empty();
}

/// Lê um `<tileset>` do mapa (externo via `source` ou embutido).
bool loadTileset(const XMLElement& element, const std::string& mapDir, TmxTileset& out,
                 std::string& error) {
    out.firstgid = intAttr(element, "firstgid", 1);

    tinyxml2::XMLDocument document;
    const XMLElement* root = &element;
    std::string tsxDir = mapDir;
    std::string tsxPath;

    const char* source = element.Attribute("source");
    if (source != nullptr) {
        tsxPath = joinPath(mapDir, source);
        if (document.LoadFile(tsxPath.c_str()) != tinyxml2::XML_SUCCESS) {
            error = "nao abriu o tileset '" + tsxPath + "'";
            return false;
        }
        root = document.RootElement();
        if (root == nullptr || std::string(root->Name()) != "tileset") {
            error = "tileset invalido em '" + tsxPath + "'";
            return false;
        }
        tsxDir = dirOf(tsxPath);
    }

    out.name = textAttr(*root, "name", "tileset");
    out.tileWidth = intAttr(*root, "tilewidth", 16);
    out.tileHeight = intAttr(*root, "tileheight", 16);
    out.tileCount = intAttr(*root, "tilecount", 0);
    out.columns = intAttr(*root, "columns", 0);

    // Tileset de grade: uma imagem só, recortada em células.
    if (const XMLElement* image = root->FirstChildElement("image")) {
        out.image = joinPath(tsxDir, textAttr(*image, "source"));
        out.imageWidth = intAttr(*image, "width", 0);
        out.imageHeight = intAttr(*image, "height", 0);
    }

    if (out.columns <= 0 && out.imageWidth > 0 && out.tileWidth > 0) {
        out.columns = out.imageWidth / out.tileWidth;
    }
    if (out.tileCount <= 0 && out.imageHeight > 0 && out.tileHeight > 0 && out.columns > 0) {
        out.tileCount = out.columns * (out.imageHeight / out.tileHeight);
    }
    if (out.tileCount > 0) {
        out.tiles.resize(static_cast<std::size_t>(out.tileCount));
    }

    // Regras de fallback: ao lado da imagem (`tileset.rules`) ou do
    // `.tsx` (`ground.rules`). Propriedades do TSX vêm depois e vencem.
    if (!out.image.empty()) {
        applyRulesIfExists(joinPath(dirOf(out.image), stemOf(out.image) + ".rules"), out.tiles);
    }
    if (!tsxPath.empty()) {
        applyRulesIfExists(joinPath(tsxDir, out.name + ".rules"), out.tiles);
    }

    // `<tile id="...">`: imagem (image collection) e propriedades.
    for (const XMLElement* tileElement = root->FirstChildElement("tile"); tileElement != nullptr;
         tileElement = tileElement->NextSiblingElement("tile")) {
        const int id = intAttr(*tileElement, "id", -1);
        if (id < 0) {
            continue;
        }
        if (static_cast<std::size_t>(id) >= out.tiles.size()) {
            out.tiles.resize(static_cast<std::size_t>(id) + 1);
        }
        TmxTile& tile = out.tiles[static_cast<std::size_t>(id)];
        tile.id = id;
        if (tile.name.empty()) {
            tile.name = textAttr(*tileElement, "type");
        }
        if (tile.name.empty()) {
            tile.name = textAttr(*tileElement, "class");
        }

        if (const XMLElement* image = tileElement->FirstChildElement("image")) {
            tile.image = joinPath(tsxDir, textAttr(*image, "source"));
            tile.width = intAttr(*image, "width", 0);
            tile.height = intAttr(*image, "height", 0);
            if (tile.name.empty()) {
                tile.name = stemOf(tile.image);
            }
        }

        applyTileProperties(readProperties(*tileElement), tile);
    }

    return true;
}

} // namespace

TmxGid resolveGid(const std::vector<TmxTileset>& tilesets, std::uint32_t gid) {
    TmxGid out;
    if ((gid & kFlipH) != 0) {
        out.flags |= 1;
    }
    if ((gid & kFlipV) != 0) {
        out.flags |= 2;
    }
    if ((gid & kFlipD) != 0) {
        out.flags |= 4;
    }

    gid &= kGidMask;
    if (gid == 0) {
        return out;
    }

    // Vale o tileset de MAIOR firstgid que ainda seja <= gid.
    for (int i = 0; i < static_cast<int>(tilesets.size()); ++i) {
        if (tilesets[static_cast<std::size_t>(i)].firstgid <= static_cast<int>(gid) &&
            (out.tileset < 0 ||
             tilesets[static_cast<std::size_t>(i)].firstgid >
                 tilesets[static_cast<std::size_t>(out.tileset)].firstgid)) {
            out.tileset = i;
        }
    }
    if (out.tileset >= 0) {
        out.local = static_cast<int>(gid) - tilesets[static_cast<std::size_t>(out.tileset)].firstgid;
    }
    return out;
}

bool TmxMap::load(const std::string& path) {
    m_error.clear();
    directory = dirOf(path);

    tinyxml2::XMLDocument document;
    if (document.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) {
        const char* reason = document.ErrorStr();
        m_error = "XML invalido em '" + path + "': " + (reason != nullptr ? reason : "erro desconhecido");
        return false;
    }

    const XMLElement* map = document.RootElement();
    if (map == nullptr || std::string(map->Name()) != "map") {
        m_error = "'" + path + "' nao tem <map> na raiz";
        return false;
    }

    const std::string orientation = textAttr(*map, "orientation", "orthogonal");
    if (orientation != "orthogonal") {
        m_error = "mapa '" + path + "' e '" + orientation + "'; use orthogonal (o 3/4 e so tilt da camera)";
        return false;
    }
    if (boolAttr(*map, "infinite", false)) {
        m_error = "mapa '" + path + "' e infinito; use tamanho fixo (Infinite desligado)";
        return false;
    }

    width = intAttr(*map, "width", 0);
    height = intAttr(*map, "height", 0);
    tileWidth = intAttr(*map, "tilewidth", 16);
    tileHeight = intAttr(*map, "tileheight", 16);
    if (width <= 0 || height <= 0 || tileWidth <= 0 || tileHeight <= 0) {
        m_error = "cabecalho do mapa invalido em '" + path + "'";
        return false;
    }

    for (const XMLElement* child = map->FirstChildElement(); child != nullptr;
         child = child->NextSiblingElement()) {
        const std::string name = child->Name();

        if (name == "tileset") {
            TmxTileset tileset;
            if (!loadTileset(*child, directory, tileset, m_error)) {
                return false;
            }
            tilesets.push_back(std::move(tileset));
            continue;
        }

        if (name == "group") {
            // O loader lê camadas de primeiro nível. Um grupo some em
            // silêncio, então avisa alto: mapa "vazio" é o sintoma.
            log::warn("tilemap: grupo '%s' ignorado; mova as camadas para a raiz do mapa",
                      textAttr(*child, "name", "?").c_str());
            continue;
        }

        if (name == "layer") {
            TmxLayer layer;
            layer.name = textAttr(*child, "name", "layer");
            layer.visible = boolAttr(*child, "visible", true);
            layer.width = intAttr(*child, "width", width);
            layer.height = intAttr(*child, "height", height);

            const XMLElement* data = child->FirstChildElement("data");
            if (data == nullptr) {
                m_error = "camada '" + layer.name + "' sem <data>";
                return false;
            }
            const std::string encoding = textAttr(*data, "encoding", "xml");
            if (encoding != "csv") {
                m_error = "camada '" + layer.name + "' usa encoding '" + encoding +
                          "'; no Tiled escolha CSV (sem compressao)";
                return false;
            }
            const std::string compression = textAttr(*data, "compression", "");
            if (!compression.empty()) {
                m_error = "camada '" + layer.name + "' usa compressao '" + compression +
                          "'; desligue a compressao no Tiled";
                return false;
            }

            if (!parseCsv(data->GetText(), layer.gids)) {
                m_error = "camada '" + layer.name + "' sem dados CSV";
                return false;
            }
            const auto expected =
                static_cast<std::size_t>(layer.width) * static_cast<std::size_t>(layer.height);
            if (layer.gids.size() != expected) {
                m_error = "camada '" + layer.name + "' tem " + std::to_string(layer.gids.size()) +
                          " celulas; esperado " + std::to_string(expected);
                return false;
            }
            layers.push_back(std::move(layer));
            continue;
        }

        if (name == "objectgroup") {
            if (!boolAttr(*child, "visible", true)) {
                continue;
            }
            for (const XMLElement* object = child->FirstChildElement("object"); object != nullptr;
                 object = object->NextSiblingElement("object")) {
                const unsigned gid = unsignedAttr(*object, "gid", 0);

                TmxObject out;
                out.name = textAttr(*object, "name", "");
                out.type = textAttr(*object, "type");
                if (out.type.empty()) {
                    out.type = textAttr(*object, "class");
                }
                out.gid = gid;
                out.x = floatAttr(*object, "x", 0.0f);
                out.y = floatAttr(*object, "y", 0.0f);
                out.width = floatAttr(*object, "width", 0.0f);
                out.height = floatAttr(*object, "height", 0.0f);
                out.properties = readProperties(*object);

                // gid 0 é retângulo/ponto de marcação (porta, gatilho):
                // não tem imagem, mas carrega propriedades.
                if (gid == 0) {
                    objects.push_back(std::move(out));
                    continue;
                }

                const TmxGid ref = resolveGid(tilesets, gid);
                if (ref.tileset < 0 || ref.local < 0 ||
                    static_cast<std::size_t>(ref.local) >=
                        tilesets[static_cast<std::size_t>(ref.tileset)].tiles.size()) {
                    m_error = "objeto '" + out.name + "' aponta para um GID sem tileset";
                    return false;
                }

                const TmxTileset& tileset = tilesets[static_cast<std::size_t>(ref.tileset)];
                const TmxTile& tile = tileset.tiles[static_cast<std::size_t>(ref.local)];

                if (out.width <= 0.0f) {
                    out.width = static_cast<float>(tile.width > 0 ? tile.width : tileset.tileWidth);
                }
                if (out.height <= 0.0f) {
                    out.height = static_cast<float>(tile.height > 0 ? tile.height : tileset.tileHeight);
                }
                out.tileset = ref.tileset;
                out.localId = ref.local;
                out.flags = ref.flags;

                // Herda do tile e deixa o objeto sobrescrever.
                out.solid = tile.solid;
                out.upright = tile.upright;
                out.colliderWidth = tile.colliderWidth;
                out.colliderHeight = tile.colliderHeight;
                if (out.name.empty()) {
                    out.name = tile.name;
                }

                const auto& values = out.properties;
                const auto get = [&values](const char* key) -> const std::string* {
                    const auto found = values.find(key);
                    return found == values.end() ? nullptr : &found->second;
                };
                if (const std::string* value = get("solid")) {
                    out.solid = boolValue(*value, out.solid);
                }
                if (const std::string* value = get("upright")) {
                    out.upright = boolValue(*value, out.upright);
                }
                if (const std::string* value = get("collider_w")) {
                    out.colliderWidth = floatValue(*value, out.colliderWidth);
                }
                if (const std::string* value = get("collider_h")) {
                    out.colliderHeight = floatValue(*value, out.colliderHeight);
                }

                if (!tileset.image.empty()) {
                    // Tile object de um tileset de grade: recorta a célula.
                    const int columns = std::max(1, tileset.columns);
                    const int imageWidth = tileset.imageWidth > 0
                                               ? tileset.imageWidth
                                               : columns * tileset.tileWidth;
                    const int rows = std::max(1, (tileset.tileCount + columns - 1) / columns);
                    const int imageHeight = tileset.imageHeight > 0
                                                ? tileset.imageHeight
                                                : rows * tileset.tileHeight;
                    const int column = ref.local % columns;
                    const int row = ref.local / columns;
                    out.image = tileset.image;
                    out.uv = {static_cast<float>(column * tileset.tileWidth) /
                                  static_cast<float>(imageWidth),
                              static_cast<float>(row * tileset.tileHeight) /
                                  static_cast<float>(imageHeight),
                              static_cast<float>(tileset.tileWidth) /
                                  static_cast<float>(imageWidth),
                              static_cast<float>(tileset.tileHeight) /
                                  static_cast<float>(imageHeight)};
                } else {
                    out.image = tile.image;
                    out.uv = {0.0f, 0.0f, 1.0f, 1.0f};
                }

                if (out.image.empty()) {
                    m_error = "objeto '" + out.name + "' sem imagem no tileset '" + tileset.name + "'";
                    return false;
                }
                objects.push_back(std::move(out));
            }
            continue;
        }

        // Camadas de imagem e grupos ainda não são usados; ignorar em
        // silêncio evita quebrar mapas que tenham um fundo decorativo.
    }

    return true;
}

} // namespace ue
