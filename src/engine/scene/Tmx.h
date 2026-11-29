#pragma once

#include "engine/core/Rect.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ue {

/// Um tile de um tileset, com as regras que o motor consulta.
///
/// As propriedades vêm do `.tsx` (`solid`, `upright`, `collider_w`,
/// `collider_h`, `name`). Quando o `.tsx` não tem nenhuma, o loader
/// procura um `.rules` ao lado da imagem ou do `.tsx` — assim os mapas
/// antigos continuam funcionando.
struct TmxTile {
    int id = -1;
    std::string name;
    std::string image; // caminho completo; só em image collection
    int width = 0;
    int height = 0;
    bool solid = false;
    bool upright = false;
    float colliderWidth = 0.0f;
    float colliderHeight = 0.0f;
};

/// Um tileset do TMX/TSX já resolvido (caminhos absolutos).
struct TmxTileset {
    std::string name;
    int firstgid = 1;
    int tileWidth = 16;
    int tileHeight = 16;
    int tileCount = 0;
    int columns = 0;
    std::string image; // vazio = image collection (cada tile tem o seu PNG)
    int imageWidth = 0;
    int imageHeight = 0;
    std::vector<TmxTile> tiles; // indexado pelo id local
};

struct TmxLayer {
    std::string name;
    bool visible = true;
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> gids;
};

/// Um objeto do TMX. `gid != 0` é um tile (sprite); `gid == 0` é um
/// retângulo/ponto de marcação — é assim que uma porta é autorada.
///
/// `x`/`y` são pixels e, para tile object, o canto **inferior
/// esquerdo**. Quem converte para os pés é o `Tilemap`.
struct TmxObject {
    std::string name;
    std::string type;
    std::uint32_t gid = 0;
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    bool solid = true;
    bool upright = true;
    float colliderWidth = 0.0f;
    float colliderHeight = 0.0f;
    std::string image;
    Rect uv{0.0f, 0.0f, 1.0f, 1.0f};
    int tileset = -1;
    int localId = -1;
    /// Bits de espelho do GID do objeto: 1 = horizontal, 2 = vertical,
    /// 4 = diagonal.
    int flags = 0;
    std::map<std::string, std::string> properties;
};

/// Um GID resolvido: tileset, id local e flags de espelho.
struct TmxGid {
    int tileset = -1;
    int local = -1;
    /// 1 = horizontal, 2 = vertical, 4 = diagonal (os bits altos do GID).
    std::uint8_t flags = 0;
};

/// Separa os bits de espelho e resolve `gid - firstgid`.
[[nodiscard]] TmxGid resolveGid(const std::vector<TmxTileset>& tilesets, std::uint32_t gid);

/// Leitura de um `.tmx` (e dos `.tsx` apontados por ele).
///
/// O loader não desenha nada: devolve a estrutura acima. Quem monta
/// atlas, camadas e props é o `Tilemap`.
struct TmxMap {
    int width = 0;
    int height = 0;
    int tileWidth = 16;
    int tileHeight = 16;
    std::string directory; // pasta do .tmx, para resolver caminhos relativos
    std::vector<TmxTileset> tilesets;
    std::vector<TmxLayer> layers;
    std::vector<TmxObject> objects;

    bool load(const std::string& path);

    [[nodiscard]] const std::string& error() const { return m_error; }

private:
    std::string m_error;
};

} // namespace ue
