# 0007 — Relógio contínuo com mostrador quantizado

## Contexto

O jogo precisa de um ciclo de dia estilo Stardew Valley: o dia começa às
06:00, o mostrador anda de 10 em 10 minutos, cada tick custa 7 segundos
reais, e o dia termina às 02:00. Duas necessidades puxam em direções
diferentes:

- o mostrador e o HUD querem valores discretos, para não piscar a cada
  frame;
- a iluminação quer um valor contínuo, para o pôr do sol não andar aos
  saltos.

Além disso, o relógio não pode depender do framerate nem do renderizador.

## Decisão

`GameTime`, em `engine/core`, guarda **minutos de jogo contínuos** em
`double`. Todo o resto é derivado:

- `rawMinutes()` — acumulador contínuo desde a hora inicial;
- `displayMinutes()` — quantizado em `minutesPerTick` (10 min);
- `hour()` / `minute()` — leitura do mostrador, com módulo 24;
- `minutesOfDay()` — minutos desde a meia-noite em `[0, 1440)`;
- `dayProgress()` — progresso civil em `[0, 1)`, para iluminação.

A taxa é `minutesPerTick / secondsPerTick` (10/7 min por segundo real).
`advance(dt)` recebe segundos reais e é chamado **uma vez por passo fixo**
da simulação, em `World::update`, antes dos objetos.

Ao atingir `endMinutes` (02:00), o relógio apenas marca `dayEnded()`. Ele
não reinicia sozinho: `beginNextDay()` é uma decisão do jogo, que pode
salvar, resumir o dia ou tocar uma transição antes de voltar às 06:00.

Constantes de calendário e paleta ficam em `game/`:

- `Village::build` configura o relógio (06:00–02:00, 10 min / 7 s);
- `game::ambientAt()` converte hora em cor de luz ambiente;
- o `Renderer` recebe a cor pronta no uniform `uAmbient`.

## Motivo

- **Uma fonte da verdade.** Dois contadores (um inteiro para o HUD, um
  float para a luz) divergem com o tempo. Derivar os dois do mesmo
  `double` elimina a dessincronização.
- **Sem saltos visuais.** Se `currentMinutes` fosse um `int` incrementado
  de 10 em 10, a luz mudaria em degraus a cada 7 s. O mostrador pode ser
  discreto; a luz não precisa ser.
- **Determinístico.** O avanço no passo fixo faz o relógio e a simulação
  compartilharem a mesma linha do tempo. Pausar a simulação pausa o
  relógio sem código extra.
- **Fim de dia é evento, não clamp.** Travar em 02:00 sem sinalizar
  esconde a transição dentro do relógio e impede save, resumo ou corte
  de cena.

## Consequências

- `GameTime` é agnóstico de gênero: não sabe o que é Stardew, só recebe
  `Config`. A política vive em `game/`.
- O relógio pode ser testado sem janela nem OpenGL. O `--selftest` cobre
  7 s → 10 min, quantização, fim às 02:00 e novo dia às 06:00.
- Quem precisar de outro calendário (estações, dias por estação) estende
  `GameTime` ou adiciona um tipo acima dele; o relógio base não muda.
- `--hour <h>` ajusta a hora direto para debug, sem simular o dia.
