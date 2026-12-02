# -*- coding: utf-8 -*-
"""Contrôle de silhouette des niveaux de détail des arbres (sans Blender).

Rôle : vérifier qu'un arbre garde la même forme quand le client passe du LOD0 au LOD1,
au LOD2 puis au billboard (`<Nom>_LOD1.gltf`, `<Nom>_LOD2.gltf`, `<Nom>_BB.gltf`, à côté
du mesh). Correction du 02/12/2026 : le feuillage des LOD réduits était retiré au
hasard et agrandi jusqu'à 2,9 fois, et le billboard plaquait la même vue de face sur
ses deux plans ; l'arbre changeait de forme à 70 m et à 110 m.

Méthode : chaque niveau est rastérisé en projection orthographique (découpe alpha des
textures de feuillage comprise) sous 8 angles autour de l'axe vertical, dans le cadre
du LOD0. Pour chaque niveau réduit, on mesure :
  - l'indice de Jaccard (IoU) moyen de sa silhouette avec celle du LOD0 ;
  - l'écart de sa boîte englobante (hauteur, largeur X et Z) avec celle du LOD0.

Seuils (mesurés sur les arbres corrigés ; l'état d'avant la correction échouait, par
exemple Pine_1 LOD2 : IoU 0,32) : voir THRESHOLDS, BOX_GROW_TOLERANCE et
BOX_SHRINK_TOLERANCE.

Usage :
    python tools/asset_pipeline/decor/check_lod_silhouettes.py            # tous les arbres
    python tools/asset_pipeline/decor/check_lod_silhouettes.py Pine_1 ...  # liste
Dépendances : numpy, Pillow (installés par le workflow decor-assets).
Code de retour : 0 si tout passe, 1 sinon (liste des écarts sur la sortie standard).
"""

import json
import math
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
PROPS = os.path.join(REPO, "game", "data", "meshes", "props")

#: Constructeurs du registre des décors qui produisent des arbres (feuillage en cartes).
TREE_BUILDERS = {"broadleaf", "oak", "oak_forest", "beech", "poplar", "twisted", "dead",
                 "pine_giant", "willow", "conifer", "cypress"}
#: Arbres de generate_trees_blender.py (hors registre des décors).
DARK_TREES = ["DarkOak_1", "DarkOak_2", "DarkPine_1", "DarkPine_2",
              "GnarledDeadTree_1", "GnarledDeadTree_2", "MarshWillow_1", "MarshWillow_2"]

#: IoU moyen minimal (8 angles) de chaque niveau avec le LOD0.
THRESHOLDS = {"_LOD1": 0.62, "_LOD2": 0.55, "_BB": 0.50}
#: Écart relatif maximal de la boîte englobante d'un niveau avec celle du LOD0 : un niveau
#: ne doit pas déborder (excroissance visible) ; il peut perdre un peu plus en largeur
#: (rameaux fins retirés, invisibles au-delà de 30 m). Le saule (rideaux de feuillage très fins)
#: fixe le seuil du LOD1.
BOX_GROW_TOLERANCE = 0.12
BOX_SHRINK_TOLERANCE = 0.20
#: Résolution des rastérisations (pixels de côté).
RASTER = 160


def load_gltf(path):
    """Charge un glTF séparé (.gltf + .bin) : liste de primitives.

    \\param path chemin du .gltf
    \\return liste de (positions N×3, UV N×2 ou None, indices M×3, texture RGBA float ou None)
    """
    with open(path, encoding="utf-8") as f:
        g = json.load(f)
    base = os.path.dirname(path)
    bufs = [open(os.path.join(base, b["uri"]), "rb").read() for b in g["buffers"]]

    def accessor(i, comps):
        a = g["accessors"][i]
        bv = g["bufferViews"][a["bufferView"]]
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        dt = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8}[a["componentType"]]
        arr = np.frombuffer(bufs[bv["buffer"]], dt, a["count"] * comps, off)
        return arr.reshape(-1, comps) if comps > 1 else arr

    prims = []
    for mesh in g["meshes"]:
        for pr in mesh["primitives"]:
            pos = accessor(pr["attributes"]["POSITION"], 3).astype(np.float64)
            uv = accessor(pr["attributes"]["TEXCOORD_0"], 2).astype(np.float64) if "TEXCOORD_0" in pr["attributes"] else None
            idx = accessor(pr["indices"], 1).astype(np.int64).reshape(-1, 3)
            tex = None
            mat = g["materials"][pr["material"]] if "material" in pr else {}
            pbr = mat.get("pbrMetallicRoughness", {})
            if mat.get("alphaMode") in ("MASK", "BLEND") and "baseColorTexture" in pbr:
                img = g["images"][g["textures"][pbr["baseColorTexture"]["index"]]["source"]]
                tex = np.asarray(Image.open(os.path.join(base, img["uri"])).convert("RGBA"), np.float32) / 255.0
            prims.append((pos, uv, idx, tex))
    return prims


def bounds(prims):
    """Boîte englobante (min, max) de toutes les primitives (m)."""
    allp = np.vstack([p[0] for p in prims])
    return allp.min(0), allp.max(0)


