# Atelier décors — modélisation procédurale Blender des décors issus de la BD.
#
# Pour chaque entrée de decor_specs.json : construit le LOD0 (géométrie complète),
# LOD1 et LOD2 (mêmes squelette et silhouette, détail réduit), et pour les entrées
# `billboard` un billboard (2 plans croisés) dont la texture est rendue par Cycles
# (`"billboard": "lod2"` : le LOD2 exporté tel quel sous <id>_BB, sans texture rendue)
# depuis le LOD0. Exporte en glTF 2.0 (.gltf + .bin) dans game/data/meshes/props/,
# textures T_Decor_* référencées par URI relatif (générées par decor_textures.py).
#
# Conventions (lues dans convert_props_blender.py et le moteur) :
#   1 unité = 1 m ; Blender Z-up -> glTF Y-up (export_yup) ; origine au sol, au
#   centre de la base ; matériaux PBR BaseColor / Normal / ORM (R=AO, G=Rough,
#   B=Metal) ; feuillages en alphaMode MASK (le moteur active la découpe alpha).
#
# Lancement :
#   blender --background --python tools/asset_pipeline/decor/build_decor.py -- [--only ID] [--no-billboard]
#   ou, avec le module bpy : python tools/asset_pipeline/decor/build_decor.py [--only ID]
# Effet de bord : écrit <id>.gltf/.bin, <id>_LOD1/2.gltf/.bin, <id>_BB.gltf/.bin et
# T_Decor_BB_<id>.png dans game/data/meshes/props/.
import json
import math
import os
import random
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
PROPS = os.path.join(REPO, "game", "data", "meshes", "props")
SPECS = os.path.join(HERE, "decor_specs.json")


# =========================================================================== mesh
class Part:
    """Géométrie accumulée d'un matériau : sommets, faces, UV par coin, normales
    personnalisées optionnelles par coin (feuillages)."""

    def __init__(self, mat):
        self.mat = mat
        self.v, self.f, self.uv, self.cn = [], [], [], []
        self.smooth = True
        # Tissus au vent (playtest ORA-01/02, 12/12/2026) : poids de flottement par coin
        # de face (0 = attaché, 1 = bord libre), une liste par face, alignée sur self.f.
        # Vide = immobile. Exporté en COLOR_0 (alpha = 1 − poids, RGB blanc) : le moteur
        # (gbuffer_geometry.vert) fait flotter les sommets des matériaux MI_Decor_Cloth_*.
        self.wind = []

    def quad(self, a, b, c, d, uvs, normal=None):
        i = len(self.v)
        self.v += [a, b, c, d]
        self.f.append((i, i + 1, i + 2, i + 3))
        self.uv.append(uvs)
        self.cn.append(None if normal is None else [normal] * 4)

    def tris(self):
        return sum(len(f) - 2 for f in self.f)


def tube(part, pts, radii, sides, v_scale=0.5, cap=False):
    """Tube le long d'une polyligne (anneaux orientés par transport parallèle)."""
    if len(pts) < 2:
        return
    base = len(part.v)
    up = Vector((0, 0, 1))
    prev_n = None
    length = 0.0
    rings = []
    for k, p in enumerate(pts):
        t = (pts[min(k + 1, len(pts) - 1)] - pts[max(k - 1, 0)]).normalized()
        # Playtest du 17/12/2026 (soir, fontaine sans eau) : un disque plat (cyl de a à a, eau
        # d'une fontaine, couvercle de tonneau) donnait une direction nulle, donc des anneaux de
        # rayon nul : la face était invisible. Segment de longueur nulle : axe Z.
        if t.length < 1e-9:
            t = up.copy()
        if prev_n is None:
            n = (up.cross(t) if abs(t.dot(up)) < 0.95 else Vector((1, 0, 0)).cross(t)).normalized()
        else:
            n = (prev_n - t * prev_n.dot(t)).normalized()
        prev_n = n
        b = t.cross(n)
        if k > 0:
            length += (pts[k] - pts[k - 1]).length
        ring = []
        for s in range(sides):
            a = 2 * math.pi * s / sides
            ring.append(p + (n * math.cos(a) + b * math.sin(a)) * radii[k])
        rings.append((ring, length))
    for ring, _ in rings:
        part.v += ring
    circ_u = max(1.0, round(2 * math.pi * radii[0] / 0.6))
    for k in range(len(rings) - 1):
        for s in range(sides):
            s2 = (s + 1) % sides
            i0 = base + k * sides + s
            i1 = base + k * sides + s2
            i2 = base + (k + 1) * sides + s2
            i3 = base + (k + 1) * sides + s
            u0, u1 = s / sides * circ_u, (s + 1) / sides * circ_u
            v0, v1 = rings[k][1] * v_scale, rings[k + 1][1] * v_scale
            part.f.append((i0, i1, i2, i3))
            part.uv.append([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
            part.cn.append(None)
    if cap:  # bouchons plats (polygones) aux deux bouts
        last = len(rings) - 1
        for k, rev in ((0, True), (last, False)):
            idx = [base + k * sides + s for s in range(sides)]
            part.f.append(tuple(reversed(idx)) if rev else tuple(idx))
            part.uv.append([(0.5 + 0.5 * math.cos(2 * math.pi * s / sides), 0.5 + 0.5 * math.sin(2 * math.pi * s / sides))
                            for s in (reversed(range(sides)) if rev else range(sides))])
            part.cn.append(None)


def card(part, center, size_w, size_h, normal, up_hint, outward, anchor="center"):
    """Carte de feuillage : quad orienté par `normal`, UV plein ; normales
    personnalisées `outward` (éclairage « volume » du houppier)."""
    n = normal.normalized()
    side = up_hint.cross(n)
    if side.length < 1e-4:
        side = Vector((1, 0, 0)).cross(n)
    side.normalize()
    upv = n.cross(side).normalized()
    hw, hh = side * size_w * 0.5, upv * size_h * 0.5
    c = center if anchor == "center" else center - upv * size_h * 0.5  # "top" : suspendue
    part.quad(c - hw - hh, c + hw - hh, c + hw + hh, c - hw + hh,
              [(0, 0), (1, 0), (1, 1), (0, 1)], outward.normalized())


# ======================================================================= matériaux
_MATS = {}

# Matériaux émissifs (Camp de l'Oracle, 25/11/2026) : texture -> intensité [0, 1], écrite
# dans le glTF (emissiveFactor gris) au post-traitement d'export. Le client la lit
# (StaticMeshLoader, champ emissive) et l'envoie au G-buffer (gbuffer_geometry.frag :
# GBufferC.a = 1 - émission) ; lighting.frag ajoute albedo × émission × 6.
EMISSIVE = {
    "Crystal_Glow": 0.55,
    "Crystal_Tip": 0.12,   # pointes des amas (04/12/2026) : lueur douce, couleur du cristal gardée
    # ORA-18 (playtest 15/12/2026) : 0,12 rendait la fumée blanche pleine dans la salle sombre
    # (exposition adaptée à la pénombre) ; à peine une lueur, la brume reste translucide.
    # Playtest 17/12/2026 : à 0,03 la fumée, très transmissive, ne se voyait plus du tout dans la
    # salle sombre ; 0,06 (entre 0,03 invisible et 0,12 blanc plein) la rend visible et translucide.
    "Mist_Frozen": 0.06,
    # Disque gravé du dais de la salle de l'Oracle (playtest ORA-17, 13/12/2026, BD-T1 p.3) :
    # la pierre du dais luit à peine dans la pénombre (ORA-33 : 0,25 rendait le disque blanc).
    # Playtest 15/12/2026 : encore trop clair ; plus de lueur, la pierre ne prend que les torches.
    "Floor_Oracle_Dais": 0.0,
}

# 05/12/2026 — matériaux transmissifs (KHR_materials_transmission) : le moteur les dessine
# par TransmissivePass (on voit à travers, déformé et teinté). Valeur = part transmise :
# 0,55 = translucide (choix du propriétaire pour les cristaux de l'Oracle).
TRANSMISSION = {
    "Crystal_Tip": 0.55,
    # Playtest ORA-18 (13/12/2026) : la fumée du puits était un bloc blanc opaque. Brume
    # très translucide : on voit la salle au travers, teintée et déformée.
    "Mist_Frozen": 0.85,
}


def _img(name, non_color):
    path = os.path.join(PROPS, name)
    img = bpy.data.images.load(path, check_existing=True)
    if non_color:
        img.colorspace_settings.name = "Non-Color"
    return img


def material(tex, alpha):
    """MI_Decor_<tex> : BaseColor (+alpha), Normal, ORM -> Roughness/Metallic."""
    key = (tex, alpha)
    if key in _MATS:
        return _MATS[key]
    m = bpy.data.materials.new(f"MI_Decor_{tex}")
    m.use_nodes = True
    m.use_backface_culling = False
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    tb = nt.nodes.new("ShaderNodeTexImage")
    tb.image = _img(f"T_Decor_{tex}_BaseColor.png", False)
    nt.links.new(tb.outputs["Color"], bsdf.inputs["Base Color"])
    if alpha:
        nt.links.new(tb.outputs["Alpha"], bsdf.inputs["Alpha"])
    nrm = os.path.join(PROPS, f"T_Decor_{tex}_Normal.png")
    if os.path.exists(nrm):
        tn = nt.nodes.new("ShaderNodeTexImage")
        tn.image = _img(f"T_Decor_{tex}_Normal.png", True)
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    orm = os.path.join(PROPS, f"T_Decor_{tex}_ORM.png")
    if os.path.exists(orm):
        to = nt.nodes.new("ShaderNodeTexImage")
        to.image = _img(f"T_Decor_{tex}_ORM.png", True)
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(to.outputs["Color"], sep.inputs["Color"])
        nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
        nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    _MATS[key] = m
    return m


def to_object(name, parts):
    """Assemble les Part en un objet maillage (un slot matériau par Part)."""
    verts, faces, uvs, mats, cns, smooth, winds = [], [], [], [], [], [], []
    slots = []
    for p in parts:
        if not p.f:
            continue
        if p.mat not in slots:
            slots.append(p.mat)
        mi = slots.index(p.mat)
        off = len(verts)
        verts += [tuple(v) for v in p.v]
        pw = p.wind if len(p.wind) == len(p.f) else [None] * len(p.f)
        for f, uv, cn, wd in zip(p.f, p.uv, p.cn, pw):
            faces.append(tuple(i + off for i in f))
            uvs.append(uv)
            mats.append(mi)
            cns.append(cn)
            smooth.append(p.smooth)
            winds.append(wd)
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    for m in slots:
        me.materials.append(m)
    uvl = me.uv_layers.new(name="UVMap")
    li = 0
    for pi, poly in enumerate(me.polygons):
        poly.material_index = mats[pi]
        poly.use_smooth = smooth[pi]
        for k, l in enumerate(poly.loop_indices):
            uvl.data[l].uv = uvs[pi][k]
    if any(wd is not None for wd in winds):
        # Tissus au vent : COLOR_0 par coin, alpha = 1 − poids (1 = immobile partout ailleurs).
        col = me.color_attributes.new(name="Col", type="FLOAT_COLOR", domain="CORNER")
        for pi, poly in enumerate(me.polygons):
            for k, l in enumerate(poly.loop_indices):
                wgt = winds[pi][k] if winds[pi] is not None else 0.0
                col.data[l].color = (1.0, 1.0, 1.0, 1.0 - max(0.0, min(1.0, wgt)))
        me.color_attributes.active_color = col
    if any(c is not None for c in cns):
        # Normales personnalisées : feuillage -> « outward » ; autres faces -> normale de face.
        loop_n = [None] * len(me.loops)
        for pi, poly in enumerate(me.polygons):
            for k, l in enumerate(poly.loop_indices):
                loop_n[l] = tuple(cns[pi][k]) if cns[pi] is not None else tuple(poly.normal)
        me.normals_split_custom_set(loop_n)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


# ======================================================================= squelettes
class Branch:
    def __init__(self, pts, radii, level):
        self.pts, self.radii, self.level = pts, radii, level


def grow(rng, start, direction, length, radius, level, cfg, out):
    """Branche récursive : courbure aléatoire + tropisme (haut ou retombée)."""
    seg = max(3, int(length / cfg["seg_len"]))
    pts, radii = [start.copy()], [radius]
    d = direction.normalized()
    p = start.copy()
    for k in range(1, seg + 1):
        t = k / seg
        jitter = Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))) * cfg["wobble"]
        d = (d + jitter + Vector((0, 0, cfg["tropism"][min(level, len(cfg["tropism"]) - 1)]))).normalized()
        p = p + d * (length / seg)
        pts.append(p.copy())
        radii.append(radius * (1 - t * (1 - cfg["taper"])))
    out.append(Branch(pts, radii, level))
    if level >= cfg["levels"]:
        return
    n_child = cfg["children"][level]
    for c in range(n_child):
        t = rng.uniform(cfg["child_t"][0], cfg["child_t"][1])
        idx = min(len(pts) - 2, int(t * (len(pts) - 1)))
        base = pts[idx]
        pd = (pts[idx + 1] - pts[idx]).normalized()
        # axe perpendiculaire aléatoire autour du parent (phyllotaxie ~137°)
        ref = Vector((0, 0, 1)) if abs(pd.z) < 0.9 else Vector((1, 0, 0))
        perp = pd.cross(ref).normalized()
        rot = Matrix.Rotation(c * 2.399 + rng.uniform(-0.4, 0.4), 3, pd)
        perp = rot @ perp
        ang = math.radians(rng.uniform(*cfg["angle"][level]))
        cd = (pd * math.cos(ang) + perp * math.sin(ang)).normalized()
        clen = length * cfg["ratio"][level] * (1 - 0.35 * t) * rng.uniform(0.8, 1.15)
        crad = max(cfg["min_r"], radii[idx] * cfg["r_ratio"])
        grow(rng, base, cd, clen, crad, level + 1, cfg, out)


