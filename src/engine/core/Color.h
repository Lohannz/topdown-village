#pragma once

#include <cstdint>

namespace ue {

/// Cor RGBA em 8 bits por canal. O renderizador envia como 4 bytes
/// normalizados no vértice, então tons ficam exatos em pixel art.
struct Color {
    std::uint8_t r = 255;
    std::uint8_t g = 255;
    std::uint8_t b = 255;
    std::uint8_t a = 255;

    constexpr Color() = default;
    constexpr Color(std::uint8_t r_, std::uint8_t g_, std::uint8_t b_, std::uint8_t a_ = 255)
        : r(r_), g(g_), b(b_), a(a_) {}

    static constexpr Color white() { return {255, 255, 255, 255}; }
    static constexpr Color black() { return {0, 0, 0, 255}; }

    /// Tinge mantendo o alfa. Útil para sombras e escurecimento.
    [[nodiscard]] constexpr Color withAlpha(std::uint8_t alpha) const { return {r, g, b, alpha}; }

    [[nodiscard]] constexpr Color scaled(float f) const {
        auto clamp = [](float v) -> std::uint8_t {
            return static_cast<std::uint8_t>(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v));
        };
        return {clamp(r * f), clamp(g * f), clamp(b * f), a};
    }
};

} // namespace ue