def raster(prims, yaw, frame):
    """Silhouette booléenne RASTER×RASTER en projection orthographique.

    \\param yaw   rotation autour de l'axe vertical Y (radians)
    \\param frame (xmin, xmax, ymin, ymax) du cadre commun aux niveaux comparés (m)
    \\return tableau booléen (vrai = pixel couvert, découpe alpha à 0,5 comprise)
    """
    c, s = math.cos(yaw), math.sin(yaw)
    x0, x1, y0, y1 = frame
    scale = RASTER / max(x1 - x0, y1 - y0)
    mask = np.zeros((RASTER, RASTER), bool)
    for pos, uv, idx, tex in prims:
        px = ((pos[:, 0] * c - pos[:, 2] * s) - x0) * scale
        py = RASTER - (pos[:, 1] - y0) * scale
        for tri in idx:
            xs, ys = px[tri], py[tri]
            ax0, ax1 = int(max(0, xs.min())), int(min(RASTER - 1, xs.max() + 1))
            ay0, ay1 = int(max(0, ys.min())), int(min(RASTER - 1, ys.max() + 1))
            if ax1 < ax0 or ay1 < ay0:
                continue
            d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            if abs(d) < 1e-12:
                continue
            gx, gy = np.meshgrid(np.arange(ax0, ax1 + 1) + 0.5, np.arange(ay0, ay1 + 1) + 0.5)
            w0 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
            w1 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
            w2 = 1.0 - w0 - w1
            inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
            if not inside.any():
                continue
            if tex is not None and uv is not None:
                u = w0 * uv[tri[0], 0] + w1 * uv[tri[1], 0] + w2 * uv[tri[2], 0]
                v = w0 * uv[tri[0], 1] + w1 * uv[tri[1], 1] + w2 * uv[tri[2], 1]
                th, tw = tex.shape[:2]
                tx = (np.mod(u, 1.0) * (tw - 1)).astype(int)
                ty = (np.mod(v, 1.0) * (th - 1)).astype(int)
                inside &= tex[ty, tx, 3] > 0.5
            mask[ay0:ay1 + 1, ax0:ax1 + 1] |= inside
    return mask


def check_tree(name):
    """Compare les niveaux réduits d'un arbre à son LOD0.

    \\return (liste des écarts, dictionnaire {suffixe: IoU moyen})
    """
    lod0_path = os.path.join(PROPS, name + ".gltf")
    if not os.path.exists(lod0_path):
        return [f"{name} : LOD0 absent"], {}
    lod0 = load_gltf(lod0_path)
    mn0, mx0 = bounds(lod0)
    r = max(abs(mn0[0]), abs(mx0[0]), abs(mn0[2]), abs(mx0[2])) * 1.3
    frame = (-r, r, min(mn0[1], 0.0) - 0.5, mx0[1] * 1.15)
    yaws = [k * math.pi / 4 for k in range(8)]
    ref = [raster(lod0, y, frame) for y in yaws]
    errors, ious = [], {}
    for suffix, minimum in THRESHOLDS.items():
        path = os.path.join(PROPS, name + suffix + ".gltf")
        if not os.path.exists(path):
            continue
        lvl = load_gltf(path)
        mn, mx = bounds(lvl)
        for axis, label in ((1, "hauteur"), (0, "largeur X"), (2, "largeur Z")):
            want = mx0[axis] - mn0[axis]
            got = mx[axis] - mn[axis]
            if want > 1e-3 and (got - want) / want > BOX_GROW_TOLERANCE:
                errors.append(f"{name}{suffix} : {label} {got:.2f} m au lieu de {want:.2f} m "
                              f"(déborde de plus de {BOX_GROW_TOLERANCE * 100:.0f} %)")
            elif want > 1e-3 and (want - got) / want > BOX_SHRINK_TOLERANCE:
                errors.append(f"{name}{suffix} : {label} {got:.2f} m au lieu de {want:.2f} m "
                              f"(rétrécit de plus de {BOX_SHRINK_TOLERANCE * 100:.0f} %)")
        vals = []
        for y, m0 in zip(yaws, ref):
            m = raster(lvl, y, frame)
            union = (m0 | m).sum()
            vals.append((m0 & m).sum() / union if union else 1.0)
        ious[suffix] = sum(vals) / len(vals)
        if ious[suffix] < minimum:
            errors.append(f"{name}{suffix} : silhouette IoU {ious[suffix]:.2f} < {minimum:.2f} (forme différente du LOD0)")
    return errors, ious


def tree_names():
    """Arbres à contrôler : constructeurs « arbre » du registre + arbres de generate_trees_blender."""
    with open(os.path.join(HERE, "decor_specs.json"), encoding="utf-8") as f:
        specs = json.load(f)["assets"]
    return [s["id"] for s in specs if s["builder"] in TREE_BUILDERS] + DARK_TREES


def main(argv):
    names = argv or tree_names()
    errors = []
    for n in names:
        errs, ious = check_tree(n)
        errors += errs
        print(f"{n:22s} " + "  ".join(f"{k.strip('_')} {v:.2f}" for k, v in ious.items()))
    if errors:
        print(f"\n{len(errors)} écart(s) de silhouette :")
        for e in errors:
            print("  - " + e)
        return 1
    print(f"\n{len(names)} arbres : silhouettes conformes.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
