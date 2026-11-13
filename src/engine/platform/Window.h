#pragma once

#include <string>
#include <vector>

struct SDL_Window;
struct SDL_GLContextState;

namespace ue {

/// Janela SDL3 com contexto OpenGL 3.3 core.
/// SDL cuida de janela, input, áudio e imagem; o desenho é todo nosso.
class Window {
public:
    Window() = default;
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool create(const std::string& title, int width, int height, bool vsync = true);
    void destroy();

    /// Processa a fila de eventos. Retorna false quando o app deve fechar.
    bool pumpEvents();

    /// Fecha a janela no próximo ponto seguro do loop.
    void requestClose() { m_shouldClose = true; }

    /// Liga/desliga o recebimento de texto (console).
    void setTextInput(bool enabled);

    /// Texto digitado desde a última chamada. Vem em UTF-8.
    [[nodiscard]] std::vector<std::string> takeTextInput();

    void swapBuffers();
    void setTitle(const std::string& title);

    [[nodiscard]] int width() const { return m_width; }
    [[nodiscard]] int height() const { return m_height; }
    [[nodiscard]] bool shouldClose() const { return m_shouldClose; }
    [[nodiscard]] bool wasResized() const { return m_resized; }
    void clearResizedFlag() { m_resized = false; }

    [[nodiscard]] SDL_Window* handle() const { return m_window; }

private:
    SDL_Window* m_window = nullptr;
    SDL_GLContextState* m_context = nullptr;
    int m_width = 0;
    int m_height = 0;
    bool m_shouldClose = false;
    bool m_resized = false;
    std::vector<std::string> m_textInput;
};

} // namespace ue
