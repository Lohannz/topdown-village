#include "engine/scene/Character.h"

#include "engine/gfx/Renderer.h"

namespace ue {

const char* directionName(Direction direction) {
    switch (direction) {
        case Direction::Down: return "down";
        case Direction::Up: return "up";
        case Direction::Left: return "left";
        case Direction::Right: return "right";
    }
    return "down";
}

bool Character::loadSprite(const std::string& path, int frameWidth, int frameHeight, Renderer& renderer) {
    if (!m_sheet.load(path, frameWidth, frameHeight)) {
        return false;
    }

    m_material = renderer.createMaterial(&m_sheet.texture());
    size = {static_cast<float>(frameWidth), static_cast<float>(frameHeight)};
    registerClips();
    m_animator.play(std::string("idle_") + directionName(m_facing));
    return true;
}

void Character::registerClips() {
    const int columns = m_sheet.columns();
    if (columns <= 0) {
        return;
    }

    // Uma linha por direção, cada coluna é um quadro do ciclo de caminhada.
    for (int row = 0; row < 4; ++row) {
        const char* name = directionName(static_cast<Direction>(row));

        AnimationClip walk;
        walk.fps = 8.0f;
        for (int column = 0; column < columns; ++column) {
            walk.frames.push_back(row * columns + column);
        }
        m_animator.addClip(std::string("walk_") + name, walk);

        AnimationClip idle;
        idle.fps = 1.0f;
        idle.frames.push_back(row * columns);
        m_animator.addClip(std::string("idle_") + name, idle);
    }
}

void Character::setFacing(Direction facing) { m_facing = facing; }

void Character::updateAnimation(float dt) {
    const std::string prefix = m_moving ? "walk_" : "idle_";
    m_animator.play(prefix + directionName(m_facing));
    m_animator.update(dt);
}

void Character::draw(Renderer& renderer) {
    if (!visible || !m_material.texture()) {
        return;
    }
    renderer.drawSpriteUpright(m_material, Rect{position, size}, m_sheet.uv(m_animator.frame()));
}

Rect Character::collider() const {
    const Vec2 base = feet();
    return {base.x - m_collisionSize.x * 0.5f, base.y - m_collisionSize.y, m_collisionSize.x, m_collisionSize.y};
}

Vec2 Character::feet() const {
    return {position.x + size.x * 0.5f, position.y + size.y};
}

void Character::setFeet(const Vec2& worldFeet) {
    position = {worldFeet.x - size.x * 0.5f, worldFeet.y - size.y};
}

} // namespace ue
