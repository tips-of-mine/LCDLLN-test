#!/usr/bin/env python3
"""Variantes d'habit des PNJ humains (playtest 17/12/2026).

Tous les PNJ (villageois, gardes, marchands, doyen...) portaient l'habit vert du
joueur (T_Ranger_BaseColor). Ce script recolore les zones de tissu vert de cette
texture pour produire une variante par famille de rôle, en 1024 x 1024 (les PNJ
sont vus de loin ; la normale et l'ORM restent ceux de l'habit d'origine) :

    Guard    rouge sombre   gardes, capitaines, miliciens
    Merchant bleu           marchands, aubergistes, apothicaires
    Artisan  cuir brun      forgerons, armuriers
    Clergy   blanc cassé    prêtres, prêtresses, chamanes
    Noble    pourpre        doyens, chefs
    Commoner lin beige      villageois, habitants, colons

Le client choisit la variante d'après le nom et le rôle du PNJ
(src/client/render/skinned/NpcOutfit.cpp) ; une texture absente retombe sur
l'habit d'origine.

Usage (depuis la racine du dépôt) :
    python3 tools/asset_pipeline/characters/npc_outfits.py
"""
from __future__ import annotations

import pathlib

import numpy as np
from PIL import Image, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parents[3]
SRC = ROOT / "game/data/textures/characters/humains/T_Ranger_BaseColor.png"
OUT = ROOT / "game/data/textures/characters/humains/npc"
SIZE = 1024

# nom : (teinte cible en degrés, facteur de saturation, facteur de valeur)
VARIANTS = {
    "Guard": (358, 1.05, 0.95),
    "Merchant": (215, 0.95, 1.00),
    "Artisan": (24, 1.00, 0.78),
    "Clergy": (40, 0.10, 1.55),
    "Noble": (282, 0.85, 0.95),
    "Commoner": (36, 0.62, 1.30),
}


def main() -> None:
    im = Image.open(SRC).convert("RGB").resize((SIZE, SIZE), Image.LANCZOS)
    hsv = np.asarray(im.convert("HSV")).astype(np.float32)
    h = hsv[..., 0] * 360.0 / 255.0
    s = hsv[..., 1] / 255.0
    v = hsv[..., 2] / 255.0
    # Tissu vert : teinte 62..175°, saturation suffisante ; bords du masque adoucis.
    mask = ((h > 62) & (h < 175) & (s > 0.22)).astype(np.uint8) * 255
    m = np.asarray(Image.fromarray(mask).filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32) / 255.0
    base = np.asarray(im).astype(np.float32)
    OUT.mkdir(parents=True, exist_ok=True)
    for name, (hue, sat_f, val_f) in VARIANTS.items():
        nh = np.where(m > 0, hue, h)
        ns = np.clip(s * sat_f, 0.0, 1.0)
        nv = np.clip(v * val_f, 0.0, 1.0)
        hsv_out = np.stack([nh / 360.0 * 255.0, ns * 255.0, nv * 255.0], -1).astype(np.uint8)
        rec = np.asarray(Image.fromarray(hsv_out, "HSV").convert("RGB")).astype(np.float32)
        res = base * (1.0 - m[..., None]) + rec * m[..., None]
        path = OUT / f"T_Ranger_{name}_BaseColor.png"
        Image.fromarray(res.clip(0, 255).astype(np.uint8)).save(path)
        print(f"{path.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