def leaf_anchors(branches, min_level, every):
    """Points d'accroche des cartes : extrémités + points le long des rameaux fins."""
    out = []
    for b in branches:
        if b.level < min_level or b.level == 9:   # 9 = racines : jamais de feuilles
            continue
        for k in range(1, len(b.pts)):
            if k == len(b.pts) - 1 or k % every == 0:
                out.append(b.pts[k])
    return out


# ============================================================== constructeurs
LOD_SIDES = {0: 8, 1: 5, 2: 4}
#: Multiplicateur du nombre de cartes de feuillage des LOD réduits (voir build_branchy).
LEAF_LOD_BOOST = {0: 1.0, 1: 1.3, 2: 1.8}
#: Part des cartes du LOD0 gardée par les LOD réduits des constructeurs sans compte par LOD
#: (conifère, pin géant, cyprès).
LOD_CARD_RATIO = {0: 1.0, 1: 0.45, 2: 0.2}


def build_branchy(spec, lod, rng_seed, cfg, leaf_tex, bark_tex, leaf_cfg):
    rng = random.Random(rng_seed)
    branches = []
    trunk_top = Vector((0, 0, cfg["trunk_h"]))
    # tronc : de 0 à trunk_h, puis les charpentières
    trunk_cfg = dict(cfg, levels=0)
    grow(rng, Vector((0, 0, -0.15)), Vector((rng.gauss(0, 0.04), rng.gauss(0, 0.04), 1)),
         cfg["trunk_h"] + 0.15, cfg["trunk_r"], 0,
         dict(trunk_cfg, tropism=[0.35], wobble=cfg.get("trunk_wobble", 0.03), taper=0.7), branches)
    tip = branches[0].pts[-1]
    rtop = branches[0].radii[-1]
    if cfg.get("leader", 0) > 0:   # flèche : prolongement du tronc dans le houppier
        grow(rng, tip, Vector((0, 0, 1)), cfg["leader"], rtop, 1, cfg, branches)
    for i in range(cfg["limbs"]):
        a = i * 2 * math.pi / cfg["limbs"] + rng.uniform(-0.3, 0.3)
        el = math.radians(rng.uniform(*cfg["limb_elev"]))
        d = Vector((math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)))
        h0 = tip - Vector((0, 0, rng.uniform(0, cfg.get("limb_spread", 0.0))))
        grow(rng, h0, d, cfg["limb_len"] * rng.uniform(0.85, 1.15), rtop * 0.75, 1, cfg, branches)
    if cfg.get("roots", 0):
        for i in range(cfg["roots"]):
            a = i * 2 * math.pi / cfg["roots"] + rng.uniform(-0.3, 0.3)
            d = Vector((math.cos(a), math.sin(a), -0.55))
            p0 = Vector((0, 0, 0.9))
            pts, radii = [p0], [cfg["trunk_r"] * 0.55]
            for k in range(1, 5):
                p0 = p0 + d.normalized() * (cfg["root_len"] / 4) + Vector((0, 0, -0.06 * k))
                p0.z = max(p0.z, -0.25)
                pts.append(p0.copy())
                radii.append(cfg["trunk_r"] * 0.55 * (1 - k / 5))
            branches.append(Branch(pts, radii, 9))

    # Arbre sans feuilles (n° 76) : les branches font toute la silhouette, le LOD2 garde
    # un niveau de plus (cfg lod2_levels).
    max_level = {0: 99, 1: cfg["levels"] - 1, 2: cfg.get("lod2_levels", 1)}[lod]
    sides = LOD_SIDES[lod]
    bark = Part(material(bark_tex, False))
    for b in branches:
        lvl = 0 if b.level == 9 else b.level
        if lvl > max_level:
            continue
        s = sides if lvl <= 1 else max(3, sides - 3)
        step = 1 if lod == 0 else 2
        pts = b.pts[::step] if len(b.pts) > 3 else b.pts
        rad = b.radii[::step] if len(b.radii) > 3 else b.radii
        if pts[-1] != b.pts[-1]:
            pts = pts + [b.pts[-1]]
            rad = rad + [b.radii[-1]]
        if rad[0] < cfg["min_draw_r"][lod]:
            continue
        tube(bark, pts, rad, s)

    leaves = Part(material(leaf_tex, True))
    anchors = leaf_anchors(branches, leaf_cfg["min_level"], leaf_cfg["every"])
    rng2 = random.Random(rng_seed + 7)
    rng2.shuffle(anchors)
    if not anchors:
        return [bark]
    centre = Vector((0, 0, cfg["crown_center_z"]))
    # Correction du 02/12/2026 (silhouette qui changeait avec la distance) : les cartes du
    # LOD0 sont TOUJOURS tirées (même suite aléatoire qu'avant : LOD0 inchangé), puis les
    # LOD1/LOD2 en gardent un sous-ensemble réparti dans l'espace (emit_cards) au lieu
    # d'un nouveau tirage au hasard de grandes cartes.
    cards0 = []
    target0 = int(leaf_cfg["count"][0] * spec.get("_leaf_mult", 1.0))
    size0 = leaf_cfg["size"] * leaf_cfg["lod_size"][0]
    for k in range(target0):
        p = anchors[k % len(anchors)] + Vector((rng2.gauss(0, 1), rng2.gauss(0, 1), rng2.gauss(0, 0.7))) * leaf_cfg["jitter"]
        out = (p - centre)
        out = Vector((out.x, out.y, out.z * 0.6 + 0.4 * out.length)) if out.length > 1e-3 else Vector((0, 0, 1))
        if leaf_cfg.get("hanging"):
            n = Vector((rng2.uniform(-1, 1), rng2.uniform(-1, 1), 0)).normalized()
            cards0.append((p, size0 * 0.45, size0 * 1.6, n, Vector((0, 0, 1)), out + Vector((0, 0, out.length)), "top"))
            continue
        n = (out.normalized() + Vector((rng2.gauss(0, 0.8), rng2.gauss(0, 0.8), rng2.gauss(0, 0.8)))).normalized()
        s = size0 * rng2.uniform(0.8, 1.2)
        cards0.append((p, s, s, n, Vector((0, 0, 1)), out + Vector((0, 0, 0.6 * out.length)), "center"))
    # Cartes en plus du compte historique (LOD1 ×1,3, LOD2 ×1,8) : les budgets de
    # triangles (2 000 et 600 pour un arbre) le permettent et la silhouette y gagne.
    target = int(leaf_cfg["count"][lod] * LEAF_LOD_BOOST[lod] * spec.get("_leaf_mult", 1.0)
                 * spec.get("_lod_mult", {}).get(lod, 1.0))
    emit_cards(leaves, cards0, lod, centre, target)
    return [bark, leaves]


