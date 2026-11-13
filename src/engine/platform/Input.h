#pragma once

#include "engine/core/Vec2.h"

#include <array>
#include <cstddef>

namespace ue {

enum class Key : int {
    W = 0,
    A,
    S,
    D,
    Up,
    Down,
    Left,
    Right,
    E,
    Space,
    Shift,
    Escape,
    F1,
    Grave,
    Backspace,
    Enter,
    Count
};

/// Botões do mouse. Separado de `Key` de propósito: o estado vem de outra
/// API da SDL (um bitmask, não um array de scancodes) e o mouse também
/// carrega posição, coisa que um `bool` não representa.
enum class MouseButton : int {
    Left = 0,
    Right,
    Middle,
    Count
};

/// Estado do teclado e do mouse com consulta de "segurando" e de
/// "apertou/soltou neste frame". Ler o estado da SDL a cada frame é
/// barato e evita um buffer de eventos paralelo ao da janela.
class Input {
public:
    void update();

    [[nodiscard]] bool down(Key key) const;
    [[nodiscard]] bool pressed(Key key) const;

    [[nodiscard]] bool mouseDown(MouseButton button) const;
    [[nodiscard]] bool mousePressed(MouseButton button) const;
    [[nodiscard]] bool mouseReleased(MouseButton button) const;

    /// Cursor em pixels de tela, relativo ao canto superior esquerdo da
    /// janela. Para obter coordenadas do mundo, use
    /// `Camera::screenToWorld(mousePosition())`.
    [[nodiscard]] Vec2 mousePosition() const { return m_mousePosition; }

    /// Quanto o cursor andou desde o frame anterior, em pixels de tela.
    [[nodiscard]] Vec2 mouseDelta() const { return m_mousePosition - m_mousePositionPrev; }

    /// Eixo normalizado de movimento, com diagonal já normalizada.
    [[nodiscard]] Vec2 movementAxis() const;

private:
    static constexpr std::size_t kKeyCount = static_cast<std::size_t>(Key::Count);
    static constexpr std::size_t kMouseCount = static_cast<std::size_t>(MouseButton::Count);

    std::array<bool, kKeyCount> m_current{};
    std::array<bool, kKeyCount> m_previous{};

    std::array<bool, kMouseCount> m_mouseButtons{};
    std::array<bool, kMouseCount> m_mouseButtonsPrev{};
    Vec2 m_mousePosition{};
    Vec2 m_mousePositionPrev{};
};

} // namespace ue
