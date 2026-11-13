#include "game/Player.h"

#include "engine/platform/Input.h"
#include "engine/scene/World.h"

#include <cmath>

namespace game {

void Player::update(float dt, ue::World& world) {
    const ue::Vec2 axis =
        world.inputCaptured() ? ue::Vec2{0.0f, 0.0f} : world.input().movementAxis();
    const bool wantsToMove = axis.lengthSquared() > 0.0001f;

    setMoving(wantsToMove);

    if (wantsToMove) {
        // A direção escolhida é a do eixo dominante: andar na diagonal
        // mantém a última direção "forte", como no gênero.
        if (std::fabs(axis.x) >= std::fabs(axis.y)) {
            setFacing(axis.x > 0.0f ? ue::Direction::Right : ue::Direction::Left);
        } else {
            setFacing(axis.y > 0.0f ? ue::Direction::Down : ue::Direction::Up);
        }

        const ue::Vec2 delta = axis * speed() * dt;
        const ue::Vec2 applied = world.moveWithCollision(collider(), delta);
        position += applied;
    }

    updateAnimation(dt);
}

} // namespace game
