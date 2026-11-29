#!/usr/bin/env python3
"""
Gera a prova do Passo A: um segundo atlas (`props.png`) e um mapa que usa
dois atlas ao mesmo tempo.

`props.png` é um recorte 8x1 do tileset atual (árvore, arbusto, pedra,
cerca, parede, telhado, porta, janela), então a demonstração não depende
de arte nova. O mapa `atlas_demo.map` usa `tileset tileset` no chão e
`layer props tileset props` nos objetos — dois atlas, dois draw calls.

Uso:  python tools/gen_demo_atlas.py
Saída: assets/tiles/props.png, assets/maps/atlas_demo.map
"""

from __future__ import annotations

import os
import sys
from random import Random

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import gen_assets as ga

ROOT = ga.ROOT
TILE = ga.TILE

# Ordem das células no atlas novo. Casa com props.rules.
PROPS = ["tree", "bush", "rock", "fence", "wall", "roof", "door", "window"]

# Ids no atlas de chão (tileset.png).
GRASS, GRASS_ALT, FLOWERS, DIRT, DIRT_ALT = 0, 1, 2, 3, 4

# Ids no atlas de objetos (props.png).
TREE, BUSH, ROCK, FENCE, WALL, ROOF, DOOR, WINDOW = range(8)


def build_props_atlas(source: ga.Canvas) -> ga.Canvas:
    """Recorta as células 8..15 do tileset em um atlas 8x1."""
    out = ga.Canvas(len(PROPS) * TILE, TILE)
    for index in range(len(PROPS)):
        source_id = 8 + index
        ox = (source_id % ga.ATLAS_COLS) * TILE
        oy = (source_id // ga.ATLAS_COLS) * TILE
        for y in range(TILE):
            for x in range(TILE):
                out.put(index * TILE + x, y, source.sample(ox + x, oy + y))
    return out


def build_map() -> str:
    width, height = 18, 12
    rng = Random(21)

    ground = [[GRASS for _ in range(width)] for _ in range(height)]
    props = [[-1 for _ in range(width)] for _ in range(height)]

    # Variação de chão: o mesmo terreno com dois desenhos evita o efeito
    # de papel de parede.
    for y in range(height):
        for x in range(width):
            roll = rng.random()
            if roll < 0.12:
                ground[y][x] = GRASS_ALT
            elif roll < 0.14:
                ground[y][x] = FLOWERS

    # Caminho de terra da porta até a borda de baixo.
    for x in range(1, width - 1):
        ground[6][x] = DIRT if rng.random() > 0.3 else DIRT_ALT
    for y in range(4, 7):
        ground[y][8] = DIRT

    # Casa: uma linha de telhado, uma de parede, porta e duas janelas.
    for x in range(6, 12):
        props[2][x] = ROOF
        props[3][x] = WALL
    props[3][7] = WINDOW
    props[3][8] = DOOR
    props[3][10] = WINDOW

    # Cerca ao lado da casa.
    for x in range(2, 6):
        props[8][x] = FENCE

    occupied = {(x, y) for y in range(2, 4) for x in range(6, 12)}
    occupied |= {(x, 8) for x in range(2, 6)}
    occupied |= {(x, 6) for x in range(width)}
    occupied |= {(8, y) for y in range(3, 7)}

    # Árvores e pedras espalhadas, sem cobrir caminho nem casa.
    for _ in range(40):
        x, y = rng.randrange(width), rng.randrange(height)
        if (x, y) in occupied or props[y][x] != -1:
            continue
        border = x in (0, width - 1) or y in (0, height - 1)
        roll = rng.random()
        if border:
            props[y][x] = TREE
        elif roll < 0.45:
            props[y][x] = TREE
        elif roll < 0.7:
            props[y][x] = BUSH
        else:
            props[y][x] = ROCK

    def emit(name: str, grid, tileset: str = "") -> str:
        header = f"layer {name}" + (f" tileset {tileset}" if tileset else "")
        rows = [" ".join(str(value) for value in row) for row in grid]
        return "\n".join([header, *rows])

    header = (f"version 1\nsize {width} {height}\ntilesize {TILE}\n"
              f"tileset tileset\nlayers 2")
    return "\n".join([header, emit("ground", ground), emit("props", props, "props"), ""])


def main() -> None:
    source = ga.build_tileset()
    props = build_props_atlas(source)
    ga.write_png(os.path.join(ROOT, "assets", "tiles", "props.png"), props.w, props.h, props.px)

    map_path = os.path.join(ROOT, "assets", "maps", "atlas_demo.map")
    os.makedirs(os.path.dirname(map_path), exist_ok=True)
    with open(map_path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(build_map())

    print("atlas e mapa de demonstracao gerados")


if __name__ == "__main__":
    main()
