#!/usr/bin/env python3
"""
Gera os assets placeholder do projeto.

Tudo é desenhado por código com uma semente fixa, então o resultado é
determinístico e o projeto não depende de arte de terceiros.

Uso:  python tools/gen_assets.py
Saída: assets/tiles/tileset.png, assets/sprites/*.png, assets/maps/village.map
"""

from __future__ import annotations

import os
import struct
import zlib
from random import Random

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TILE = 16
ATLAS_COLS = 8
ATLAS_ROWS = 8

# ---------------------------------------------------------------- PNG writer


def write_png(path: str, w: int, h: int, px: bytearray) -> None:
    """Escreve RGBA8 sem filtro. px tem w*h*4 bytes."""

    def chunk(tag: bytes, data: bytes) -> bytes:
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw += px[y * w * 4 : (y + 1) * w * 4]

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    blob = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + chunk(b"IEND", b"")
    )
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as fh:
        fh.write(blob)


class Canvas:
    def __init__(self, w: int, h: int) -> None:
        self.w = w
        self.h = h
        self.px = bytearray(w * h * 4)

    def put(self, x: int, y: int, color: tuple[int, int, int, int]) -> None:
        if 0 <= x < self.w and 0 <= y < self.h:
            i = (y * self.w + x) * 4
            self.px[i : i + 4] = bytes(color)

    def rect(self, x: int, y: int, w: int, h: int, color) -> None:
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.put(xx, yy, color)

    def hline(self, x: int, y: int, w: int, color) -> None:
        self.rect(x, y, w, 1, color)

    def sample(self, x: int, y: int):
        if 0 <= x < self.w and 0 <= y < self.h:
            i = (y * self.w + x) * 4
            return tuple(self.px[i : i + 4])
        return (0, 0, 0, 0)

    def outline(self, color=(24, 20, 30, 255)) -> None:
        """Adiciona contorno de 1px ao redor de qualquer pixel opaco."""
        src = bytes(self.px)
        for y in range(self.h):
            for x in range(self.w):
                if src[(y * self.w + x) * 4 + 3] != 0:
                    continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < self.w and 0 <= ny < self.h:
                        if src[(ny * self.w + nx) * 4 + 3] > 0:
                            self.put(x, y, color)
                            break


# ---------------------------------------------------------------- paleta

GRASS_A = (86, 138, 74, 255)
GRASS_B = (81, 131, 70, 255)
GRASS_C = (96, 148, 82, 255)
DIRT_A = (150, 118, 84, 255)
DIRT_B = (134, 104, 74, 255)
SAND = (214, 190, 138, 255)
WATER_A = (46, 94, 140, 255)
WATER_B = (58, 116, 168, 255)
WATER_C = (78, 140, 190, 255)
TRUNK = (98, 68, 44, 255)
TRUNK_D = (72, 48, 30, 255)
LEAF = (54, 104, 56, 255)
LEAF_D = (40, 82, 46, 255)
LEAF_L = (74, 128, 68, 255)
STONE = (138, 138, 146, 255)
STONE_D = (108, 108, 116, 255)
WOOD = (150, 106, 66, 255)
WOOD_D = (116, 80, 48, 255)
WALL = (206, 176, 136, 255)
WALL_D = (178, 148, 112, 255)
ROOF = (150, 74, 62, 255)
ROOF_D = (118, 56, 48, 255)
DOOR = (122, 82, 52, 255)
GLASS = (94, 132, 158, 255)
OUTLINE = (28, 24, 32, 255)


def base_grass(c: Canvas, ox: int, oy: int, rng: Random, shade=0) -> None:
    for y in range(TILE):
        for x in range(TILE):
            c.put(ox + x, oy + y, GRASS_A if shade == 0 else GRASS_B)
    for _ in range(26):
        x, y = rng.randrange(TILE), rng.randrange(TILE)
        c.put(ox + x, oy + y, GRASS_C if rng.random() < 0.5 else GRASS_B)


