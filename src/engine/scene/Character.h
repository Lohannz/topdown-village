#pragma once

#include "engine/gfx/Animator.h"
#include "engine/gfx/Material.h"
#include "engine/gfx/SpriteSheet.h"
#include "engine/scene/Object.h"

#include <string>

namespace ue {

class Renderer;

/// Linha da folha de sprites. A folha do projeto tem 4 linhas fixas
/// nesta ordem, uma por direção.
enum class Direction { Down = 0, Up = 1, Left = 2, Right = 3 };

[[nodiscard]] const char* directionName(Direction direction);

/// Classe abstrata para personagens animados com sprite direcional.
///
/// Implementa `draw()` e `collider()` de `Object`, mas não implementa
/// `update()`: quem define o comportamento é a subclasse concreta
/// (`Player`, `Npc`).
///
/// A colisão é separada do sprite de propósito: o sprite tem 16x24 e
/// ocupa espaço visual, mas quem decide se pode andar é uma caixa
/// pequena na base, como em qualquer jogo do gênero.
class Character : public Object {
public:
    /// A folha precisa ter as 4 linhas de direção na ordem de `Direction`.
    bool loadSprite(const std::string& path, int frameWidth, int frameHeight, Renderer& renderer);

    void setSpeed(float speed) { m_speed = speed; }
    [[nodiscard]] float speed() const { return m_speed; }

    void setFacing(Direction facing);
    [[nodiscard]] Direction facing() const { return m_facing; }

    void setMoving(bool moving) { m_moving = moving; }
    [[nodiscard]] bool moving() const { return m_moving; }

    void updateAnimation(float dt);
    void draw(Renderer& renderer) override;

    /// Caixa de colisão centrada na base do sprite.
    [[nodiscard]] Rect collider() const override;
    [[nodiscard]] Vec2 feet() const;
    void setFeet(const Vec2& worldFeet);

    void setCollisionSize(const Vec2& size) { m_collisionSize = size; }

protected:
    void registerClips();

    SpriteSheet m_sheet;
    Material m_material;
    Animator m_animator;
    float m_speed = 80.0f;
    Vec2 m_collisionSize{10.0f, 8.0f};
    Direction m_facing = Direction::Down;
    bool m_moving = false;
};

} // namespace ue
