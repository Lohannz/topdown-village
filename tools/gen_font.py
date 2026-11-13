#!/usr/bin/env python3
"""Gera o atlas da fonte usada pelo console de debug.

O PNG resultante é versionado em assets/fonts/debug.png, então o jogo
não depende de Pillow nem da fonte do sistema em tempo de execução.
Este script só é necessário se você quiser regenerar o atlas.

Uso:  python tools/gen_font.py
Saída: assets/fonts/debug.png
"""

from __future__ import annotations

import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "fonts", "debug.png")

CELL_W = 8
CELL_H = 12
COLS = 16
ROWS = 6
FIRST = 32
LAST = 127
FONT_SIZE = 10

CANDIDATES = [
    r"C:\Windows\Fonts\lucon.ttf",
    r"C:\Windows\Fonts\consola.ttf",
    r"C:\Windows\Fonts\cour.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
]


def find_font() -> str:
    for path in CANDIDATES:
        if os.path.exists(path):
            return path
    sys.exit("nenhuma fonte monoespacada encontrada; edite CANDIDATES")


def main() -> None:
    font_path = find_font()
    font = ImageFont.truetype(font_path, FONT_SIZE)

    atlas = Image.new("RGBA", (COLS * CELL_W, ROWS * CELL_H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(atlas)

    ascent, descent = font.getmetrics()
    baseline = max(ascent, (CELL_H + ascent - descent) // 2)

    for code in range(FIRST, LAST + 1):
        index = code - FIRST
        cx = (index % COLS) * CELL_W
        cy = (index // COLS) * CELL_H

        char = chr(code)
        bbox = draw.textbbox((0, 0), char, font=font, anchor="ls")
        width = bbox[2] - bbox[0]
        x = cx + (CELL_W - width) // 2 - bbox[0]
        y = cy + baseline
        draw.text((x, y), char, font=font, fill=(255, 255, 255, 255), anchor="ls")

    # Bilevel: o console é pixel art, então nada de bordas acinzentadas.
    pixels = atlas.load()
    for y in range(atlas.height):
        for x in range(atlas.width):
            alpha = pixels[x, y][3]
            pixels[x, y] = (255, 255, 255, 255) if alpha >= 128 else (0, 0, 0, 0)

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    atlas.save(OUT)
    print(f"fonte gerada: {OUT}")
    print(f"fonte: {font_path} {FONT_SIZE}px")
    print(f"atlas: {atlas.width}x{atlas.height}, celula {CELL_W}x{CELL_H}")


if __name__ == "__main__":
    main()
