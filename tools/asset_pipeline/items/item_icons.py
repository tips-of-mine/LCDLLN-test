#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# tools/asset_pipeline/items/item_icons.py — icônes d'objets dessinées par programme.
#
# Playtest QST-16 / QST-17 (25/12/2026) : « Viande de sanglier » (6007) et « Relique du doyen »
# (3001) n'avaient pas d'icône. Dessins originaux (aucune image source), au trait d'encre sur
# parchemin comme les autres icônes de game/data/items.
#
# Lancement : python3 tools/asset_pipeline/items/item_icons.py   (dépendances : cairocffi, Pillow)
# Sortie : game/data/items/viande_sanglier, relique_doyen, poulet_cru, poulet_roti (.png), 128×128 RGB.

import math
import os
import random

import cairocffi as cairo
from PIL import Image

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OUT = os.path.join(REPO, "game", "data", "items")
SIZE = 128
INK = (0.13, 0.08, 0.05)


def parchment(ctx, seed):
    """Fond : parchemin clair au centre, assombri aux bords, quelques fibres."""
    g = cairo.RadialGradient(64, 60, 14, 64, 64, 92)
    g.add_color_stop_rgb(0.0, 0.93, 0.85, 0.70)
    g.add_color_stop_rgb(0.6, 0.83, 0.71, 0.53)
    g.add_color_stop_rgb(1.0, 0.55, 0.42, 0.28)
    ctx.set_source(g)
    ctx.paint()
    rng = random.Random(seed)
    for _ in range(160):
        x, y, a = rng.uniform(0, SIZE), rng.uniform(0, SIZE), rng.uniform(0, math.pi)
        ln = rng.uniform(1, 5)
        ctx.set_source_rgba(0.40, 0.28, 0.16, rng.uniform(0.04, 0.14))
        ctx.set_line_width(rng.uniform(0.4, 1.0))
        ctx.move_to(x, y)
        ctx.line_to(x + math.cos(a) * ln, y + math.sin(a) * ln)
        ctx.stroke()


def shadow(ctx, cx, cy, rx, ry):
    ctx.save()
    ctx.translate(cx, cy)
    ctx.scale(rx, ry)
    g = cairo.RadialGradient(0, 0, 0, 0, 0, 1)
    g.add_color_stop_rgba(0, 0.15, 0.08, 0.04, 0.55)
    g.add_color_stop_rgba(1, 0.15, 0.08, 0.04, 0.0)
    ctx.set_source(g)
    ctx.arc(0, 0, 1, 0, 2 * math.pi)
    ctx.fill()
    ctx.restore()


def fill_ink(ctx, source, width=3.0):
    ctx.set_source(source)
    ctx.fill_preserve()
    ctx.set_source_rgb(*INK)
    ctx.set_line_width(width)
    ctx.set_line_join(cairo.LINE_JOIN_ROUND)
    ctx.stroke()


def linear(x0, y0, x1, y1, *stops):
    g = cairo.LinearGradient(x0, y0, x1, y1)
    for t, r, gr, b in stops:
        g.add_color_stop_rgb(t, r, gr, b)
    return g