def _farthest_point_order(points, count):
    """Indices de \\p count points choisis par échantillonnage du point le plus éloigné
    (couverture uniforme de l'enveloppe, extrémités comprises ; déterministe).

    \\param points liste de Vector (positions des cartes)
    \\param count  nombre de points à garder (borné à len(points))
    \\return liste d'indices, dans l'ordre de sélection
    """
    n = len(points)
    count = max(1, min(count, n))
    c = sum(points, Vector()) / n
    first = max(range(n), key=lambda i: ((points[i] - c).length, -i))
    chosen = [first]
    dist = [(p - points[first]).length for p in points]
    while len(chosen) < count:
        i = max(range(n), key=lambda j: (dist[j], -j))
        chosen.append(i)
        pi = points[i]
        for j in range(n):
            d = (points[j] - pi).length
            if d < dist[j]:
                dist[j] = d
    return chosen


def lod_card_selection(positions, widths, target, centre, extents=None):
    """Choix des cartes de feuillage d'un LOD réduit parmi celles du LOD0, à silhouette constante.

    Garde \\p target cartes réparties dans l'espace (_farthest_point_order) ; chacune est
    agrandie pour conserver la surface couverte (facteur √(N0/N) atténué, borné à 2,4),
    rentrée vers \\p centre de la moitié de son agrandissement, puis recalée dans la boîte
    des cartes du LOD0 : le bord extérieur de la couronne reste où il était au LOD0
    (aucune excroissance, même pour les arbres élancés : peuplier, cyprès).
    Partagé avec generate_trees_blender.py (arbres DarkOak, DarkPine, MarshWillow…).

    \\param positions centres des cartes du LOD0 (Vector, m)
    \\param widths    largeurs des cartes du LOD0 (m)
    \\param target    nombre de cartes du LOD
    \\param centre    centre de la couronne (Vector, m) ; None = axe du tronc (conifères,
                     cyprès : chaque carte est rentrée horizontalement vers l'axe, à sa hauteur)
    \\param extents   demi-étendues (x, y, z) réelles de chaque carte du LOD0 (m), selon son
                     orientation (card_half_extents) ; None = cube de la largeur (approché)
    \\return liste de (indice dans le LOD0, nouveau centre, facteur d'agrandissement)
    """
    n = len(positions)
    if n == 0:
        return []
    if target >= n:
        return [(i, positions[i], 1.0) for i in range(n)]
    grow = min(2.4, 0.82 * math.sqrt(n / max(1, target)))
    # Boîte occupée par les cartes du LOD0 : une carte agrandie y est recalée, la boîte
    # englobante du LOD ne grandit pas.
    ext = extents if extents is not None else [(w * 0.5, w * 0.5, w * 0.5) for w in widths]
    lo = [min(positions[i][a] - ext[i][a] for i in range(n)) for a in range(3)]
    hi = [max(positions[i][a] + ext[i][a] for i in range(n)) for a in range(3)]
    out = []
    for i in _farthest_point_order(positions, target):
        p = positions[i]
        r = p - (centre if centre is not None else Vector((0, 0, p.z)))
        rl = r.length
        w2 = widths[i] * grow
        pull = 0.5 * (w2 - widths[i])
        q = p - r + r * (max(0.0, rl - pull) / rl) if rl > 1e-3 else p.copy()
        for a in range(3):
            half = ext[i][a] * grow
            if hi[a] - lo[a] <= 2.0 * half:
                q[a] = (lo[a] + hi[a]) * 0.5
            else:
                q[a] = min(max(q[a], lo[a] + half), hi[a] - half)
        out.append((i, q, grow))
    return out


def card_half_extents(normal, up_hint, size_w, size_h, anchor="center"):
    """Demi-étendues (x, y, z) d'une carte posée par card() (m), selon son orientation.

    Pour une carte pendante (ancrage « top »), le centre géométrique est sous le point
    d'attache : seule l'étendue (symétrique) est rendue, le décalage est ignoré.
    """
    n = normal.normalized()
    side = up_hint.cross(n)
    if side.length < 1e-4:
        side = Vector((1, 0, 0)).cross(n)
    side.normalize()
    upv = n.cross(side).normalized()
    return tuple(abs(side[a]) * size_w * 0.5 + abs(upv[a]) * size_h * 0.5 for a in range(3))


def emit_cards(leaves, cards0, lod, centre, target):
    """Pose les cartes de feuillage d'un LOD : toutes au LOD0, sinon un sous-ensemble
    (lod_card_selection). Une carte pendante (ancrage « top », saule) garde sa longueur et
    son point d'attache ; seule sa largeur grandit.

    \\param cards0 cartes du LOD0 : (centre, largeur, hauteur, normale, haut, normale d'éclairage, ancrage)
    \\param target nombre de cartes voulu pour \\p lod (ignoré au LOD0)
    Effet de bord : ajoute des quads à \\p leaves.
    """
    if lod == 0:
        sel = [(i, c[0], 1.0) for i, c in enumerate(cards0)]
    else:
        sel = lod_card_selection([c[0] for c in cards0], [c[1] for c in cards0], target, centre,
                                 [card_half_extents(c[3], c[4], c[1], c[2]) for c in cards0])
    for i, p2, g in sel:
        p, w, h, n, up, light, anchor = cards0[i]
        if anchor == "top":
            card(leaves, p, w * g, h, n, up, light, anchor)
        else:
            card(leaves, p2, w * g, h * g, n, up, light, anchor)


def P(spec):
    """Dimensions cibles tirées du registre (milieu de plage, variante par graine)."""
    rng = random.Random(spec["seed"] * 31)
    h = rng.uniform(spec["height_m"][0] * 0.95 + spec["height_m"][1] * 0.05, spec["height_m"][1] * 0.9 + spec["height_m"][0] * 0.1)
    w = (spec["width_m"][0] + spec["width_m"][1]) * 0.5
    return h, w, rng


def b_broadleaf(spec, lod):
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * r.uniform(0.3, 0.36), trunk_r=H * 0.024, limbs=r.randint(5, 7),
               limb_elev=(48, 74), limb_len=H * 0.46, limb_spread=H * 0.1, leader=H * 0.3, levels=3,
               children=[0, 4, 3, 2], child_t=(0.3, 0.95), angle=[(0, 0), (30, 55), (30, 60), (30, 60)],
               ratio=[0, 0.55, 0.5, 0.5], r_ratio=0.62, min_r=0.02, taper=0.45, seg_len=1.4,
               wobble=0.14, tropism=[0.25, 0.12, 0.05, -0.02], crown_center_z=H * 0.62,
               min_draw_r={0: 0.022, 1: 0.04, 2: 0.08})
    leaf = dict(min_level=2, every=1, count={0: 720, 1: 260, 2: 70}, size=2.0, lod_size={0: 1, 1: 1.6, 2: 2.9}, jitter=0.6)
    return build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Broad", "Bark_Broad", leaf)


def b_oak(spec, lod):
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * 0.28, trunk_r=H * 0.05, limbs=r.randint(5, 7), limb_elev=(12, 34),
               limb_len=W * 0.48, limb_spread=H * 0.08, levels=3, children=[0, 4, 3, 2], child_t=(0.25, 0.95),
               angle=[(0, 0), (25, 50), (30, 60), (30, 60)], ratio=[0, 0.55, 0.5, 0.45], r_ratio=0.6,
               min_r=0.025, taper=0.4, seg_len=1.3, wobble=0.18, tropism=[0.2, 0.1, 0.04, 0.0],
               crown_center_z=H * 0.6, min_draw_r={0: 0.022, 1: 0.045, 2: 0.1})
    leaf = dict(min_level=2, every=2, count={0: 950, 1: 320, 2: 70}, size=2.0, lod_size={0: 1, 1: 1.6, 2: 2.9}, jitter=0.7)
    return build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Oak", "Bark_Oak", leaf)


def b_oak_forest(spec, lod):
    """Chêne de futaie : fût plus haut que le chêne isolé, couronne large et noueuse."""
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * 0.36, trunk_r=H * 0.034, limbs=r.randint(5, 6), limb_elev=(28, 55),
               limb_len=W * 0.5, limb_spread=H * 0.08, levels=3, children=[0, 4, 3, 2], child_t=(0.25, 0.95),
               angle=[(0, 0), (30, 55), (30, 60), (30, 60)], ratio=[0, 0.55, 0.5, 0.45], r_ratio=0.6,
               min_r=0.025, taper=0.45, seg_len=1.3, wobble=0.2, tropism=[0.3, 0.08, 0.03, 0.0],
               crown_center_z=H * 0.66, min_draw_r={0: 0.022, 1: 0.045, 2: 0.1})
    leaf = dict(min_level=2, every=1, count={0: 760, 1: 270, 2: 70}, size=2.0, lod_size={0: 1, 1: 1.6, 2: 2.9}, jitter=0.7)
    return build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Oak", "Bark_Oak", leaf)


