#include "engine/gfx/GL.h"

#include <SDL3/SDL.h>

// As funções vivem no escopo global (ver GL.h), então a definição
// também precisa estar aqui fora de qualquer namespace.
#define UE_GL_DEFINE(type, name) type name = nullptr;
UE_GL_FUNCTIONS(UE_GL_DEFINE)
#undef UE_GL_DEFINE

namespace ue::gl {

bool load() {
    bool ok = true;

#define UE_GL_LOAD(type, name)                                              \
    ::name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));           \
    if (::name == nullptr) {                                                \
        log::error("OpenGL: nao foi possivel resolver %s", #name);          \
        ok = false;                                                         \
    }
    UE_GL_FUNCTIONS(UE_GL_LOAD)
#undef UE_GL_LOAD

    return ok;
}

const char* errorString(GLenum error) {
    switch (error) {
        case GL_NO_ERROR: return "GL_NO_ERROR";
        case GL_INVALID_ENUM: return "GL_INVALID_ENUM";
        case GL_INVALID_VALUE: return "GL_INVALID_VALUE";
        case GL_INVALID_OPERATION: return "GL_INVALID_OPERATION";
        case GL_OUT_OF_MEMORY: return "GL_OUT_OF_MEMORY";
        case GL_INVALID_FRAMEBUFFER_OPERATION: return "GL_INVALID_FRAMEBUFFER_OPERATION";
        default: return "desconhecido";
    }
}

} // namespace ue::gl
