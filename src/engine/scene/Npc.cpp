#include "engine/scene/Npc.h"

#include "engine/scene/World.h"

#include <cmath>
#include <utility>

namespace ue {
namespace {
constexpr float kAttentionRadius = 34.0f;
constexpr float kAttentionLinger = 0.6f;
} // namespace

void Npc::configure(std::string name, std::vector<std::string> lines, Direction homeFacing) {
    m_name = std::move(name);
    m_lines = std::move(lines);
    m_homeFacing = homeFacing;
    setFacing(m_homeFacing);
}

void Npc::faceTowards(const Vec2& target) {
    const Vec2 delta = target - feet();
    if (std::fabs(delta.x) > std::fabs(delta.y)) {
        setFacing(delta.x > 0.0f ? Direction::Right : Direction::Left);
    } else {
        setFacing(delta.y > 0.0f ? Direction::Down : Direction::Up);
    }
}

void Npc::update(float dt, World& world) {
    Object* player = world.player();

    bool attentive = false;
    if (player != nullptr) {
        const Vec2 distance = player->position - position;
        if (distance.length() < kAttentionRadius) {
            faceTowards(player->position);
            m_attentionTimer = kAttentionLinger;
            attentive = true;
        }
    }

    if (!attentive) {
        m_attentionTimer -= dt;
        if (m_attentionTimer <= 0.0f) {
            setFacing(m_homeFacing);
        }
    }

    updateAnimation(dt);
}

} // namespace ue