def b_beech(spec, lod):
    """Hêtre : fût lisse gris clair, charpentières montantes, couronne ovale dense."""
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * 0.34, trunk_r=H * 0.022, limbs=r.randint(5, 7), limb_elev=(55, 78),
               limb_len=H * 0.44, limb_spread=H * 0.1, leader=H * 0.32, levels=3, children=[0, 4, 3, 2],
               child_t=(0.3, 0.95), angle=[(0, 0), (28, 50), (30, 55), (30, 60)], ratio=[0, 0.5, 0.5, 0.45],
               r_ratio=0.62, min_r=0.02, taper=0.45, seg_len=1.4, wobble=0.1, tropism=[0.35, 0.15, 0.05, -0.02],
               crown_center_z=H * 0.64, min_draw_r={0: 0.022, 1: 0.04, 2: 0.08})
    leaf = dict(min_level=2, every=1, count={0: 980, 1: 320, 2: 80}, size=1.9, lod_size={0: 1, 1: 1.6, 2: 2.9}, jitter=0.6)
    return build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Beech", "Bark_Pale", leaf)


def b_poplar(spec, lod):
    """Peuplier d'Italie : silhouette en fuseau, rameaux dressés le long du tronc."""
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * 0.12, trunk_r=H * 0.017, limbs=r.randint(7, 9), limb_elev=(76, 86),
               limb_len=H * 0.62, limb_spread=0.0, leader=H * 0.85, levels=2, children=[0, 5, 3],
               child_t=(0.15, 0.95), angle=[(0, 0), (12, 25), (15, 30)], ratio=[0, 0.3, 0.4], r_ratio=0.55,
               min_r=0.02, taper=0.35, seg_len=1.6, wobble=0.05, tropism=[0.5, 0.35, 0.2],
               crown_center_z=H * 0.55, min_draw_r={0: 0.022, 1: 0.045, 2: 0.08})
    leaf = dict(min_level=1, every=1, count={0: 760, 1: 260, 2: 70}, size=1.5, lod_size={0: 1, 1: 1.6, 2: 2.6}, jitter=0.35)
    return build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Poplar", "Bark_Pale", leaf)


def b_twisted(spec, lod):
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * 0.36, trunk_r=H * 0.045, limbs=r.randint(3, 5), limb_elev=(15, 45),
               limb_len=W * 0.5, limb_spread=H * 0.05, levels=3, children=[0, 3, 3, 2], child_t=(0.25, 0.95),
               angle=[(0, 0), (35, 70), (35, 70), (30, 60)], ratio=[0, 0.6, 0.5, 0.45], r_ratio=0.6,
               min_r=0.02, taper=0.4, seg_len=1.0, wobble=0.42, tropism=[0.35, 0.02, -0.05, -0.05],
               crown_center_z=H * 0.62, trunk_wobble=0.12, roots=r.randint(5, 7), root_len=H * 0.16, min_draw_r={0: 0.022, 1: 0.045, 2: 0.1})
    leaf = dict(min_level=2, every=3, count={0: 520, 1: 190, 2: 50}, size=1.9, lod_size={0: 1, 1: 1.6, 2: 2.8}, jitter=0.6)
    return build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Oak", "Bark_Dark", leaf)


def b_dead(spec, lod):
    """Arbre mort tordu (n° 76, remplace DeadTree_1-5) : charpentières noueuses, sans feuilles."""
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * 0.32, trunk_r=H * 0.04, limbs=r.randint(3, 5), limb_elev=(20, 55),
               limb_len=W * 0.55, limb_spread=H * 0.08, levels=3, children=[0, 2, 2, 2], child_t=(0.3, 0.95),
               angle=[(0, 0), (30, 65), (35, 70), (30, 60)], ratio=[0, 0.55, 0.5, 0.45], r_ratio=0.55,
               min_r=0.015, taper=0.45, seg_len=0.9, wobble=0.5, tropism=[0.3, 0.06, 0.0, -0.04],
               crown_center_z=H * 0.6, trunk_wobble=0.14, roots=r.randint(4, 6), root_len=H * 0.14,
               min_draw_r={0: 0.018, 1: 0.04, 2: 0.05}, lod2_levels=2)
    leaf = dict(min_level=9, every=99, count={0: 0, 1: 0, 2: 0}, size=1.0, lod_size={0: 1, 1: 1, 2: 1}, jitter=0.0)
    parts = build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Oak", "Bark_Pale" if spec["seed"] % 2 else "Bark_Dark", leaf)
    return parts[:1]


def b_pine_giant(spec, lod):
    """Conifère géant à tronc roux type séquoia (n° 171) : fût nu sur 45 % de la hauteur,
    tronc Ø ~2,5 m à la base, houppier conique étroit en étages espacés."""
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    bark = Part(material("Bark_Pine", False))
    leaves = Part(material("Leaves_Needle", True))
    # Feuillage tiré au LOD0 puis réduit (emit_cards) : même silhouette à tous les LOD.
    cards0 = []

    def add_card(p, w, h, n, up, light, anchor="center"):
        cards0.append((p, w, h, n, up, light, anchor))
    trunk = [Vector((rng.gauss(0, 0.08) * k / 12, rng.gauss(0, 0.08) * k / 12, -0.3 + (H + 0.3) * k / 12)) for k in range(13)]
    tr = H * 0.03
    tube(bark, trunk, [tr * (1.35 if k == 0 else 1.0) * (1 - 0.88 * k / 12) for k in range(13)], LOD_SIDES[lod] + 2)
    base = H * rng.uniform(0.42, 0.5)
    R = W * 0.5
    whorls = 22
    for wi in range(whorls):
        z = base + (H - 1.0 - base) * wi / whorls
        rel = (z - base) / (H - base)
        rad = R * (1 - rel) ** 0.85 + 0.6
        n_br = 6
        for b in range(n_br):
            a = b * 2 * math.pi / n_br + wi * 0.9 + rng.uniform(-0.3, 0.3)
            d = Vector((math.cos(a), math.sin(a), 0))
            L = rad * rng.uniform(0.85, 1.05)
            p0 = Vector((0, 0, z))
            p2 = p0 + d * L - Vector((0, 0, 0.25 * L))
            if lod == 0:
                tube(bark, [p0, p0.lerp(p2, 0.5), p2], [tr * (1 - rel) * 0.25 + 0.05, 0.06, 0.02], 4)
            for c in range(2):
                t = (c + 0.7) / 2
                p = p0.lerp(p2, t) + Vector((0, 0, 0.1))
                sz = max(2.0, L * 0.85)
                n = (Vector((0, 0, 1)) * 0.7 + d * 0.4).normalized()
                add_card(p, sz, sz * 0.75, n, d, d + Vector((0, 0, 0.6)))
                add_card(p, sz * 0.9, sz * 0.55, d.cross(Vector((0, 0, 1))), Vector((0, 0, 1)), d + Vector((0, 0, 0.6)))
    add_card(Vector((0, 0, H - 1.2)), 2.4, 2.8, Vector((1, 0, 0)), Vector((0, 0, 1)), Vector((0, 0, 1)))
    emit_cards(leaves, cards0, lod, None, int(len(cards0) * LOD_CARD_RATIO[lod] * spec.get("_lod_mult", {}).get(lod, 1.0)))
    return [bark, leaves]


def b_willow(spec, lod):
    H, W, r = P(spec)
    cfg = dict(trunk_h=H * 0.3, trunk_r=H * 0.04, limbs=r.randint(5, 7), limb_elev=(35, 60), limb_len=H * 0.45,
               limb_spread=H * 0.05, levels=2, children=[0, 4, 3], child_t=(0.3, 0.95),
               angle=[(0, 0), (30, 55), (40, 70)], ratio=[0, 0.55, 0.5], r_ratio=0.6, min_r=0.02, taper=0.4,
               seg_len=1.2, wobble=0.14, tropism=[0.25, 0.0, -0.35], crown_center_z=H * 0.62,
               min_draw_r={0: 0.022, 1: 0.045, 2: 0.08})
    leaf = dict(min_level=1, every=1, count={0: 700, 1: 260, 2: 70}, size=1.8, lod_size={0: 1, 1: 1.5, 2: 2.4}, jitter=0.4, hanging=True)
    return build_branchy(spec, lod, spec["seed"], cfg, "Leaves_Willow", "Bark_Pale", leaf)


def b_conifer(spec, lod):
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    bark = Part(material("Bark_Pine", False))
    leaves = Part(material("Leaves_Needle", True))
    # Feuillage tiré au LOD0 puis réduit (emit_cards) : même silhouette à tous les LOD.
    cards0 = []

    def add_card(p, w, h, n, up, light, anchor="center"):
        cards0.append((p, w, h, n, up, light, anchor))
    trunk = [Vector((rng.gauss(0, 0.05) * k / 10, rng.gauss(0, 0.05) * k / 10, -0.15 + (H + 0.15) * k / 10)) for k in range(11)]
    tr = H * 0.018
    tube(bark, trunk, [tr * (1 - 0.9 * k / 10) for k in range(11)], LOD_SIDES[lod])
    base = H * rng.uniform(0.18, 0.28)
    R = W * 0.5
    spacing = 0.55
    z = base
    wh = 0
    while z < H - 0.4:
        rel = (z - base) / (H - base)
        rad = R * (1 - rel) ** 0.95 + 0.35
        n_br = 6
        for b in range(n_br):
            a = b * 2 * math.pi / n_br + wh * 0.7 + rng.uniform(-0.25, 0.25)
            d = Vector((math.cos(a), math.sin(a), 0))
            L = rad * rng.uniform(0.85, 1.05)
            droop = rng.uniform(0.15, 0.35)
            pts = [Vector((0, 0, z)), Vector((0, 0, z)) + d * L * 0.5 - Vector((0, 0, droop * 0.3)),
                   Vector((0, 0, z)) + d * L - Vector((0, 0, droop * L * 0.3)) + Vector((0, 0, 0.15))]
            if lod == 0:
                tube(bark, pts, [tr * (1 - rel) * 0.45 + 0.02, 0.025, 0.01], 3)
            # cartes : nappes d'aiguilles le long de la branche, inclinées
            k_cards = 3
            for c in range(k_cards):
                t = (c + 0.6) / k_cards
                p = pts[0].lerp(pts[2], t) + Vector((0, 0, 0.05))
                s = max(0.9, L * 0.75) * (1 - 0.25 * t)
                n = (Vector((0, 0, 1)) * 0.75 + d * 0.35 + Vector((rng.gauss(0, 0.2), rng.gauss(0, 0.2), 0))).normalized()
                outward = d + Vector((0, 0, 0.6))
                add_card(p, s, s * 0.8, n, d, outward)
                # carte verticale pour épaissir la silhouette
                add_card(p, s * 0.9, s * 0.6, d.cross(Vector((0, 0, 1))), Vector((0, 0, 1)), outward)
        z += spacing * rng.uniform(0.85, 1.15)
        wh += 1
    # cime
    add_card(Vector((0, 0, H - 0.6)), 1.4, 1.6, Vector((1, 0, 0)), Vector((0, 0, 1)), Vector((0, 0, 1)))
    add_card(Vector((0, 0, H - 0.6)), 1.4, 1.6, Vector((0, 1, 0)), Vector((0, 0, 1)), Vector((0, 0, 1)))
    emit_cards(leaves, cards0, lod, None, int(len(cards0) * LOD_CARD_RATIO[lod] * spec.get("_lod_mult", {}).get(lod, 1.0)))
    return [bark, leaves]


