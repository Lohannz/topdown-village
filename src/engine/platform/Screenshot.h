#pragma once

#include "engine/gfx/GL.h"

#include <string>

namespace ue {

/// Lê o framebuffer atual e grava em PNG.
/// Usado pelo modo `--screenshot`, que permite verificar o renderizador
/// sem depender de alguém olhar a janela.
bool captureFrame(int width, int height, const std::string& path);

} // namespace ue
