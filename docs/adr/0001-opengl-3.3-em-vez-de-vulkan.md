# 0001 — OpenGL 3.3 core em vez de Vulkan

## Contexto

O projeto é 2D, top-down, com sprites em lote e mapas de tiles. O volume
por frame é de ordem de milhares de quads. A equipe é uma pessoa.

## Decisão

OpenGL 3.3 core, via contexto criado pela SDL3.

## Motivo

- O gargalo desse tipo de jogo não é a API gráfica. Um renderizador em
  lote desenha o mundo inteiro em um ou dois draw calls; a GPU fica
  ociosa.
- Vulkan exigiria sincronização explícita, render passes, swapchain e
  ~1500 linhas de infraestrutura antes do primeiro sprite. Esse custo
  não aparece no produto final.
- OpenGL permite iterar no shader e no formato de vértice sem mexer em
  pipeline state objects, o que importa muito em fase de protótipo.
- O conhecimento de GL 3.3 (VAO/VBO, shaders, atlas, blending) é
  diretamente transferível para D3D11, WebGL2 e, com mais esforço,
  para Vulkan.

## Consequências

- macOS fica fora, ou exigirá uma camada de tradução. Windows e Linux
  são o alvo.
- Se um dia a API for trocada, o ponto de troca é `Renderer`, não o
  jogo: os objetos nunca chamam OpenGL diretamente.
- Sem compute shaders e sem recursos de GPU modernos. Nada no escopo
  atual precisa disso.