def build_tileset() -> Canvas:
    rng = Random(1337)
    c = Canvas(ATLAS_COLS * TILE, ATLAS_ROWS * TILE)

    def cell(idx: int):
        return (idx % ATLAS_COLS) * TILE, (idx // ATLAS_COLS) * TILE

    # 0,1 grama
    base_grass(c, *cell(0), rng, 0)
    base_grass(c, *cell(1), rng, 1)

    # 2 grama com flores
    ox, oy = cell(2)
    base_grass(c, ox, oy, rng, 0)
    for _ in range(3):
        x, y = ox + rng.randrange(1, TILE - 1), oy + rng.randrange(1, TILE - 1)
        c.put(x, y, (232, 226, 120, 255))
        c.put(x + 1, y, (200, 120, 160, 255))

    # 3,4 terra batida
    for idx in (3, 4):
        ox, oy = cell(idx)
        for y in range(TILE):
            for x in range(TILE):
                c.put(ox + x, oy + y, DIRT_A)
        for _ in range(38):
            x, y = rng.randrange(TILE), rng.randrange(TILE)
            c.put(ox + x, oy + y, DIRT_B)
        for _ in range(3):
            x, y = rng.randrange(1, TILE - 1), rng.randrange(1, TILE - 1)
            c.put(ox + x, oy + y, (128, 100, 72, 255))
            c.put(ox + x + 1, oy + y, (140, 110, 80, 255))

    # 5,6 água
    for idx in (5, 6):
        ox, oy = cell(idx)
        for y in range(TILE):
            for x in range(TILE):
                c.put(ox + x, oy + y, WATER_A)
        for y in range(2, TILE, 5):
            for x in range(TILE):
                if (x + y + idx) % 6 < 3:
                    c.put(ox + x, oy + y, WATER_B)
        c.hline(ox + 3, oy + 6, 5, WATER_C)
        c.hline(ox + 9, oy + 12, 4, WATER_C)

    # 7 areia
    ox, oy = cell(7)
    for y in range(TILE):
        for x in range(TILE):
            c.put(ox + x, oy + y, SAND)
    for _ in range(14):
        c.put(ox + rng.randrange(TILE), oy + rng.randrange(TILE), (198, 174, 124, 255))

    # 8 árvore
    ox, oy = cell(8)
    c.rect(ox + 7, oy + 9, 2, 6, TRUNK)
    c.rect(ox + 7, oy + 9, 1, 6, TRUNK_D)
    for y in range(-6, 5):
        for x in range(-7, 8):
            if x * x + y * y * 1.4 < 46:
                c.put(ox + 7 + x, oy + 5 + y, LEAF if (x + y) % 3 else LEAF_D)
    c.put(ox + 5, oy + 3, LEAF_L)
    c.put(ox + 6, oy + 3, LEAF_L)
    c.put(ox + 5, oy + 4, LEAF_L)

    # 9 arbusto
    ox, oy = cell(9)
    for y in range(6, 14):
        for x in range(3, 13):
            if ((x - 8) ** 2) / 20 + ((y - 10) ** 2) / 9 < 1:
                c.put(ox + x, oy + y, LEAF if (x + y) % 4 else LEAF_D)

    # 10 pedra
    ox, oy = cell(10)
    for y in range(7, 14):
        for x in range(4, 13):
            if ((x - 8) ** 2) / 16 + ((y - 10) ** 2) / 8 < 1:
                c.put(ox + x, oy + y, STONE)
    c.hline(ox + 6, oy + 9, 4, STONE_D)

    # 11 cerca horizontal
    ox, oy = cell(11)
    c.hline(ox, oy + 7, TILE, WOOD)
    c.hline(ox, oy + 8, TILE, WOOD_D)
    c.rect(ox + 2, oy + 5, 2, 8, WOOD)
    c.rect(ox + 11, oy + 5, 2, 8, WOOD)

    # 12 parede de casa
    ox, oy = cell(12)
    for y in range(TILE):
        for x in range(TILE):
            c.put(ox + x, oy + y, WALL if (y % 4) else WALL_D)
    for x in range(0, TILE, 4):
        for y in range(0, TILE, 4):
            c.put(ox + x, oy + y, WALL_D)

    # 13 telhado
    ox, oy = cell(13)
    for y in range(TILE):
        for x in range(TILE):
            c.put(ox + x, oy + y, ROOF if (x + y // 2) % 4 else ROOF_D)

    # 14 porta
    ox, oy = cell(14)
    c.rect(ox + 3, oy + 2, 10, 14, WOOD)
    c.rect(ox + 3, oy + 2, 10, 1, WOOD_D)
    c.rect(ox + 11, oy + 6, 1, 8, WOOD_D)
    c.put(ox + 5, oy + 9, (226, 200, 120, 255))
    c.put(ox + 5, oy + 10, (226, 200, 120, 255))

    # 15 janela
    ox, oy = cell(15)
    c.rect(ox + 3, oy + 3, 10, 10, GLASS)
    c.rect(ox + 3, oy + 3, 10, 1, WOOD_D)
    c.rect(ox + 3, oy + 12, 10, 1, WOOD_D)
    c.rect(ox + 3, oy + 3, 1, 10, WOOD_D)
    c.rect(ox + 12, oy + 3, 1, 10, WOOD_D)
    c.rect(ox + 7, oy + 4, 1, 8, WOOD_D)
    c.rect(ox + 4, oy + 7, 8, 1, WOOD_D)

    return c


# ---------------------------------------------------------------- personagens

SKIN = (232, 190, 158, 255)
SKIN_D = (200, 156, 124, 255)


def draw_character(c: Canvas, ox: int, oy: int, pal, facing: str, frame: int) -> None:
    """Personagem 16x24, origem no topo-esquerdo da célula."""
    hair, hair_d, shirt, shirt_d, pants, boots = pal

    # pernas (frame 1 = esquerda à frente, frame 3 = direita à frente)
    l_off = 1 if frame == 1 else 0
    r_off = 1 if frame == 3 else 0
    c.rect(ox + 4, oy + 17 + l_off, 3, 5, pants)
    c.rect(ox + 9, oy + 17 + r_off, 3, 5, pants)
    c.rect(ox + 4, oy + 21 + l_off, 3, 1, boots)
    c.rect(ox + 9, oy + 21 + r_off, 3, 1, boots)

    # tronco
    c.rect(ox + 5, oy + 10, 6, 7, shirt)
    c.rect(ox + 5, oy + 15, 6, 2, shirt_d)

    # braços
    arm_swing = 1 if frame in (1, 3) else 0
    c.rect(ox + 3, oy + 11 + arm_swing, 2, 5, shirt)
    c.rect(ox + 11, oy + 11 + (1 - arm_swing), 2, 5, shirt)
    c.put(ox + 3, oy + 16 + arm_swing, SKIN)
    c.put(ox + 12, oy + 16 + (1 - arm_swing), SKIN)

    # cabeça
    c.rect(ox + 4, oy + 3, 8, 7, SKIN)
    c.rect(ox + 4, oy + 9, 8, 1, SKIN_D)

    # cabelo
    c.rect(ox + 4, oy + 1, 8, 3, hair)
    c.rect(ox + 4, oy + 1, 8, 1, hair_d)
    if facing == "up":
        c.rect(ox + 4, oy + 3, 8, 5, hair)
        c.rect(ox + 4, oy + 3, 8, 1, hair_d)
    elif facing == "down":
        c.rect(ox + 3, oy + 2, 1, 4, hair)
        c.rect(ox + 12, oy + 2, 1, 4, hair)
    elif facing == "left":
        c.rect(ox + 3, oy + 2, 1, 5, hair)
    else:
        c.rect(ox + 12, oy + 2, 1, 5, hair)

    # olhos
    eye = (46, 38, 50, 255)
    if facing == "down":
        c.put(ox + 6, oy + 6, eye)
        c.put(ox + 9, oy + 6, eye)
    elif facing == "left":
        c.put(ox + 5, oy + 6, eye)
    elif facing == "right":
        c.put(ox + 10, oy + 6, eye)


DIRECTIONS = ["down", "up", "left", "right"]


def build_character_sheet(pal) -> Canvas:
    c = Canvas(4 * TILE, 4 * 24)
    for row, facing in enumerate(DIRECTIONS):
        for col in range(4):
            draw_character(c, col * TILE, row * 24, pal, facing, col)
    c.outline(OUTLINE)
    return c


# ---------------------------------------------------------------- mundo


def build_map() -> str:
    W, H = 80, 60
    rng = Random(7)

    GRASS, GRASS2, FLOWERS, DIRT, DIRT2, WATER, WATER2, SAND = range(8)
    TREE, BUSH, ROCK, FENCE, WALL, ROOF, DOOR, WINDOW = range(8, 16)

    ground = [[GRASS for _ in range(W)] for _ in range(H)]
    props = [[-1 for _ in range(W)] for _ in range(H)]

    # variação de grama
    for y in range(H):
        for x in range(W):
            r = rng.random()
            if r < 0.06:
                ground[y][x] = GRASS2
            elif r < 0.08:
                ground[y][x] = FLOWERS

    def carve_path(x0, y0, x1, y1):
        for y in range(y0, y1):
            for x in range(x0, x1):
                if 0 <= x < W and 0 <= y < H:
                    ground[y][x] = DIRT if rng.random() > 0.25 else DIRT2

    # ruas
    carve_path(6, 28, 74, 32)      # horizontal
    carve_path(38, 8, 42, 52)      # vertical
    carve_path(14, 33, 68, 36)     # rua sul

    # praça
    carve_path(37, 27, 44, 34)

    # lago
    for y in range(H):
        for x in range(W):
            dx, dy = (x - 62) / 9.0, (y - 47) / 6.0
            if dx * dx + dy * dy < 1.0:
                ground[y][x] = WATER if (dx * dx + dy * dy) < 0.75 else SAND
                if ground[y][x] == WATER:
                    props[y][x] = -1

    def house(x, y, w, h):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if not (0 <= xx < W and 0 <= yy < H):
                    continue
                edge = yy in (y, y + h - 1) or xx in (x, x + w - 1)
                ground[yy][xx] = DIRT
                if yy < y + h // 2:
                    props[yy][xx] = ROOF
                else:
                    props[yy][xx] = WALL
                if edge and yy >= y + h // 2 and xx in (x, x + w - 1):
                    props[yy][xx] = WALL
        # porta e janelas
        props[y + h - 1][x + w // 2] = DOOR
        props[y + h // 2][x + 1] = WINDOW
        props[y + h // 2][x + w - 2] = WINDOW

    house(12, 18, 7, 5)
    house(56, 18, 7, 5)
    house(20, 38, 8, 5)
    house(52, 38, 7, 5)

    # cerca em volta da fazenda vazia (noroeste)
    for x in range(8, 26):
        props[14][x] = FENCE
    for y in range(14, 24):
        props[y][8] = FENCE

    # árvores: borda densa
    for y in range(H):
        for x in range(W):
            if x < 3 or y < 3 or x >= W - 3 or y >= H - 3:
                if props[y][x] == -1 and ground[y][x] in (GRASS, GRASS2, FLOWERS):
                    props[y][x] = TREE

    # árvores espalhadas
    for _ in range(220):
        x, y = rng.randrange(W), rng.randrange(H)
        if props[y][x] != -1:
            continue
        if ground[y][x] not in (GRASS, GRASS2, FLOWERS):
            continue
        # não bloquear ruas
        if 27 <= y <= 34 or 37 <= x <= 44:
            continue
        props[y][x] = TREE if rng.random() < 0.6 else rng.choice([BUSH, BUSH, ROCK])

    def emit(name, grid):
        out = [f"layer {name}"]
        for row in grid:
            out.append(" ".join(str(v) for v in row))
        return "\n".join(out)

    header = f"version 1\nsize {W} {H}\ntilesize {TILE}\nlayers 2"
    return "\n".join([header, emit("ground", ground), emit("props", props), ""])


# ---------------------------------------------------------------- main

def main() -> None:
    tiles = build_tileset()
    write_png(os.path.join(ROOT, "assets", "tiles", "tileset.png"), tiles.w, tiles.h, tiles.px)

    outfits = {
        "player": [
            (106, 70, 48, 255),
            (78, 50, 34, 255),
            (198, 84, 74, 255),
            (162, 62, 56, 255),
            (72, 84, 132, 255),
            (58, 46, 40, 255),
        ],
        "npc_marta": [
            (170, 170, 180, 255),
            (134, 134, 146, 255),
            (88, 132, 170, 255),
            (68, 106, 144, 255),
            (84, 76, 96, 255),
            (58, 46, 40, 255),
        ],
        "npc_padre": [
            (60, 54, 50, 255),
            (40, 36, 34, 255),
            (52, 60, 72, 255),
            (40, 46, 56, 255),
            (40, 40, 46, 255),
            (48, 40, 36, 255),
        ],
    }
    for name, pal in outfits.items():
        sheet = build_character_sheet(pal)
        write_png(os.path.join(ROOT, "assets", "sprites", f"{name}.png"), sheet.w, sheet.h, sheet.px)

    map_path = os.path.join(ROOT, "assets", "maps", "village.map")
    os.makedirs(os.path.dirname(map_path), exist_ok=True)
    with open(map_path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(build_map())

    print("assets gerados em", os.path.join(ROOT, "assets"))


if __name__ == "__main__":
    main()
