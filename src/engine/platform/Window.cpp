#include "engine/platform/Window.h"

#include "engine/core/Log.h"
#include "engine/gfx/GL.h"

#include <SDL3/SDL.h>

namespace ue {

Window::~Window() { destroy(); }

bool Window::create(const std::string& title, int width, int height, bool vsync) {
    m_width = width;
    m_height = height;

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        log::error("janela: SDL_Init falhou: %s", SDL_GetError());
        return false;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);

    m_window = SDL_CreateWindow(title.c_str(), width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (m_window == nullptr) {
        log::error("janela: SDL_CreateWindow falhou: %s", SDL_GetError());
        return false;
    }

    m_context = SDL_GL_CreateContext(m_window);
    if (m_context == nullptr) {
        log::error("janela: contexto OpenGL falhou: %s", SDL_GetError());
        return false;
    }

    if (!SDL_GL_MakeCurrent(m_window, m_context)) {
        log::error("janela: SDL_GL_MakeCurrent falhou: %s", SDL_GetError());
        return false;
    }

    SDL_GL_SetSwapInterval(vsync ? 1 : 0);
    SDL_StopTextInput(m_window);

    if (!gl::load()) {
        log::error("janela: nao foi possivel carregar as funcoes de OpenGL 3.3");
        return false;
    }

    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    log::info("OpenGL %s (%s)", version ? version : "?", renderer ? renderer : "?");

    glViewport(0, 0, width, height);
    return true;
}

void Window::destroy() {
    if (m_context != nullptr) {
        SDL_GL_DestroyContext(m_context);
        m_context = nullptr;
    }
    if (m_window != nullptr) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
    SDL_Quit();
}

bool Window::pumpEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_EVENT_QUIT:
                m_shouldClose = true;
                break;
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                m_shouldClose = true;
                break;
            case SDL_EVENT_WINDOW_RESIZED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                m_width = event.window.data1;
                m_height = event.window.data2;
                m_resized = true;
                glViewport(0, 0, m_width, m_height);
                break;
            case SDL_EVENT_TEXT_INPUT:
                if (event.text.text[0] != '\0') {
                    m_textInput.emplace_back(event.text.text);
                }
                break;
            default:
                break;
        }
    }
    return !m_shouldClose;
}

void Window::swapBuffers() { SDL_GL_SwapWindow(m_window); }

void Window::setTextInput(bool enabled) {
    if (m_window == nullptr) {
        return;
    }
    if (enabled) {
        SDL_StartTextInput(m_window);
    } else {
        SDL_StopTextInput(m_window);
    }
}

std::vector<std::string> Window::takeTextInput() {
    std::vector<std::string> events;
    events.swap(m_textInput);
    return events;
}

void Window::setTitle(const std::string& title) {
    if (m_window != nullptr) {
        SDL_SetWindowTitle(m_window, title.c_str());
    }
}

} // namespace ue
