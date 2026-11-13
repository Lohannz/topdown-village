# 0008 — Console de debug com fonte bitmap própria

## Contexto

Ajustar variáveis de jogo exigia editar código e recompilar. O caso mais
recente foi o ritmo do relógio: três lugares configuravam o tempo e o
build falhava sem que o executável antigo fosse substituído. O jogo
precisa de uma forma de inspecionar e alterar estado em tempo de
execução, sem depender de uma UI completa nem de uma biblioteca externa.

A engine não tinha renderização de texto. Adicionar SDL_ttf ou ImGui
traria dependência nova, outro pipeline gráfico e um estilo visual
diferente do resto do projeto.

## Decisão

Um console de debug em `engine/ui`, com quatro peças:

- `BitmapFont` — atlas PNG versionado em `assets/fonts/debug.png`,
  grade fixa de 8x12 por glifo, ASCII 32..127;
- `TextRenderer` — desenha uma string como um quad por caractere, no
  mesmo shader e no mesmo lote dos sprites;
- `DebugConsole` — histórico, linha de edição, parsing e registro de
  comandos;
- `Renderer::beginUi` — troca para projeção de tela `(0,0)` no canto
  superior esquerdo e zera a luz ambiente, para a UI não ser tingida
  pelo ciclo dia/noite.

O console não conhece SDL. `Window` entrega texto já convertido
(`takeTextInput`) e `Input` expõe as teclas de edição (F1, `` ` ``,
Backspace, Enter, Escape). O jogo decide o que cada comando faz e
registra callbacks; a engine só cuida de parsing, edição e desenho.

Enquanto o console está aberto, `World::setInputCaptured(true)` impede
o jogador de andar. O resto da simulação continua rodando, então dá para
ver o efeito de `timescale`, `speed` e `hour` ao vivo.

O atlas é gerado por `tools/gen_font.py` (Pillow + fonte monoespaciada
do sistema) e versionado. O jogo não depende de Pillow em runtime.

## Motivo

- **Zero dependência nova.** O texto entra no mesmo `Renderer` do mundo,
  sem segundo pipeline.
- **Legível o suficiente.** Uma célula de 8x12, desenhada em escala 2,
  dá 80 colunas e 30 linhas em 1280x720.
- **Política no jogo.** `engine/ui` não sabe o que é "hora" ou
  "velocidade do jogador"; `Game` registra os comandos.
- **Testável sem teclado.** `DebugConsole::typeText` + `submit` permitem
  exercitar comandos no `--selftest`.
- **Sem estado escondido.** O console imprime o resultado de cada
  comando e mantém histórico, em vez de alterar variáveis em silêncio.

## Consequências

- A fonte é ASCII. Texto com acentos é ignorado; comandos e valores
  usam apenas ASCII.
- O console é uma sobreposição de depuração, não um HUD de jogo. Não há
  scroll, seleção nem histórico navegável com setas (por enquanto).
- `DebugConsole::init` precisa acontecer depois de `Renderer::init`,
  porque o material aponta para o shader e a textura do renderizador.
- Texto e fundo do console adicionam quads e draw calls ao frame; isso
  só acontece enquanto ele está aberto.
- `--console` abre o console na inicialização, útil para screenshots e
  para testar a inicialização sem depender de teclado.