def b_cypress(spec, lod):
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    bark = Part(material("Bark_Oak", False))
    leaves = Part(material("Leaves_Cypress", True))
    # Feuillage tiré au LOD0 puis réduit (emit_cards) : même silhouette à tous les LOD.
    cards0 = []

    def add_card(p, w, h, n, up, light, anchor="center"):
        cards0.append((p, w, h, n, up, light, anchor))
    trunk = [Vector((0, 0, -0.1)), Vector((0, 0, H * 0.4)), Vector((0, 0, H * 0.92))]
    tube(bark, trunk, [H * 0.016, H * 0.011, 0.03], LOD_SIDES[lod])
    R = W * 0.5
    count = 640
    size = 1.5
    for k in range(count):
        zr = rng.random() ** 0.85
        z = H * (0.06 + 0.9 * zr)
        prof = math.sin(math.pi * min(1.0, (zr + 0.08) / 1.08)) ** 0.6 * (1 - 0.35 * zr)
        rad = R * prof * rng.uniform(0.35, 0.95)
        a = rng.uniform(0, 2 * math.pi)
        d = Vector((math.cos(a), math.sin(a), 0))
        p = Vector((0, 0, z)) + d * rad
        n = (d + Vector((rng.gauss(0, 0.5), rng.gauss(0, 0.5), rng.gauss(0, 0.3)))).normalized()
        add_card(p, size * 0.75, size * 1.2, n, Vector((0, 0, 1)), d + Vector((0, 0, 0.3)))
    emit_cards(leaves, cards0, lod, None, int(len(cards0) * LOD_CARD_RATIO[lod] * spec.get("_lod_mult", {}).get(lod, 1.0)))
    return [bark, leaves]


def _ring_cards(part, rng, n, radius, h, w, tilt=0.0, z0=0.0, bottom=True):
    """Cartes verticales disposées en étoile (plantes, herbes)."""
    for i in range(n):
        a = i * math.pi / n + rng.uniform(-0.2, 0.2)
        d = Vector((math.cos(a), math.sin(a), 0))
        off = Vector((rng.uniform(-radius, radius), rng.uniform(-radius, radius), 0))
        nrm = d.cross(Vector((0, 0, 1)))
        nrm = (nrm + Vector((0, 0, tilt))).normalized()
        c = Vector((0, 0, z0 + h * 0.5)) + off
        card(part, c, w, h, nrm, Vector((0, 0, 1)), Vector((0, 0, 1)) + nrm * 0.3)


def _plant(spec, lod, tex, n_by_lod, wfac=1.0, tilt=0.0, spread=0.12):
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    part = Part(material(tex, True))
    _ring_cards(part, rng, n_by_lod[lod], spread * W, H, W * wfac, tilt)
    return [part]


def b_grass_short(spec, lod): return _plant(spec, lod, "Plant_Grass", {0: 4, 1: 3, 2: 2})
def b_grass_tall(spec, lod): return _plant(spec, lod, "Plant_Grass", {0: 5, 1: 3, 2: 2})
def b_grass_wispy_short(spec, lod): return _plant(spec, lod, "Plant_GrassDry", {0: 4, 1: 3, 2: 2})
def b_grass_wispy_tall(spec, lod): return _plant(spec, lod, "Plant_GrassDry", {0: 5, 1: 3, 2: 2})
def b_reed(spec, lod): return _plant(spec, lod, "Plant_Reed", {0: 6, 1: 3, 2: 2}, spread=0.18)
def b_wheat(spec, lod): return _plant(spec, lod, "Plant_Wheat", {0: 8, 1: 4, 2: 2}, spread=0.3)
def b_mullein(spec, lod): return _plant(spec, lod, "Plant_Mullein", {0: 3, 1: 2, 2: 1}, spread=0.03)


CROPS = {  # texture, nb de rangs par parcelle de 4 m, cartes transverses par rang, hauteur relative des cartes
    "wheat": ("Plant_Wheat", 6, 0, 1.0), "barley": ("Plant_Barley", 6, 0, 1.0),
    "corn": ("Plant_Corn", 5, 3, 1.0), "sunflower": ("Plant_Sunflower", 5, 3, 1.0),
    "rapeseed": ("Plant_Rapeseed", 6, 0, 1.0), "vine": ("Plant_Vine", 2, 0, 0.78),
}


def b_crop(spec, lod):
    """Parcelle de culture modulaire (carré de ~4 m, rangs parallèles à X) : posée en
    pavage par le générateur sur toute la surface d'un champ."""
    H, W, r = P(spec)
    tex, rows, cross, hfac = CROPS[spec["crop"]]
    rng = random.Random(spec["seed"])
    part = Part(material(tex, True))
    posts = Part(material("Bark_Dark", False))
    n_rows = {0: rows, 1: max(2, rows // 2), 2: max(1, rows // 3)}[lod]
    L = W
    for k in range(n_rows):
        y = -W / 2 + W * (k + 0.5) / n_rows
        seg = {0: 2, 1: 1, 2: 1}[lod]
        for q in range(seg):
            x0 = -L / 2 + L * q / seg
            card(part, Vector((x0 + L / seg / 2, y + rng.uniform(-0.06, 0.06), H * hfac * 0.5)), L / seg, H * hfac,
                 Vector((0, 1, 0)), Vector((0, 0, 1)), Vector((0, 0, 1)) + Vector((0, 1, 0)) * 0.3)
        if lod == 0:
            for c in range(cross):
                x = -L / 2 + L * (c + 0.5) / cross + rng.uniform(-0.3, 0.3)
                card(part, Vector((x, y, H * 0.5)), W / n_rows * 0.9, H, Vector((1, 0, 0)), Vector((0, 0, 1)),
                     Vector((0, 0, 1)))
        if spec["crop"] == "vine" and lod < 2:  # piquets de palissage
            for q in range(3):
                x = -L / 2 + 0.2 + q * (L - 0.4) / 2
                tube(posts, [Vector((x, y, -0.1)), Vector((x, y, H))], [0.04, 0.035], 4)
    parts = [posts, part] if spec["crop"] == "vine" else [part]
    # Couvert (retour propriétaire du 23/11/2026 : champs lus comme des rectangles) :
    # plan horizontal bas texturé (rangs, sillons, fleurs) pour que la parcelle se
    # lise comme une culture continue. Présent aussi au LOD0 (retour du 25/11/2026 :
    # sans lui, les parcelles proches, encore au LOD0, formaient un « carré vide »
    # au milieu du champ).
    top = Part(material("Crop_Top_" + spec["crop"].capitalize(), False))
    z = min(H * hfac * 0.45, 0.5)   # bas : pas de « plateau » visible en bordure de champ
    top.quad(Vector((-L / 2, -W / 2, z)), Vector((L / 2, -W / 2, z)), Vector((L / 2, W / 2, z)),
             Vector((-L / 2, W / 2, z)), [(0, 0), (1, 0), (1, 1), (0, 1)], Vector((0, 0, 1)))
    parts.append(top)
    return parts


def b_fern(spec, lod):
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    part = Part(material("Plant_Fern", True))
    n = {0: 6, 1: 3, 2: 2}[lod]
    for i in range(n):  # frondes inclinées vers l'extérieur
        a = i * 2 * math.pi / n + rng.uniform(-0.2, 0.2)
        d = Vector((math.cos(a), math.sin(a), 0))
        c = d * W * 0.22 + Vector((0, 0, H * 0.45))
        nrm = (d * -0.55 + Vector((0, 0, 1)) * 0.0 + d.cross(Vector((0, 0, 1))) * 0.8).normalized()
        card(part, c, W * 0.6, H, nrm, Vector((0, 0, 1)) + d * 0.5, Vector((0, 0, 1)))
    return [part]


def _blob(part, rng, center, radii, n, size, outward_c):
    for k in range(n):
        v = Vector((rng.gauss(0, 1), rng.gauss(0, 1), abs(rng.gauss(0, 1)) * 0.8))
        v = v.normalized() * (rng.random() ** 0.35)
        p = center + Vector((v.x * radii[0], v.y * radii[1], v.z * radii[2]))
        out = p - outward_c
        n_ = (out.normalized() + Vector((rng.gauss(0, 0.7), rng.gauss(0, 0.7), rng.gauss(0, 0.7)))).normalized()
        card(part, p, size, size, n_, Vector((0, 0, 1)), out + Vector((0, 0, 0.5)))


def _bush(spec, lod, tex):
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    stems = Part(material("Bark_Dark", False))
    part = Part(material(tex, True))
    if lod == 0:
        for i in range(5):
            a = i * 1.26
            tube(stems, [Vector((0, 0, 0)), Vector((math.cos(a) * W * 0.2, math.sin(a) * W * 0.2, H * 0.55))], [0.03, 0.012], 3)
    n = {0: 70, 1: 26, 2: 10}[lod]
    s = {0: 0.75, 1: 1.1, 2: 1.6}[lod] * W / 1.8
    _blob(part, rng, Vector((0, 0, H * 0.25)), (W * 0.38, W * 0.38, H * 0.6), n, s, Vector((0, 0, 0)))
    return [stems, part]


def b_bush(spec, lod): return _bush(spec, lod, "Leaves_Bush")
def b_bush_flowers(spec, lod): return _bush(spec, lod, "Leaves_BushFlowers")


def b_lily(spec, lod):
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    pads = Part(material("Plant_LilyPad", True))
    flw = Part(material("Plant_LilyFlower", True))
    n = {0: 12, 1: 7, 2: 4}[lod]
    for k in range(n):
        a = k * 2.399 + rng.uniform(-0.3, 0.3)
        rr = W * 0.42 * math.sqrt((k + 0.5) / n)
        c = Vector((math.cos(a) * rr, math.sin(a) * rr, 0.015 + 0.002 * k))
        s = rng.uniform(0.26, 0.4) * {0: 1, 1: 1.2, 2: 1.5}[lod]
        rot = rng.uniform(0, 2 * math.pi)
        card(pads, c, s, s, Vector((0, 0, 1)), Vector((math.cos(rot), math.sin(rot), 0)), Vector((0, 0, 1)))
    nf = {0: 2, 1: 1, 2: 1}[lod]
    for k in range(nf):
        a, rr = rng.uniform(0, 2 * math.pi), W * 0.25 * rng.random()
        c = Vector((math.cos(a) * rr, math.sin(a) * rr, 0.06))
        card(flw, c, 0.16, 0.16, Vector((0, 0, 1)), Vector((1, 0, 0)), Vector((0, 0, 1)))
        if lod == 0:
            for q in (Vector((1, 0, 0)), Vector((0, 1, 0))):
                card(flw, c + Vector((0, 0, 0.04)), 0.14, 0.1, q, Vector((0, 0, 1)), Vector((0, 0, 1)))
    return [pads, flw]


def _rock_mesh(part, rng, subdiv, scale, noise_amp, seed, flat_bottom=True, strata=0.0):
    """Icosphère déplacée par bruit, base aplatie, UV par projection dominante."""
    # icosphère par subdivisions
    t = (1 + 5 ** 0.5) / 2
    V = [Vector(v).normalized() for v in [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t),
                                          (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]]
    F = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6),
         (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10),
         (8, 6, 7), (9, 8, 1)]
    for _ in range(subdiv):
        mid = {}
        nf = []

        def m(a, b):
            k = (min(a, b), max(a, b))
            if k not in mid:
                V.append(((V[a] + V[b]) * 0.5).normalized())
                mid[k] = len(V) - 1
            return mid[k]
        for a, b, c in F:
            ab, bc, ca = m(a, b), m(b, c), m(c, a)
            nf += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        F = nf
    off = Vector((seed * 0.731, seed * 0.317, seed * 0.113))
    out = []
    for v in V:
        n1 = noise.fractal(v * 1.3 + off, 0.5, 2.0, 4)
        n2 = noise.noise(v * 4.0 + off) * 0.35
        d = 1.0 + noise_amp * (n1 + n2)
        p = Vector((v.x * scale[0], v.y * scale[1], v.z * scale[2])) * d
        if strata:
            p.z += strata * math.sin(p.z * 9.0 + n1 * 3) * 0.05 * scale[2]
        out.append(p)
    if flat_bottom:
        zmin_cut = -scale[2] * 0.25
        for p in out:
            if p.z < zmin_cut:
                p.z = zmin_cut + (p.z - zmin_cut) * 0.15
    zmin = min(p.z for p in out)
    for p in out:
        p.z -= zmin + 0.04 * scale[2]   # légèrement enterré
    base = len(part.v)
    part.v += out
    for a, b, c in F:
        pa, pb, pc = out[a], out[b], out[c]
        n = (pb - pa).cross(pc - pa)
        ax = max(range(3), key=lambda i: abs(n[i]))
        def uv(p):
            return ((p.y, p.z) if ax == 0 else (p.x, p.z) if ax == 1 else (p.x, p.y))
        part.f.append((base + a, base + b, base + c))
        part.uv.append([tuple(x * 0.5 for x in uv(pa)), tuple(x * 0.5 for x in uv(pb)), tuple(x * 0.5 for x in uv(pc))])
        part.cn.append(None)