def meat(ctx):
    """Cuissot de sanglier : os, viande brune, tranche rouge bordée de gras."""
    shadow(ctx, 66, 108, 48, 9)
    ctx.save()
    ctx.translate(64, 64)
    ctx.rotate(-0.62)
    # Os : manche et tête à deux bosses.
    ctx.new_path()
    ctx.move_to(24, -6)
    ctx.line_to(44, -5)
    ctx.arc(50, -8, 6.5, math.pi * 0.85, math.pi * 2.25)
    ctx.arc(50, 5, 6.5, -math.pi * 0.25, math.pi * 1.1)
    ctx.line_to(24, 6)
    ctx.close_path()
    fill_ink(ctx, linear(30, -12, 34, 12, (0, 0.97, 0.92, 0.80), (1, 0.74, 0.64, 0.48)))
    # Viande.
    ctx.move_to(32, -8)
    ctx.curve_to(18, -16, 6, -34, -18, -32)
    ctx.curve_to(-48, -29, -54, -4, -46, 14)
    ctx.curve_to(-37, 34, -10, 35, 6, 24)
    ctx.curve_to(18, 16, 24, 11, 32, 8)
    ctx.close_path()
    fill_ink(ctx, linear(-10, -34, 0, 34, (0, 0.72, 0.36, 0.20), (0.55, 0.52, 0.21, 0.12), (1, 0.29, 0.10, 0.06)), 3.4)
    # Tranche : gras puis chair, os au centre.
    for rx, ry, src in ((19, 25, linear(0, -25, 0, 25, (0, 0.97, 0.88, 0.74), (1, 0.84, 0.68, 0.52))),
                        (14, 19.5, linear(0, -20, 0, 20, (0, 0.82, 0.24, 0.20), (1, 0.55, 0.10, 0.10)))):
        ctx.save()
        ctx.translate(-32, 0)
        ctx.rotate(0.18)
        ctx.scale(rx, ry)
        ctx.new_path()
        ctx.arc(0, 0, 1, 0, 2 * math.pi)
        ctx.restore()
        fill_ink(ctx, src, 2.0)
    ctx.arc(-32, 0, 5, 0, 2 * math.pi)
    fill_ink(ctx, linear(-32, -5, -32, 5, (0, 0.98, 0.94, 0.84), (1, 0.80, 0.70, 0.54)), 1.8)
    # Persillé et reflets.
    ctx.set_line_cap(cairo.LINE_CAP_ROUND)
    ctx.set_source_rgba(0.97, 0.80, 0.70, 0.75)
    ctx.set_line_width(1.3)
    for a0, a1, r in ((3.6, 4.4, 11), (0.2, 0.9, 10), (1.9, 2.6, 12)):
        ctx.new_path()
        ctx.arc(-32, 0, r, a0, a1)
        ctx.stroke()
    ctx.set_source_rgba(1.0, 0.76, 0.52, 0.6)
    ctx.set_line_width(3.2)
    ctx.move_to(-12, -26)
    ctx.curve_to(2, -24, 10, -14, 18, -9)
    ctx.stroke()
    # Hachures d'ombre à l'encre.
    ctx.set_source_rgba(*INK, 0.55)
    ctx.set_line_width(1.2)
    for k in range(6):
        ctx.move_to(-8 + 5 * k, 25 - 2.4 * k)
        ctx.line_to(-12 + 5 * k, 16 - 2.0 * k)
        ctx.stroke()
    ctx.restore()


def relic(ctx):
    """Médaillon d'argent terni au soleil gravé, sur cordon de cuir."""
    shadow(ctx, 66, 114, 40, 7)
    ctx.set_line_cap(cairo.LINE_CAP_ROUND)
    for w, col in ((7, INK), (4, (0.42, 0.25, 0.13))):
        ctx.set_source_rgb(*col)
        ctx.set_line_width(w)
        ctx.move_to(57, 34)
        ctx.curve_to(40, 22, 26, 14, 20, -4)
        ctx.move_to(71, 34)
        ctx.curve_to(88, 22, 102, 14, 108, -4)
        ctx.stroke()
    ctx.arc(64, 33, 8, 0, 2 * math.pi)
    ctx.new_sub_path()
    ctx.arc_negative(64, 33, 3.4, 2 * math.pi, 0)
    fill_ink(ctx, linear(56, 25, 72, 41, (0, 0.90, 0.90, 0.88), (1, 0.42, 0.42, 0.44)), 2.4)
    ctx.arc(64, 74, 36, 0, 2 * math.pi)
    fill_ink(ctx, linear(38, 44, 92, 106, (0, 0.92, 0.91, 0.88), (0.5, 0.62, 0.62, 0.62), (1, 0.30, 0.30, 0.33)), 3.4)
    ctx.arc(64, 74, 28, 0, 2 * math.pi)
    fill_ink(ctx, linear(44, 52, 86, 98, (0, 0.40, 0.40, 0.42), (1, 0.72, 0.71, 0.68)), 2.0)
    for k in range(24):  # perles du bord
        a = k * math.pi / 12
        ctx.arc(64 + 32 * math.cos(a), 74 + 32 * math.sin(a), 1.5, 0, 2 * math.pi)
        ctx.set_source_rgb(0.20, 0.19, 0.20)
        ctx.fill()
    ctx.new_path()  # soleil à douze rayons
    for k in range(24):
        r = 23.0 if k % 4 == 0 else 18.0 if k % 2 == 0 else 11.0
        a = k * math.pi / 12 - math.pi / 2
        ctx.line_to(64 + r * math.cos(a), 74 + r * math.sin(a))
    ctx.close_path()
    fill_ink(ctx, linear(46, 54, 82, 96, (0, 0.98, 0.84, 0.46), (1, 0.62, 0.40, 0.12)), 1.8)
    ctx.arc(64, 74, 8.5, 0, 2 * math.pi)
    fill_ink(ctx, linear(58, 66, 70, 83, (0, 1.0, 0.92, 0.64), (1, 0.76, 0.52, 0.18)), 1.8)
    ctx.set_source_rgba(*INK, 0.7)  # rayures d'usure
    ctx.set_line_width(1.1)
    for x0, y0, x1, y1 in ((40, 92, 50, 98), (44, 99, 52, 103), (84, 52, 90, 60), (87, 88, 92, 82)):
        ctx.move_to(x0, y0)
        ctx.line_to(x1, y1)
        ctx.stroke()
    ctx.set_source_rgba(1, 1, 1, 0.55)  # reflet
    ctx.set_line_width(2.6)
    ctx.arc(64, 74, 32, math.pi * 1.08, math.pi * 1.38)
    ctx.stroke()


