#include "engine/platform/Input.h"

#include <SDL3/SDL.h>

namespace ue {
namespace {

SDL_Scancode toScancode(Key key) {
    switch (key) {
        case Key::W: return SDL_SCANCODE_W;
        case Key::A: return SDL_SCANCODE_A;
        case Key::S: return SDL_SCANCODE_S;
        case Key::D: return SDL_SCANCODE_D;
        case Key::Up: return SDL_SCANCODE_UP;
        case Key::Down: return SDL_SCANCODE_DOWN;
        case Key::Left: return SDL_SCANCODE_LEFT;
        case Key::Right: return SDL_SCANCODE_RIGHT;
        case Key::E: return SDL_SCANCODE_E;
        case Key::Space: return SDL_SCANCODE_SPACE;
        case Key::Shift: return SDL_SCANCODE_LSHIFT;
        case Key::Escape: return SDL_SCANCODE_ESCAPE;
        case Key::F1: return SDL_SCANCODE_F1;
        case Key::Grave: return SDL_SCANCODE_GRAVE;
        case Key::Backspace: return SDL_SCANCODE_BACKSPACE;
        case Key::Enter: return SDL_SCANCODE_RETURN;
        default: return SDL_SCANCODE_UNKNOWN;
    }
}

/// Converte o botão lógico para o bit correspondente no retorno de
/// SDL_GetMouseState. `SDL_BUTTON_LEFT` é o índice do botão (1), não a
/// máscara; quem compara bit a bit precisa de `SDL_BUTTON_LMASK`.
SDL_MouseButtonFlags toMask(MouseButton button) {
    switch (button) {
        case MouseButton::Left: return SDL_BUTTON_LMASK;
        case MouseButton::Right: return SDL_BUTTON_RMASK;
        case MouseButton::Middle: return SDL_BUTTON_MMASK;
        default: return 0;
    }
}

} // namespace

void Input::update() {
    m_previous = m_current;
    m_mouseButtonsPrev = m_mouseButtons;
    m_mousePositionPrev = m_mousePosition;

    const bool* state = SDL_GetKeyboardState(nullptr);
    if (state == nullptr) {
        m_current.fill(false);
    } else {
        for (std::size_t i = 0; i < kKeyCount; ++i) {
            const auto key = static_cast<Key>(i);
            m_current[i] = state[toScancode(key)];
        }
    }

    // O mouse não tem "estado por índice": a SDL devolve a posição e um
    // bitmask com todos os botões pressionados de uma vez.
    float x = 0.0f;
    float y = 0.0f;
    const SDL_MouseButtonFlags mask = SDL_GetMouseState(&x, &y);

    m_mousePosition = {x, y};
    for (std::size_t i = 0; i < kMouseCount; ++i) {
        const auto button = static_cast<MouseButton>(i);
        m_mouseButtons[i] = (mask & toMask(button)) != 0;
    }
}

bool Input::down(Key key) const {
    const auto index = static_cast<std::size_t>(key);
    return index < kKeyCount && m_current[index];
}

bool Input::pressed(Key key) const {
    const auto index = static_cast<std::size_t>(key);
    return index < kKeyCount && m_current[index] && !m_previous[index];
}

bool Input::mouseDown(MouseButton button) const {
    const auto index = static_cast<std::size_t>(button);
    return index < kMouseCount && m_mouseButtons[index];
}

bool Input::mousePressed(MouseButton button) const {
    const auto index = static_cast<std::size_t>(button);
    return index < kMouseCount && m_mouseButtons[index] && !m_mouseButtonsPrev[index];
}

bool Input::mouseReleased(MouseButton button) const {
    const auto index = static_cast<std::size_t>(button);
    return index < kMouseCount && !m_mouseButtons[index] && m_mouseButtonsPrev[index];
}

Vec2 Input::movementAxis() const {
    float x = 0.0f;
    float y = 0.0f;

    if (down(Key::A) || down(Key::Left)) {
        x -= 1.0f;
    }
    if (down(Key::D) || down(Key::Right)) {
        x += 1.0f;
    }
    if (down(Key::W) || down(Key::Up)) {
        y -= 1.0f;
    }
    if (down(Key::S) || down(Key::Down)) {
        y += 1.0f;
    }

    Vec2 axis{x, y};
    if (axis.lengthSquared() > 1.0f) {
        axis = axis.normalized();
    }
    return axis;
}

} // namespace ue
