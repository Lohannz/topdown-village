#!/usr/bin/env python3
"""
Gera a prova de sprites maiores que um tile.

Quatro PNGs independentes (não são células de atlas):
  assets/props/house.png  48x32   casa de 3x2 tiles
  assets/props/tree.png   16x32   árvore de 1x2 tiles
  assets/props/bush.png   16x12   arbusto deitado
  assets/props/rock.png   14x10   pedra deitada

E o mapa `assets/maps/props_demo.map`, que declara cada um com
`prop <nome> <tileX> <tileY>`. A posição é o tile dos pés: o desenho
cresce para cima a partir da base, como o personagem.

Uso:  python tools/gen_props_demo.py
"""

from __future__ import annotations

import os
import sys
from random import Random

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import gen_assets as ga

ROOT = ga.ROOT

# ---------------------------------------------------------------- arte


def build_house() -> ga.Canvas:
    """48x32: telhado de duas águas, parede, porta e duas janelas."""
    w, h = 48, 32
    c = ga.Canvas(w, h)

    # Parede (deixa 2 px de beira para o contorno).
    c.rect(2, 15, 44, 17, ga.WALL)
    for y in range(15, 32, 4):
        c.hline(2, y, 44, ga.WALL_D)
    # Rodapé de pedra.
    c.rect(2, 30, 44, 2, ga.STONE_D)

    # Telhado: trapézio que alarga conforme desce.
    for y in range(0, 15):
        half = 8 + y
        c.rect(24 - half, y, half * 2, 1, ga.ROOF if y % 3 else ga.ROOF_D)
    c.hline(2, 14, 44, ga.ROOF_D)
    c.hline(4, 1, 40, (176, 96, 82, 255))

    # Porta.
    c.rect(19, 18, 10, 14, ga.WOOD_D)
    c.rect(20, 19, 8, 13, ga.DOOR)
    c.rect(20, 19, 8, 1, ga.WOOD)
    c.put(26, 25, (226, 200, 120, 255))
    c.put(26, 26, (200, 174, 96, 255))

    # Janelas.
    for wx in (7, 33):
        c.rect(wx, 18, 8, 7, ga.WOOD_D)
        c.rect(wx + 1, 19, 6, 5, ga.GLASS)
        c.hline(wx + 1, 21, 6, (70, 104, 128, 255))
        c.put(wx + 2, 20, (150, 190, 210, 255))

    c.outline(ga.OUTLINE)
    return c


def build_tree() -> ga.Canvas:
    """16x32: tronco de 12 px e copa oval, bem maior que a grama."""
    w, h = 16, 32
    c = ga.Canvas(w, h)

    # Tronco com raízes.
    c.rect(6, 20, 4, 12, ga.TRUNK)
    c.rect(6, 20, 1, 12, ga.TRUNK_D)
    c.rect(4, 30, 8, 2, ga.TRUNK_D)
    c.put(5, 30, ga.TRUNK)
    c.put(10, 30, ga.TRUNK)

    # Copa: elipse com dois tons.
    for y in range(0, 23):
        for x in range(w):
            dx = (x - 7.5) / 7.5
            dy = (y - 11.0) / 11.0
            if dx * dx + dy * dy < 1.0:
                c.put(x, y, ga.LEAF if (x + y) % 3 else ga.LEAF_D)

    # Luz do lado esquerdo de cima.
    for x, y in ((5, 6), (6, 5), (5, 7), (7, 4), (4, 8), (6, 8)):
        c.put(x, y, ga.LEAF_L)

    c.outline(ga.OUTLINE)
    return c


def build_bush() -> ga.Canvas:
    """16x12 deitado: silhueta irregular, não um quadrado de grama."""
    w, h = 16, 12
    c = ga.Canvas(w, h)

    for y in range(h):
        for x in range(w):
            dx = (x - 7.5) / 7.0
            dy = (y - 6.5) / 5.0
            if dx * dx + dy * dy < 1.0:
                c.put(x, y, ga.LEAF if (x + y) % 4 else ga.LEAF_D)

    for x, y in ((4, 4), (5, 3), (5, 4), (9, 5)):
        c.put(x, y, ga.LEAF_L)

    c.outline(ga.OUTLINE)
    return c


def build_rock() -> ga.Canvas:
    """14x10 deitado: pedra com uma face iluminada."""
    w, h = 14, 10
    c = ga.Canvas(w, h)

    for y in range(h):
        for x in range(w):
            dx = (x - 6.5) / 6.0
            dy = (y - 5.0) / 4.0
            if dx * dx + dy * dy < 1.0:
                c.put(x, y, ga.STONE if (x + y) % 5 else ga.STONE_D)

    c.hline(4, 3, 5, (172, 172, 180, 255))
    c.outline(ga.OUTLINE)
    return c


# ---------------------------------------------------------------- mapa


def build_map() -> str:
    """24x16. Casa em 3x2 tiles, árvores de 1x2, arbusto e pedra."""
    width, height = 24, 16
    rng = Random(11)

    grass, grass_alt, flowers, dirt, dirt_alt = range(5)

    ground = [[grass for _ in range(width)] for _ in range(height)]
    for y in range(height):
        for x in range(width):
            roll = rng.random()
            if roll < 0.16:
                ground[y][x] = grass_alt
            elif roll < 0.20:
                ground[y][x] = flowers

    # Caminho da porta até a borda de baixo.
    for y in range(6, height):
        for x in range(7, 10):
            ground[y][x] = dirt if rng.random() > 0.25 else dirt_alt

    def emit(name: str, grid) -> str:
        rows = [" ".join(str(value) for value in row) for row in grid]
        return "\n".join([f"layer {name}", *rows])

    header = (f"version 1\nsize {width} {height}\ntilesize {ga.TILE}\n"
              f"tileset tileset\nlayers 1")

    # A posição é o tile dos PÉS: a casa em 8,5 cresce 3 tiles para a
    # esquerda/direita e 2 para cima a partir da base.
    props = [
        "prop house 8 5",
        "prop tree 3 6",
        "prop tree 20 4",
        "prop tree 14 8",
        "prop tree 6 10",   # prova de oclusão: o jogador atrás dela
        "prop bush 11 9",
        "prop rock 17 12",
    ]

    return "\n".join([header, emit("ground", ground), *props, ""])


def main() -> None:
    art = {
        "house": build_house(),
        "tree": build_tree(),
        "bush": build_bush(),
        "rock": build_rock(),
    }
    for name, canvas in art.items():
        path = os.path.join(ROOT, "assets", "props", f"{name}.png")
        ga.write_png(path, canvas.w, canvas.h, canvas.px)

    map_path = os.path.join(ROOT, "assets", "maps", "props_demo.map")
    os.makedirs(os.path.dirname(map_path), exist_ok=True)
    with open(map_path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(build_map())

    print("props e mapa de demonstracao gerados")


if __name__ == "__main__":
    main()
