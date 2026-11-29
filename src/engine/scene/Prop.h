#pragma once

#include "engine/core/Rect.h"
#include "engine/core/Vec2.h"
#include "engine/gfx/Material.h"
#include "engine/gfx/Texture.h"
#include "engine/scene/Object.h"

#include <string>

namespace ue {

class Renderer;

/// Sprite estático de tamanho livre: casa, árvore, pedra, placa.
///
/// O tilemap só sabe desenhar células de `tilesize`. Uma casa de 48x32
/// não é "seis tiles": é **um** desenho, com uma âncora nos pés e um
/// colisor próprio. Por isso ela entra no `World` como objeto e
/// participa do y-sort — o jogador passa na frente ou atrás conforme a
/// base, e não conforme a camada.
///
/// O desenho e a colisão são independentes: uma casa de 48x32 pode ter
/// colisor de 40x10 no rodapé, deixando o telhado atravessável.
class Prop : public Object {
public:
    Prop() = default;
    ~Prop() override = default;

    // `Material` guarda `Texture*`: mover o Prop depois do `load`
    // deixaria o ponteiro apontando para o lugar errado.
    Prop(const Prop&) = delete;
    Prop& operator=(const Prop&) = delete;
    Prop(Prop&&) = delete;
    Prop& operator=(Prop&&) = delete;

    /// Carrega a imagem inteira e define `size` como o tamanho real
    /// dela em pixels (que é a unidade de mundo do projeto).
    bool load(const std::string& imagePath, Renderer& renderer);

    /// Carrega só um recorte da imagem (uma célula de atlas) e usa
    /// `sizePixels` como tamanho de desenho. É o caminho de um tile
    /// object do Tiled que aponta para um tileset de grade: a casa pode
    /// ser um tile de 16x16 esticado para 48x32, por exemplo.
    ///
    /// `uv` é normalizado (0..1). `sizePixels` zero usa o tamanho da
    /// imagem inteira.
    bool loadRegion(const std::string& imagePath, const Rect& uv, const Vec2& sizePixels,
                    Renderer& renderer);

    void update(float dt, World& world) override;
    void draw(Renderer& renderer) override;

    /// Tamanho da "pegada" que bloqueia, centrada na base.
    /// Zero (padrão) = decorativo, não bloqueia.
    void setCollisionSize(const Vec2& size) { m_collisionSize = size; }
    [[nodiscard]] Rect collider() const override;

    /// Põe a base do sprite em `feet`, a mesma convenção de `Character`.
    void setFeet(const Vec2& feet);
    [[nodiscard]] Vec2 feet() const { return {position.x + size.x * 0.5f, position.y + size.y}; }

    /// `true` desenha em pé (billboard): a altura não é comprimida pela
    /// câmera 3/4. Casa e árvore ficam eretas; um tapete ou uma sombra
    /// ficam deitados.
    void setUpright(bool upright) { m_upright = upright; }
    [[nodiscard]] bool upright() const { return m_upright; }

    /// Espelho do desenho: 1 = horizontal, 2 = vertical, 4 = diagonal
    /// (os mesmos bits do GID do Tiled).
    void setFlip(int flags) { m_flip = flags; }
    [[nodiscard]] int flip() const { return m_flip; }

private:
    Texture m_texture;
    Material m_material;
    Rect m_uv{0.0f, 0.0f, 1.0f, 1.0f};
    Vec2 m_collisionSize{0.0f, 0.0f};
    bool m_upright = true;
    int m_flip = 0;
};

} // namespace ue