def b_rock(spec, lod):
    H, W, r = P(spec)
    part = Part(material("Rock_Mossy" if spec["seed"] % 2 else "Rock_Grey", False))
    _rock_mesh(part, r, {0: 3, 1: 2, 2: 1}[lod], (W * 0.5, W * 0.4, H * 0.62), 0.22, spec["seed"])
    return [part]


def b_pebble_round(spec, lod):
    H, W, r = P(spec)
    part = Part(material("Rock_Grey", False))
    _rock_mesh(part, r, {0: 2, 1: 1, 2: 1}[lod], (W * 0.5, W * 0.38, H * 0.6), 0.12, spec["seed"])
    return [part]


def b_pebble_square(spec, lod):
    H, W, r = P(spec)
    part = Part(material("Rock_Ochre", False))
    _rock_mesh(part, r, {0: 2, 1: 1, 2: 1}[lod], (W * 0.5, W * 0.35, H * 0.55), 0.3, spec["seed"])
    return [part]


def b_standing_stone(spec, lod):
    H, W, r = P(spec)
    part = Part(material("Rock_Grey", False))
    _rock_mesh(part, r, {0: 3, 1: 2, 2: 1}[lod], (W * 0.5, W * 0.28, H * 0.55), 0.12, spec["seed"], strata=0.0)
    return [part]


