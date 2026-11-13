#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ue {

/// Imagem decodificada em memória, RGBA8, linhas de cima para baixo.
/// Separar a decodificação da GPU mantém o resto do código independente
/// do backend de imagem (hoje SDL3_image, amanhã o que for).
struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;

    [[nodiscard]] bool valid() const { return width > 0 && height > 0 && !pixels.empty(); }
};

/// Carrega um arquivo de imagem (PNG/JPG) do disco.
bool loadImage(const std::string& path, Image& out);

} // namespace ue
