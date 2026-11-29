#pragma once

#include "engine/core/Rect.h"
#include "engine/core/Vec2.h"
#include "engine/gfx/Material.h"
#include "engine/gfx/SpriteSheet.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace ue {

class Renderer;

/// Mapa em tiles, carregado de um arquivo texto simples.
///
/// Formato (`assets/maps/village.map`):
///   version 1
///   size <largura> <altura>
///   tilesize <pixels>
///   tileset <nome>                    atlas padrão (opcional)
///   layers <n>
///   layer <nome> [tileset <nome>]     uma matriz por camada
///   <n linhas com largura inteiros, -1 = vazio>
///   ...
///   prop <nome> <tileX> <tileY>       sprite maior que um tile (opcional)
///
/// Um atlas `<nome>` é `<dir>/<nome>.png` recortado em células
/// `tilesize` mais `<dir>/<nome>.rules` com as regras por id.
///
/// Os ids de uma camada são locais ao atlas dela: 8 pode ser árvore em um
/// atlas e grama em outro. Por isso `isSolidTile` e `isUprightTile`
/// recebem a camada, e o jogo pergunta o id pelo nome (`tileIdByName`) em
/// vez de fixar números no código.
class Tilemap {
public:
    /// Um atlas carregado: imagem, material, regras e nomes.
    struct Atlas {
        std::string name;
        SpriteSheet sheet;
        Material material;
        std::vector<bool> solid;
        std::vector<bool> upright;
        std::unordered_map<std::string, int> idsByName;
    };

    /// Um sprite grande declarado no mapa. A posição é o tile onde ficam
    /// os **pés** do desenho (a base), não o canto superior esquerdo.
    ///
    /// Em `.map` só `name` e `tileX/tileY` são preenchidos: o jogo usa o
    /// catálogo (`kProps`) para achar a imagem e o colisor. Em `.tmx` o
    /// objeto já traz tudo (imagem, recorte, tamanho, colisor), então o
    /// jogo não precisa de catálogo nenhum.
    struct PropPlacement {
        std::string name;
        int tileX = 0;
        int tileY = 0;
        Vec2 feet{};
        std::string image; // vazio = catálogo do jogo
        Rect uv{0.0f, 0.0f, 1.0f, 1.0f};
        Vec2 size{};
        float colliderWidth = 0.0f;
        float colliderHeight = 0.0f;
        bool upright = true;
        bool solid = true;
        /// Espelho do tile object no Tiled: 1 = H, 2 = V, 4 = diagonal.
        int flags = 0;
    };

    /// Uma porta autorada no Tiled: um objeto (retângulo/ponto) com
    /// `type="door"` e as propriedades `to_map`, `to_x` e `to_y`.
    ///
    /// `tileX`/`tileY` são a célula do gatilho (onde os pés do jogador
    /// precisam estar), não o canto do retângulo.
    struct DoorPlacement {
        int tileX = 0;
        int tileY = 0;
        std::string toMap;
        int toTileX = 0;
        int toTileY = 0;
    };

    /// `fallbackTileset` e `fallbackRules` valem para mapas que não
    /// declaram `tileset`, o que mantém os mapas antigos abrindo.
    bool load(const std::string& mapPath, const std::string& fallbackTileset,
              const std::string& fallbackRules, Renderer& renderer);

    /// Onde os atlas são procurados, relativo à raiz de assets.
    void setTilesetDirectory(std::string directory) { m_tilesetDir = std::move(directory); }

    /// Desenha as camadas visíveis dentro de `visible`, descartando
    /// os tiles fora da tela antes de gerar vértices.
    void draw(Renderer& renderer, const Rect& visible) const;

    [[nodiscard]] bool solidAt(int tileX, int tileY) const;

    /// Regras do id no atlas da camada. Recebe a camada porque o id é
    /// local ao atlas: sem isso, 8 em `props` herdaria a regra de 8 em
    /// `chao`.
    [[nodiscard]] bool isSolidTile(int tileId, int layer) const;
    [[nodiscard]] bool isUprightTile(int tileId, int layer) const;

    /// Id do tile com este nome nas regras do atlas da camada.
    /// Retorna -1 quando o atlas não tem esse nome.
    [[nodiscard]] int tileIdByName(const std::string& name, int layer) const;

    /// Id do tile na camada indicada. Retorna -1 para vazio, camada
    /// inválida ou fora do mapa.
    [[nodiscard]] int tileAt(int tileX, int tileY, int layer) const;

    /// Flags de espelho/rotação da célula: 1 = horizontal, 2 = vertical,
    /// 4 = diagonal. Vem dos bits altos do GID do Tiled.
    [[nodiscard]] int tileFlip(int tileX, int tileY, int layer) const;

    /// Troca o id do tile (use -1 para apagar). Retorna false se a
    /// coordenada ou a camada não existirem.
    bool setTile(int tileX, int tileY, int tileId, int layer);

    [[nodiscard]] int width() const { return m_width; }
    [[nodiscard]] int height() const { return m_height; }
    [[nodiscard]] int tileSize() const { return m_tileSize; }
    [[nodiscard]] int layerCount() const { return static_cast<int>(m_layers.size()); }
    [[nodiscard]] Rect worldBounds() const;

    /// Sprites grandes declarados no mapa, na ordem do arquivo. Vazio na
    /// maioria dos mapas: uma casa é um `prop`, não seis tiles.
    [[nodiscard]] const std::vector<PropPlacement>& props() const { return m_props; }

    /// Portas autoradas na object layer do `.tmx`. Os mapas `.map`
    /// antigos usam a tabela estática do jogo e vêm vazios aqui.
    [[nodiscard]] const std::vector<DoorPlacement>& doors() const { return m_doors; }

    [[nodiscard]] int atlasCount() const { return static_cast<int>(m_atlases.size()); }
    [[nodiscard]] int layerAtlas(int layer) const;
    [[nodiscard]] const Atlas* atlas(int index) const;

private:
    void reset();
    bool loadTmx(const std::string& mapPath, Renderer& renderer);
    bool loadRules(Atlas& atlas, const std::string& path);
    int atlasIndex(const std::string& name, const std::string& imagePath,
                   const std::string& rulesPath, Renderer& renderer);

    /// unique_ptr porque `Material` guarda `Texture*`: mover o vetor
    /// invalidaria os ponteiros.
    std::vector<std::unique_ptr<Atlas>> m_atlases;
    std::unordered_map<std::string, int> m_atlasByName;
    std::vector<std::vector<int>> m_layers;
    std::vector<int> m_layerAtlas;
    /// Flags de espelho por célula, paralelo a `m_layers`. Vazio nos
    /// mapas `.map` (nunca têm rotação).
    std::vector<std::vector<std::uint8_t>> m_flip;
    std::vector<PropPlacement> m_props;
    std::vector<DoorPlacement> m_doors;
    std::string m_tilesetDir = "tiles";
    int m_width = 0;
    int m_height = 0;
    int m_tileSize = 16;
};

} // namespace ue
