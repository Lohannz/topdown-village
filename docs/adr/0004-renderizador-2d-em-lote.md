# 0004 — Renderizador 2D em lote

## Contexto

Um mapa de 80x60 com duas camadas tem até 9600 tiles. Desenhar cada
tile com um draw call derrubaria o framerate e complicaria o driver.

## Decisão

Um único `Mesh` dinâmico pré-indexado para N quads. Cada sprite vira 4
vértices (posição 2f, UV 2f, cor RGBA 8-bit = 20 bytes) e 6 índices
estáticos. O lote é enviado à GPU quando:

- o material muda (shader + textura), ou
- o lote enche.

## Motivo

- Um atlas por categoria (tiles, personagens) significa que quase todo
  o frame sai em 1–3 draw calls.
- Corpor no vértice permite tingir sprite sem trocar material, o que
  é a base de efeitos como sombra, dano e ciclo de dia.
- Índices estáticos economizam 33% de banda em relação a
  `GL_TRIANGLES` com 6 vértices por quad.
- O custo é só de RAM: 20 bytes por vértice, 80 bytes por sprite.

## Consequências

- Sem ordenação por profundidade por sprite individual: o y-sort é
  feito na ordem de emissão, antes de encher o lote.
- Transparência depende da ordem de desenho, não de teste de
  profundidade. É o comportamento correto para 2D.
- Um sprite que precise de outro shader força um flush. Por isso o
  material é explícito e comparado por ponteiro.