def b_spire(spec, lod):
    """Aiguille rocheuse : colonne à profil effilé, bombements et strates."""
    H, W, r = P(spec)
    rng = random.Random(spec["seed"])
    # NPK-02 (22/12/2026) : `tex` choisit la roche (Rock_Basalt : aiguilles noires des Neuf Pics).
    part = Part(material(spec.get("tex", "Rock_Red"), False))
    sides, rings = {0: (20, 34), 1: (12, 17), 2: (8, 8)}[lod]
    off = Vector((spec["seed"] * 0.37, spec["seed"] * 0.11, 0))
    base = len(part.v)
    lean = Vector((rng.gauss(0, 0.06), rng.gauss(0, 0.06), 0))
    for k in range(rings + 1):
        t = k / rings
        z = -0.3 + (H + 0.3) * t
        # colonne : flancs presque verticaux, rétrécissement surtout au sommet
        prof = 0.55 + 0.45 * (1 - t) ** 1.6 - 0.35 * max(0.0, t - 0.82) / 0.18
        for s in range(sides):
            a = 2 * math.pi * s / sides
            v = Vector((math.cos(a), math.sin(a), 0))
            n1 = noise.fractal(Vector((v.x * 2.2, v.y * 2.2, t * 1.6)) + off, 0.65, 2.0, 5)
            fiss = 0.12 * noise.noise(Vector((v.x * 7, v.y * 7, t * 0.8)) + off)   # fissures verticales
            ledge = 0.05 * math.floor(noise.noise(Vector((0, 0, t * 6)) + off) * 3)  # corniches
            rr = W * 0.5 * prof * (1 + 0.32 * n1 + fiss + ledge)
            part.v.append(Vector((v.x * rr, v.y * rr * 0.82, z)) + lean * z)
    for k in range(rings):
        for s in range(sides):
            s2 = (s + 1) % sides
            i0, i1 = base + k * sides + s, base + k * sides + s2
            i2, i3 = base + (k + 1) * sides + s2, base + (k + 1) * sides + s
            u0, u1 = s / sides * 4, (s + 1) / sides * 4
            v0, v1 = k / rings * H / 6, (k + 1) / rings * H / 6
            part.f.append((i0, i1, i2, i3))
            part.uv.append([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
            part.cn.append(None)
    top = len(part.v)
    part.v.append(Vector((0, 0, H * 1.005)) + lean * H)
    for s in range(sides):
        s2 = (s + 1) % sides
        part.f.append((base + rings * sides + s, base + rings * sides + s2, top))
        part.uv.append([(0, 0), (1, 0), (0.5, 1)])
        part.cn.append(None)
    return [part]


KIT_STYLES = {
    # Correspondance matériau du kit -> texture de l'atelier (style « Marches » et « hameau »).
    "plank": {"MI_Plaster": "Wood_Plank", "MI_UnevenBrick": "Wood_Plank", "MI_WoodTrim": "Wood_Dark",
              "MI_Brick": "Stone_Wall", "MI_RockTrim": "Stone_Wall", "MI_RoundTiles": "Shingle"},
    "drystone": {"MI_Plaster": "Stone_Wall", "MI_UnevenBrick": "Stone_Wall", "MI_WoodTrim": "Wood_Dark",
                 "MI_Brick": "Stone_Wall", "MI_RockTrim": "Stone_Wall", "MI_RoundTiles": "Thatch"},
    # Atelier décors T4 (n° 156) : maisons de brique rouge de Dis.
    "redbrick": {"MI_Plaster": "Brick_Red", "MI_UnevenBrick": "Brick_Red", "MI_WoodTrim": "Wood_Dark",
                 "MI_Brick": "Brick_Red", "MI_RockTrim": "Stone_Carved", "MI_RoundTiles": "Shingle"},
    # Atelier décors T2 (n° 239, 240) : pierre ocre orangé de Magistrya (grès, brique ocre).
    "sandstone": {"MI_Plaster": "Stone_Sandstone", "MI_UnevenBrick": "Stone_Sandstone", "MI_WoodTrim": "Wood_Dark",
                  "MI_Brick": "Stone_Sandstone", "MI_RockTrim": "Stone_Sandstone", "MI_RoundTiles": "Shingle_Slate"},
    "ochrebrick": {"MI_Plaster": "Brick_Ochre", "MI_UnevenBrick": "Brick_Ochre", "MI_WoodTrim": "Wood_Dark",
                   "MI_Brick": "Brick_Ochre", "MI_RockTrim": "Stone_Sandstone", "MI_RoundTiles": "Shingle_Slate"},
    # Atelier décors T2 (n° 92) : ardoise bleue des villes de l'Empire.
    "slate": {"MI_Plaster": "Plaster", "MI_UnevenBrick": "Stone_Wall", "MI_WoodTrim": "Wood_Dark",
              "MI_Brick": "Stone_Wall", "MI_RockTrim": "Stone_Wall", "MI_RoundTiles": "Shingle_Slate"},
}


def b_derive(spec, lod):
    """Pièce de kit dérivée : géométrie exacte de la pièce source (emboîtement garanti),
    matériaux de l'atelier selon le style, UV refaites par projection en mètres."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(PROPS, spec["source"] + ".gltf"))
    new = [o for o in bpy.data.objects if o not in before]
    mapping = KIT_STYLES[spec["style"]]
    parts = {}
    for o in new:
        if o.type != "MESH":
            continue
        me = o.data
        mw = o.matrix_world
        uvl = me.uv_layers.active
        for poly in me.polygons:
            src = me.materials[poly.material_index].name.split(".")[0] if me.materials else "MI_Plaster"
            tex = mapping.get(src, "Wood_Dark")
            if tex not in parts:
                parts[tex] = Part(material(tex, False))
                parts[tex].smooth = False
            pt = parts[tex]
            co = [mw @ me.vertices[me.loops[l].vertex_index].co for l in poly.loop_indices]
            n = (mw.to_3x3() @ poly.normal)
            ax = max(range(3), key=lambda i: abs(n[i]))
            i0 = len(pt.v)
            pt.v += co
            pt.f.append(tuple(range(i0, i0 + len(co))))
            sc = 0.5 if tex in ("Shingle", "Thatch") else 1.0
            pt.uv.append([((c.y, c.z) if ax == 0 else (c.x, c.z) if ax == 1 else (c.x, c.y)) for c in co])
            pt.uv[-1] = [(u * sc, v * sc) for u, v in pt.uv[-1]]
            pt.cn.append(None)
    for o in new:
        bpy.data.objects.remove(o, do_unlink=True)
    return list(parts.values())


BUILDERS = {k[2:]: v for k, v in dict(globals()).items() if k.startswith("b_") and callable(v)}
sys.path.insert(0, HERE)
import decor_props  # noqa: E402  (props : mobilier, objets, extérieurs, militaire)
BUILDERS.update(decor_props.register({"Part": Part, "material": material, "tube": tube, "card": card}))


# ======================================================================= export
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _MATS.clear()


def export(ob, path, alpha_mats, emissive_over=None):
    for o in bpy.context.scene.objects:
        o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    # Tissus au vent (12/12/2026) : COLOR_0 exporté seulement pour les meshes qui portent
    # des poids de flottement ; les autres exports restent identiques (pas de COLOR_0).
    extra = {}
    if ob.type == "MESH" and len(ob.data.color_attributes) > 0:
        extra["export_vertex_color"] = "ACTIVE"
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLTF_SEPARATE", use_selection=True,
                              export_materials="EXPORT", export_keep_originals=True, export_yup=True,
                              export_apply=True, export_texcoords=True, export_normals=True, **extra)
    # Post-traitement : feuillages en MASK (le moteur découpe à 0,5), URI nus.
    with open(path, encoding="utf-8") as f:
        g = json.load(f)
    for m in g.get("materials", []):
        if m.get("name") in alpha_mats:
            m["alphaMode"] = "MASK"
            m["alphaCutoff"] = 0.5
        m["doubleSided"] = True
        tex = m.get("name", "").replace("MI_Decor_", "")
        # Playtest PAN-03 (20/12/2026 soir) : `emissive` d'une fiche (texture -> intensité)
        # allume un matériau pour ce seul prop (vitre de la lanterne des poteaux), sans
        # toucher les autres objets qui partagent la texture (fioles, vitraux…).
        k = (emissive_over or {}).get(tex, EMISSIVE.get(tex))
        if k is not None:
            m["emissiveFactor"] = [k, k, k]
        if tex in TRANSMISSION:
            m.setdefault("extensions", {})["KHR_materials_transmission"] = {"transmissionFactor": TRANSMISSION[tex]}
            used = g.setdefault("extensionsUsed", [])
            if "KHR_materials_transmission" not in used:
                used.append("KHR_materials_transmission")
    for im in g.get("images", []):
        if "uri" in im:
            im["uri"] = os.path.basename(im["uri"].replace("\\", "/"))
    g.setdefault("asset", {})["generator"] = "LCDLLN atelier décors (build_decor.py)"
    with open(path, "w", encoding="utf-8") as f:
        json.dump(g, f, indent=1, ensure_ascii=False)


def normalize_dims(objs, target_h, width_range):
    """Met le LOD0 à la hauteur cible (facteur uniforme), ramène sa largeur X dans la
    cote (facteur horizontal) et borne le dessous à -0,3 m (racines, cartes pendantes) ;
    mêmes facteurs pour tous les LOD."""
    zs = [v.co.z for v in objs[0].data.vertices]
    f = target_h / max(1e-6, max(zs))
    xs = [v.co.x * f for v in objs[0].data.vertices]
    w = max(xs) - min(xs)
    lo, hi = width_range
    fx = 1.0 if lo <= w <= hi else (hi / w if w > hi else lo / w)
    for ob in objs:
        for v in ob.data.vertices:
            v.co = Vector((v.co.x * f * fx, v.co.y * f * fx, max(v.co.z * f, -0.3)))
        ob.data.update()
    return f


def _bounds(ob):
    xs = [v.co.x for v in ob.data.vertices]
    ys = [v.co.y for v in ob.data.vertices]
    zs = [v.co.z for v in ob.data.vertices]
    return (min(xs), max(xs)), (min(ys), max(ys)), (min(zs), max(zs))


def fit_bbox(objs, ref):
    """Remplaçant d'un asset existant : recale le LOD0 sur la boîte glTF de référence
    (pivot compris) par une mise à l'échelle et une translation par axe ; facteurs
    bornés à [0,8 ; 1,25] (au-delà, l'écart reste signalé par validate_decor.py).
    glTF -> Blender : X = X, Y_blender = -Z_gltf, Z_blender = Y_gltf."""
    (x0, x1), (y0, y1), (z0, z1) = _bounds(objs[0])
    want = ((ref[0], ref[1]), (-ref[5], -ref[4]), (ref[2], ref[3]))
    have = ((x0, x1), (y0, y1), (z0, z1))
    sc, off = [], []
    for (h0, h1), (w0, w1) in zip(have, want):
        k = (w1 - w0) / (h1 - h0) if h1 - h0 > 1e-6 else 1.0
        k = min(1.25, max(0.8, k))
        sc.append(k)
        off.append(((w0 + w1) - k * (h0 + h1)) / 2)
    for ob in objs:
        for v in ob.data.vertices:
            v.co = Vector((v.co.x * sc[0] + off[0], v.co.y * sc[1] + off[1], v.co.z * sc[2] + off[2]))
        ob.data.update()


def center_xy(objs):
    """Nouveau prop : origine au centre de la base (X, Y) du LOD0."""
    (x0, x1), (y0, y1), _ = _bounds(objs[0])
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    for ob in objs:
        for v in ob.data.vertices:
            v.co = Vector((v.co.x - cx, v.co.y - cy, v.co.z))
        ob.data.update()


def decimate_to(ob, budget):
    """Ramène un LOD sous son budget de triangles (Decimate « collapse », UV gardées)."""
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    if tris <= budget:
        return
    mod = ob.modifiers.new("dec", "DECIMATE")
    mod.ratio = budget / tris * 0.92
    for o in bpy.context.scene.objects:
        o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=mod.name)


def _bb_render_view(sc, cam, view, mn, mx, maxd, res, path):
    """Rendu orthographique d'UNE vue du billboard (fond transparent) dans \\p path.

    \\param view "front" (caméra au sud, regarde +Y : largeur = étendue X) ou "side"
                 (caméra à l'est, regarde -X : largeur = étendue Y, +Y à droite)
    \\param maxd côté de la caméra orthographique (m), commun aux deux vues (même échelle)
    \return largeur de la vue (m)
    """
    c = (mn + mx) * 0.5
    if view == "front":
        w = mx.x - mn.x
        cam.location = (c.x, mn.y - 50, c.z)
        cam.rotation_euler = (math.radians(90), 0, 0)
    else:
        w = mx.y - mn.y
        cam.location = (mx.x + 50, c.y, c.z)
        cam.rotation_euler = (math.radians(90), 0, math.radians(90))
    cam.data.ortho_scale = maxd
    # Cadrage : la caméra couvre maxd × maxd ; l'image est rognée à la largeur de la vue
    # et à la hauteur de l'objet (même facteur 1,04 de marge que l'ancien rendu).
    h = mx.z - mn.z
    sc.render.resolution_x = max(64, int(round(res * w * 1.04 / maxd)))
    sc.render.resolution_y = max(64, int(round(res * h * 1.04 / maxd)))
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    return w


def _bb_albedo_materials(ob):
    """Remplace, pour le rendu du billboard, les matériaux de \\p ob par une émission de
    leur couleur de base (découpe alpha conservée) : la texture porte l'albédo pur et le
    moteur éclaire le billboard une seule fois, comme l'arbre maillé.

    Effet de bord : réaffecte les emplacements de matériaux de \\p ob à des copies
    (« <nom>_bbalbedo ») ; l'objet n'est plus exporté ensuite (il l'a déjà été).
    """
    for slot in ob.material_slots:
        src = slot.material
        if src is None or not src.use_nodes:
            continue
        m = src.copy()
        m.name = src.name + "_bbalbedo"
        nt = m.node_tree
        bsdf = next((n for n in nt.nodes if n.bl_idname == "ShaderNodeBsdfPrincipled"), None)
        out = next((n for n in nt.nodes if n.bl_idname == "ShaderNodeOutputMaterial"), None)
        if bsdf is None or out is None:
            continue
        emi = nt.nodes.new("ShaderNodeEmission")
        emi.inputs["Strength"].default_value = 1.0
        base = bsdf.inputs["Base Color"]
        if base.links:
            nt.links.new(base.links[0].from_socket, emi.inputs["Color"])
        else:
            emi.inputs["Color"].default_value = base.default_value
        transp = nt.nodes.new("ShaderNodeBsdfTransparent")
        mix = nt.nodes.new("ShaderNodeMixShader")
        alpha = bsdf.inputs["Alpha"]
        if alpha.links:
            nt.links.new(alpha.links[0].from_socket, mix.inputs["Fac"])
        else:
            mix.inputs["Fac"].default_value = alpha.default_value
        nt.links.new(transp.outputs["BSDF"], mix.inputs[1])
        nt.links.new(emi.outputs["Emission"], mix.inputs[2])
        nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])
        slot.material = m


def render_billboard(ob, spec_id):
    """Texture du billboard : DEUX rendus orthographiques côte à côte (atlas).

    Correction du 02/12/2026 (silhouette lointaine différente de l'arbre) : avant, la
    seule vue de face était plaquée sur les deux plans croisés ; vu de biais, on voyait
    deux fois la même image. La moitié gauche de l'atlas est la vue de face (plan X),
    la droite la vue de profil (plan Y). Éclairage neutre (sans ciel ni
    soleil, matériaux en émission : _bb_albedo_materials) : la texture porte l'albédo pur et
    le moteur éclaire une seule fois (avant : soleil cuit dans la texture, billboard plus
    sombre que l'arbre).

    \return (nom de la texture, centre de la boîte, (largeur face, largeur profil), hauteur), en m
    Effet de bord : écrit T_Decor_BB_<id>.png dans PROPS, ajoute caméra et monde à la scène.
    """
    sc = bpy.context.scene
    bb = [ob.matrix_world @ Vector(c) for c in ob.bound_box]
    mn = Vector((min(p.x for p in bb), min(p.y for p in bb), min(p.z for p in bb)))
    mx = Vector((max(p.x for p in bb), max(p.y for p in bb), max(p.z for p in bb)))
    maxd = max(mx.x - mn.x, mx.y - mn.y, mx.z - mn.z) * 1.04
    res = 512
    cam_d = bpy.data.cameras.new("bbcam")
    cam_d.type = "ORTHO"
    cam = bpy.data.objects.new("bbcam", cam_d)
    sc.collection.objects.link(cam)
    sc.camera = cam
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.0
    sc.world = world
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 24
    sc.cycles.seed = 0
    sc.cycles.use_denoising = False
    sc.cycles.transparent_max_bounces = 16
    sc.render.film_transparent = True
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.view_settings.view_transform = "Standard"
    for o in sc.objects:
        o.hide_render = o.type == "MESH" and o != ob
    _bb_albedo_materials(ob)
    tex = f"T_Decor_BB_{spec_id}.png"
    paths = [os.path.join(PROPS, f"_bb_{v}_{spec_id}.png") for v in ("front", "side")]
    widths = [_bb_render_view(sc, cam, v, mn, mx, maxd, res, pth) for v, pth in zip(("front", "side"), paths)]
    # Atlas : face | profil, alpha binaire (découpe, sans franges).
    imgs = [bpy.data.images.load(pth) for pth in paths]
    hh = max(i.size[1] for i in imgs)
    ww = sum(i.size[0] for i in imgs)
    split = imgs[0].size[0] / ww   # part de l'atlas occupée par la vue de face (UV)
    atlas = np.zeros((hh, ww, 4), np.float32)
    x0 = 0
    for im in imgs:
        w_, h_ = im.size
        px = np.array(im.pixels[:], np.float32).reshape(h_, w_, 4)
        atlas[:h_, x0:x0 + w_] = px
        x0 += w_
    atlas[..., 3] = (atlas[..., 3] > 0.45).astype(np.float32)
    out = bpy.data.images.new("bb_atlas_" + spec_id, ww, hh, alpha=True)
    out.pixels = atlas.ravel().tolist()
    out.filepath_raw = os.path.join(PROPS, tex)
    out.file_format = "PNG"
    out.save()
    for im, pth in zip(imgs, paths):
        bpy.data.images.remove(im)
        os.remove(pth)
    c = (mn + mx) * 0.5
    qw = tuple(w * 1.04 for w in widths)
    qh = (mx.z - mn.z) * 1.04
    return tex, c, (qw[0], qw[1], split), qh


def billboard_object(spec_id, tex, c, qw, qh):
    """Deux plans croisés texturés par l'atlas de render_billboard.

    \\param qw (largeur plan X, largeur plan Y, part de l'atlas occupée par la vue de face)
    \return (objet Blender, nom du matériau)
    """
    m = bpy.data.materials.new(f"MI_Decor_BB_{spec_id}")
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"] if "Principled BSDF" in nt.nodes else nt.nodes.new("ShaderNodeBsdfPrincipled")
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = bpy.data.images.load(os.path.join(PROPS, tex), check_existing=True)
    nt.links.new(t.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(t.outputs["Alpha"], bsdf.inputs["Alpha"])
    bsdf.inputs["Roughness"].default_value = 0.85
    part = Part(m)
    z0 = c.z - qh * 0.5
    wx, wy, split = qw
    for axis, w, (u0, u1) in ((Vector((1, 0, 0)), wx, (0.0, split)), (Vector((0, 1, 0)), wy, (split, 1.0))):
        n = axis.cross(Vector((0, 0, 1)))
        a, b = Vector((c.x, c.y, 0)) - axis * w * 0.5, Vector((c.x, c.y, 0)) + axis * w * 0.5
        part.quad(a + Vector((0, 0, z0)), b + Vector((0, 0, z0)), b + Vector((0, 0, z0 + qh)), a + Vector((0, 0, z0 + qh)),
                  [(u0, 0), (u1, 0), (u1, 1), (u0, 1)], Vector((0, 0, 1)) + n * 0.25)
    return to_object(spec_id + "_BB", [part]), m.name


def build(spec, do_bb=True):
    reset()
    fn = BUILDERS[spec["builder"]]
    rng = random.Random(spec["seed"] * 31)
    h_target = rng.uniform(spec["height_m"][0] * 0.95 + spec["height_m"][1] * 0.05,
                           spec["height_m"][1] * 0.9 + spec["height_m"][0] * 0.1)
    budget = json.load(open(SPECS, encoding="utf-8"))["budgets"][spec["budget"]]
    spec = dict(spec)
    for attempt in range(6):  # budget adaptatif : moins de cartes si dépassement
        objs = [to_object(spec["id"] + ("" if lod == 0 else f"_LOD{lod}"), fn(spec, lod)) for lod in range(3)]
        tris = [sum(len(p.vertices) - 2 for p in o.data.polygons) for o in objs]
        # Props (cote exacte, sans cartes) : pas de réessai, le contrôle signale l'écart.
        if all(t <= b for t, b in zip(tris, budget)) or spec.get("exact") or attempt == 5:
            break
        # LOD0 hors budget : moins de cartes partout (comportement historique). LOD réduit
        # seul hors budget : moins de cartes pour CE niveau seulement (le LOD0 ne bouge pas).
        if tris[0] > budget[0]:
            spec["_leaf_mult"] = spec.get("_leaf_mult", 1.0) * 0.9
        else:
            lm = dict(spec.get("_lod_mult", {}))
            for lod in (1, 2):
                if tris[lod] > budget[lod]:
                    lm[lod] = lm.get(lod, 1.0) * 0.9
            spec["_lod_mult"] = lm
        reset()
    if not spec.get("exact"):  # les props sont modélisés à la cote exacte
        normalize_dims(objs, h_target, spec["width_m"])
    elif spec.get("bbox_ref"):
        fit_bbox(objs, spec["bbox_ref"])
    elif spec.get("keep_origin"):
        # 13/12/2026 — pièce posée par rotation autour d'un centre commun (secteur du dais de
        # l'Oracle) : repère de l'objet entier conservé, ni recentrage ni base au sol.
        pass
    elif not spec.get("part"):
        # Pièces d'un objet à deux états (`part` : base ou mobile) : repère de l'objet
        # entier conservé tel quel, la charnière doit tomber au même endroit partout.
        center_xy(objs)
    for lod, ob in enumerate(objs):
        decimate_to(ob, budget[lod])
    alpha = {m.name for m in bpy.data.materials if any(l.to_socket.name == "Alpha" for l in m.node_tree.links)}
    report = {"id": spec["id"], "lods": []}
    for lod, ob in enumerate(objs):
        name = spec["id"] + ("" if lod == 0 else f"_LOD{lod}")
        export(ob, os.path.join(PROPS, name + ".gltf"), alpha, spec.get("emissive"))
        report["lods"].append(sum(len(p.vertices) - 2 for p in ob.data.polygons))
    if spec.get("billboard") == "lod2":
        # Playtest ORA-46 (22/12/2026) : deux plans croisés vus de haut font des croix (tentes
        # du camp de l'Oracle). Pour un objet bas et léger, le lointain est le LOD2 lui-même :
        # quelques triangles, vraie silhouette, et l'horizon des billboards (cull_billboard_m).
        export(objs[2], os.path.join(PROPS, spec["id"] + "_BB.gltf"), alpha, spec.get("emissive"))
    elif do_bb and spec.get("billboard"):
        tex, c, qw, qh = render_billboard(objs[0], spec["id"])
        bbo, mname = billboard_object(spec["id"], tex, c, qw, qh)
        export(bbo, os.path.join(PROPS, spec["id"] + "_BB.gltf"), {mname})
    return report


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    only = set()
    do_bb = "--no-billboard" not in argv
    if "--only" in argv:
        only = set(argv[argv.index("--only") + 1].split(","))
    specs = json.load(open(SPECS, encoding="utf-8"))["assets"]
    for s in specs:
        if only and s["id"] not in only and s["builder"] not in only:
            continue
        r = build(s, do_bb)
        print(f"[build_decor] {r['id']} tris LOD0/1/2 = {r['lods']}", flush=True)


if __name__ == "__main__":  # importable (build_tree_billboards.py)
    main()
