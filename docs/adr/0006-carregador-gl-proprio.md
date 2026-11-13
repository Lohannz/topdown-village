# 0006 — Carregador de OpenGL próprio

## Contexto

No Windows, `opengl32.dll` expõe apenas GL 1.1. Qualquer função de
shader, VAO ou buffer precisa ser resolvida em runtime via
`wglGetProcAddress`. As soluções comuns são glad (gera código a partir
de um perfil) e GLEW (biblioteca pronta).

## Decisão

Uma tabela X-macro em `engine/gfx/GL.h` lista as funções acima de
GL 1.1 e suas assinaturas. `GL.cpp` resolve todas com
`SDL_GL_GetProcAddress` e guarda os ponteiros no escopo global, com o
mesmo nome que o OpenGL usa.

```cpp
#define UE_GL_FUNCTIONS(X) \
    X(PFNGLCREATESHADERPROC, glCreateShader) \
    ...
```

## Motivo

- Zero codegen e zero dependência: o build não precisa de Python,
  nem de um passo de geração, nem de um pacote extra.
- O resto do código fica idêntico ao de qualquer tutorial —
  `glGenVertexArrays(1, &vao)` — porque o ponteiro tem o nome real da
  função.
- A lista é explícita: dá para ver em 30 linhas exatamente qual parte
  do OpenGL a engine usa.

## Consequências

- Ao usar uma função nova, é preciso adicioná-la à tabela. Esquecer
  gera erro de link, que é um erro claro.
- `glActiveTexture` não está na tabela porque o header da SDL já a
  declara, e o renderizador 2D usa só a unidade 0. Se multitextura
  for necessária, ela entra com outro nome para não colidir.
- Não há verificação de extensões: assume-se um contexto 3.3 core
  válido, o que a SDL garante ou falha ao criar.