def chicken(roast):
    """Volaille troussée vue de trois quarts : rose et blanche crue, dorée et fumante rôtie."""
    skin = ((0, 0.97, 0.72, 0.34), (0.5, 0.78, 0.40, 0.13), (1, 0.38, 0.15, 0.05)) if roast else \
           ((0, 0.99, 0.90, 0.78), (0.55, 0.93, 0.72, 0.60), (1, 0.70, 0.42, 0.36))

    def draw(ctx):
        shadow(ctx, 64, 106, 50, 10)
        ctx.set_line_cap(cairo.LINE_CAP_ROUND)
        # Os des pilons, derrière.
        for x, y, a in ((101, 47, -0.55), (111, 74, -0.1)):
            ctx.save()
            ctx.translate(x, y)
            ctx.rotate(a)
            ctx.new_path()
            ctx.move_to(-14, -3.4)
            ctx.line_to(4, -3.4)
            ctx.arc(7, -3.6, 4, math.pi * 0.8, math.pi * 2.3)
            ctx.arc(7, 3.6, 4, -math.pi * 0.3, math.pi * 1.2)
            ctx.line_to(-14, 3.4)
            ctx.close_path()
            fill_ink(ctx, linear(0, -6, 0, 6, (0, 0.98, 0.94, 0.84), (1, 0.76, 0.66, 0.50)), 2.2)
            ctx.restore()
        # Corps.
        ctx.move_to(20, 72)
        ctx.curve_to(16, 46, 40, 26, 66, 30)
        ctx.curve_to(90, 33, 104, 52, 102, 74)
        ctx.curve_to(100, 98, 78, 106, 56, 104)
        ctx.curve_to(36, 102, 23, 92, 20, 72)
        ctx.close_path()
        fill_ink(ctx, linear(46, 26, 62, 108, *skin), 3.4)
        # Cuisses et aile.
        for pts in (((60, 64), (70, 42, 92, 36, 98, 50), (102, 64, 82, 82, 68, 80), (60, 78, 57, 71, 60, 64)),
                    ((66, 88), (76, 68, 100, 62, 107, 74), (110, 90, 88, 104, 74, 102), (66, 100, 63, 94, 66, 88)),
                    ((28, 70), (34, 56, 52, 56, 56, 68), (56, 80, 42, 90, 34, 86), (28, 82, 26, 76, 28, 70))):
            ctx.move_to(*pts[0])
            for c in pts[1:]:
                ctx.curve_to(*c)
            ctx.close_path()
            fill_ink(ctx, linear(60, 40, 84, 106, *skin), 2.6)
        # Reflets, puis brûlures et fumet si elle est rôtie.
        ctx.set_source_rgba(1, 1, 0.92, 0.55)
        ctx.set_line_width(3)
        for p in ((34, 50, 42, 40, 56, 37), (76, 54, 82, 48, 90, 47), (82, 80, 90, 74, 98, 74)):
            ctx.move_to(p[0], p[1])
            ctx.curve_to(p[2], p[3], p[2], p[3], p[4], p[5])
            ctx.stroke()
        rng = random.Random(8)
        ctx.set_source_rgba(*((0.28, 0.10, 0.03, 0.5) if roast else (0.66, 0.34, 0.28, 0.45)))
        for _ in range(26):
            ctx.arc(rng.uniform(32, 92), rng.uniform(52, 96), rng.uniform(0.6, 1.5), 0, 2 * math.pi)
            ctx.fill()
        if roast:
            ctx.set_line_width(3)
            ctx.set_source_rgba(1, 0.99, 0.95, 0.75)
            for x in (44, 62, 80):
                ctx.move_to(x, 24)
                ctx.curve_to(x - 8, 17, x + 8, 12, x, 4)
                ctx.stroke()
    return draw


def main():
    for name, draw, seed in (("viande_sanglier", meat, 6007), ("relique_doyen", relic, 3001),
                             ("poulet_cru", chicken(False), 6008), ("poulet_roti", chicken(True), 6009)):
        surface = cairo.ImageSurface(cairo.FORMAT_RGB24, SIZE, SIZE)
        ctx = cairo.Context(surface)
        parchment(ctx, seed)
        ctx.new_path()
        draw(ctx)
        surface.flush()
        image = Image.frombuffer("RGB", (SIZE, SIZE), bytes(surface.get_data()), "raw", "BGRX", surface.get_stride(), 1)
        image.save(os.path.join(OUT, name + ".png"))
        print("ecrit : game/data/items/" + name + ".png")


if __name__ == "__main__":
    main()
