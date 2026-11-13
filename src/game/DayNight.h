#pragma once

#include "engine/core/Color.h"

namespace ue {
class GameTime;
}

namespace game {

/// Cor de luz ambiente para a hora atual, multiplicada no shader.
/// `warmth` vai de -1 (frio) a +1 (quente); 0 é a paleta original.
/// É política de jogo: a engine fornece o relógio, não a paleta.
ue::Color ambientAt(const ue::GameTime& time, float warmth = 0.0f);

} // namespace game
