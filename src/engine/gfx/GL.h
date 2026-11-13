#pragma once

// Camada única de acesso ao OpenGL.
//
// Escolha de projeto: em vez de glad (que exige codegen) ou GLEW (que exige
// um pacote e uma DLL extra), as funções acima de GL 1.1 ficam nesta tabela
// X-macro e são resolvidas em runtime por SDL_GL_GetProcAddress.
//
// O resultado é que o resto do código escreve glGenVertexArrays(1, &v) como
// em qualquer tutorial, sem nenhum gerador de código no build.
// Ver docs/adr/0006-carregador-gl-proprio.md.

#include "engine/core/Log.h"

#include <SDL3/SDL_opengl.h>

// (tipo do ponteiro, nome da função)
#define UE_GL_FUNCTIONS(X)                              \
    X(PFNGLCREATESHADERPROC, glCreateShader)            \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)            \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)          \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)              \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)    \
    X(PFNGLDELETESHADERPROC, glDeleteShader)            \
    X(PFNGLATTACHSHADERPROC, glAttachShader)            \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)          \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)              \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)            \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)  \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)          \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)\
    X(PFNGLUNIFORM1IPROC, glUniform1i)                  \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                  \
    X(PFNGLUNIFORM2FPROC, glUniform2f)                  \
    X(PFNGLUNIFORM4FPROC, glUniform4f)                  \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)    \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                \
    X(PFNGLBUFFERDATAPROC, glBufferData)                \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)          \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)          \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)      \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)      \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)\
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)         \
    X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap)

// Declarados no escopo global, com o mesmo nome que o OpenGL usa.
// Não há conflito com o que o header da SDL declara, porque a SDK
// só expõe protótipos até GL 1.1 (o resto fica em glext.h sem
// GL_GLEXT_PROTOTYPES definido).
#define UE_GL_DECLARE(type, name) extern type name;
UE_GL_FUNCTIONS(UE_GL_DECLARE)
#undef UE_GL_DECLARE

namespace ue::gl {

/// Resolve todos os ponteiros da tabela acima.
/// Requer um contexto OpenGL já ativo na thread atual.
bool load();

/// Nome legível do erro atual, ou uma string genérica se for desconhecido.
const char* errorString(GLenum error);

} // namespace ue::gl

/// Verifica erros de GL e loga. Compilado fora em release (NDEBUG).
#ifdef NDEBUG
#define UE_GL_CHECK(context) ((void)0)
#else
#define UE_GL_CHECK(context)                                                                 \
    do {                                                                                     \
        GLenum err_;                                                                         \
        while ((err_ = glGetError()) != GL_NO_ERROR) {                                       \
            ue::log::error("GL erro 0x%04X em %s (%s)", err_, ue::gl::errorString(err_), context); \
        }                                                                                    \
    } while (0)
#endif
