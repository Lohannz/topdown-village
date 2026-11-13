#pragma once

#include "engine/scene/Character.h"

namespace game {

/// Implementação concreta de `Character` controlada pelo jogador.
///
/// É a única classe que traduz `Input` em deslocamento. Não conhece tile,
/// câmera nem renderizador: pede o movimento ao `World`.
class Player : public ue::Character {
public:
    void update(float dt, ue::World& world) override;
};

} // namespace game
