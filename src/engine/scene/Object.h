#pragma once

#include "engine/core/Rect.h"
#include "engine/core/Vec2.h"

namespace ue {

class Renderer;
class World;

/// Classe base abstrata de tudo que vive no mundo.
///
/// Contrato:
/// - `update()` e `draw()` são virtuais puros; nenhuma subclasse concreta
///   pode existir sem implementar os dois.
/// - `bounds()`, `collider()` e `depth()` têm implementação padrão e podem
///   ser sobrescritas (é o que `Character` faz com `collider()`).
/// - o destrutor é virtual porque `World` apaga através de
///   `std::unique_ptr<Object>`.
///
/// Não é uma interface pura: carrega estado (`position`, `size`, `visible`)
/// e implementação compartilhada.
///
/// `position` é o canto superior esquerdo do sprite. O y-sort usa
/// `depth()`, que é a base do sprite — por isso um personagem "na frente"
/// desenha depois de um que está atrás.
class Object {
public:
    virtual ~Object() = default;

    Vec2 position;
    Vec2 size{16.0f, 16.0f};
    bool visible = true;

    virtual void update(float dt, World& world) = 0;
    virtual void draw(Renderer& renderer) = 0;

    [[nodiscard]] virtual Rect bounds() const { return {position, size}; }

    /// Caixa usada para colisão. Por padrão é o próprio sprite; personagens
    /// reduzem para uma caixa nos pés.
    [[nodiscard]] virtual Rect collider() const { return bounds(); }

    /// Chave do y-sort: a base do sprite no mundo.
    [[nodiscard]] virtual float depth() const { return position.y + size.y; }
};

} // namespace ue
