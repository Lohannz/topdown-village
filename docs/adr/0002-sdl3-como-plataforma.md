# 0002 — SDL3 como camada de plataforma

## Contexto

Precisamos de janela, contexto OpenGL, teclado, áudio e leitura de
imagem. As alternativas usuais são GLFW + bibliotecas avulsas, ou SDL3.

## Decisão

SDL3 resolve janela, input, áudio e decodificação de imagem. O
renderizador OpenGL é escrito por nós.

## Motivo

- GLFW faria só janela e input; áudio (`miniaudio`) e imagem
  (`stb_image`) viriam como dependências separadas, cada uma com seu
  jeito de ser integrada.
- SDL3 3.4 já traz carregamento de PNG nativo e gamepad, o que elimina
  duas dependências.
- O ponto que importa para controle e aprendizado — o pipeline gráfico
  — continua sendo nosso. A SDL não desenha nada aqui: usamos apenas
  `SDL_GL_CreateContext` e `SDL_GL_SwapWindow`.

## Consequências

- Uma DLL a mais para distribuir (SDL3 e SDL3_image).
- O `main` precisa de `SDL_MAIN_HANDLED` para não colidir com o
  `WinMain` que a SDL injeta.
- Se o projeto um dia quiser sair da SDL, `Window` e `Input` são as
  duas classes a substituir.
