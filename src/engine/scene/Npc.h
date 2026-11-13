#pragma once

#include "engine/scene/Character.h"

#include <string>
#include <vector>

namespace ue {

/// Implementação concreta de `Character` controlada pelo jogo.
///
/// Nesta versão ele é deliberadamente simples: fica parado, se vira
/// para o jogador quando ele chega perto e volta à pose original depois.
/// Nada de pathfinding — está fora do escopo (ver DESIGN.md).
class Npc : public Character {
public:
    void configure(std::string name, std::vector<std::string> lines, Direction homeFacing = Direction::Down);

    void update(float dt, World& world) override;

    [[nodiscard]] const std::string& name() const { return m_name; }
    [[nodiscard]] const std::vector<std::string>& lines() const { return m_lines; }

    void faceTowards(const Vec2& target);

private:
    std::string m_name;
    std::vector<std::string> m_lines;
    Direction m_homeFacing = Direction::Down;
    float m_attentionTimer = 0.0f;
};

} // namespace ue
