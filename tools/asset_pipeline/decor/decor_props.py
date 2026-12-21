# Atelier décors — constructeurs procéduraux des props (mobilier, objets, extérieurs,
# militaire) issus de la BD. Chargé par build_decor.py (register) : chaque fonction
# p_<nom>(spec, lod) renvoie une liste de Part (un matériau par Part).
#
# Repère Blender : X largeur, Y profondeur, Z haut ; 1 unité = 1 m. Un prop qui
# remplace un asset existant reproduit sa boîte englobante (bbox_ref du registre,
# convertie depuis glTF : Y_blender = -Z_gltf, Z_blender = Y_gltf), pivot compris.
# LOD : `S(lod, n)` réduit le nombre de côtés ; les détails fins sont réservés au LOD0
# (`lod == 0`) ou retirés au LOD2.
import math
import random

from mathutils import Matrix, Vector

API = {}


def S(lod, n):
    return max(3, int(round(n * (1.0, 0.6, 0.35)[lod])))


class M:
    """Accumulateur de parties par matériau (texture T_Decor_<tex>)."""

    def __init__(self):
        self.parts = {}

    def p(self, tex, alpha=False):
        if tex not in self.parts:
            self.parts[tex] = API["Part"](API["material"](tex, alpha))
        return self.parts[tex]

    def out(self):
        return list(self.parts.values())


# ------------------------------------------------------------------ primitives
def _uvbox(p, n, s):
    ax = max(range(3), key=lambda i: abs(n[i]))
    return ((p.y, p.z) if ax == 0 else (p.x, p.z) if ax == 1 else (p.x, p.y))


def box(part, mn, mx, uv=1.0, xf=None):
    """Pavé aligné (mn, mx), UV projetées par face en mètres (×uv), transformé par xf."""
    x0, y0, z0 = mn
    x1, y1, z1 = mx
    c = [Vector(v) for v in [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
                             (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]]
    faces = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    if xf is not None:
        c = [xf @ v for v in c]
    for f in faces:
        a, b, d = c[f[0]], c[f[1]], c[f[2]]
        n = (b - a).cross(d - a)
        i = len(part.v)
        part.v += [c[k] for k in f]
        part.f.append((i, i + 1, i + 2, i + 3))
        part.uv.append([tuple(x * uv for x in _uvbox(c[k], n, uv)) for k in f])
        part.cn.append(None)
    part.smooth = False


def cyl(part, a, b, r0, r1, sides, cap=True, v_scale=1.0):
    """Cylindre / tronc de cône de a à b (Vector), capuchons en éventail."""
    a, b = Vector(a), Vector(b)
    base = len(part.v)
    API["tube"](part, [a, b], [r0, r1], sides, v_scale)
    if not cap:
        return
    for ring, ctr in ((0, a), (1, b)):
        ci = len(part.v)
        part.v.append(ctr)
        for s in range(sides):
            s2 = (s + 1) % sides
            i0, i1 = base + ring * sides + s, base + ring * sides + s2
            part.f.append((ci, i1, i0) if ring == 0 else (ci, i0, i1))
            part.uv.append([(0.5, 0.5), (0.5 + 0.5 * math.cos(s2), 0.5 + 0.5 * math.sin(s2)),
                            (0.5 + 0.5 * math.cos(s), 0.5 + 0.5 * math.sin(s))])
            part.cn.append(None)


def lathe(part, profile, sides, v_scale=1.0):
    """Révolution autour de Z d'un profil [(r, z), ...] (tonneaux, pots, bouteilles)."""
    pts = [Vector((0, 0, z)) for r, z in profile]
    API["tube"](part, pts, [max(0.001, r) for r, z in profile], sides, v_scale)


def plank_row(part, x0, x1, y0, y1, z0, z1, n, axis="x", gap=0.006, jitter=0.0, rng=None):
    """n planches côte à côte entre x0..x1 (axis x) ou y0..y1 (axis y)."""
    for k in range(n):
        j = rng.uniform(-jitter, jitter) if rng else 0.0
        if axis == "x":
            a = x0 + (x1 - x0) * k / n + gap / 2
            b = x0 + (x1 - x0) * (k + 1) / n - gap / 2
            box(part, (a, y0, z0), (b, y1, z1 + j))
        else:
            a = y0 + (y1 - y0) * k / n + gap / 2
            b = y0 + (y1 - y0) * (k + 1) / n - gap / 2
            box(part, (x0, a, z0), (x1, b, z1 + j))


def wheel(m, c, r, w, lod, spokes=8, axis="x"):
    """Roue de bois cerclée de fer, axe selon X (défaut) ou Y."""
    d = Vector((w / 2, 0, 0)) if axis == "x" else Vector((0, w / 2, 0))
    c = Vector(c)
    # Jante : cerclage de fer (bande sans fond) sur un anneau de bois, moyeu, rayons.
    cyl(m.p("Iron"), c - d, c + d, r, r, S(lod, 16), cap=False)
    cyl(m.p("Wood_Dark"), c - d * 0.9, c + d * 0.9, r * 0.9, r * 0.9, S(lod, 16), cap=False)
    cyl(m.p("Wood_Dark"), c - d * 1.6, c + d * 1.6, r * 0.18, r * 0.18, S(lod, 8))
    if lod < 2:
        for k in range(spokes if lod == 0 else spokes // 2):
            a = 2 * math.pi * k / spokes
            if axis == "x":
                e = Vector((0, math.cos(a), math.sin(a))) * r * 0.92
            else:
                e = Vector((math.cos(a), 0, math.sin(a))) * r * 0.92
            cyl(m.p("Wood_Dark"), c, c + e, 0.025, 0.02, 4, False)


def candle(m, base, h, r, lod):
    cyl(m.p("Wax"), base, base + Vector((0, 0, h)), r, r * 0.95, S(lod, 10))
    if lod == 0:
        cyl(m.p("Iron"), base + Vector((0, 0, h)), base + Vector((0, 0, h + 0.015)), 0.002, 0.002, 3, False)


# =================================================================== mobilier
def p_barrel(spec, lod, H=0.9, R=0.35, at=None, lying=False):
    m = M()
    prof = [(R * (0.86 + 0.14 * math.sin(math.pi * t)), H * t) for t in [k / 8 for k in range(9)]]
    part = m.p("Wood_Plank")
    i0 = len(part.v)
    lathe(part, prof, S(lod, 16), 1.0)
    cyl(part, (0, 0, 0.03), (0, 0, 0.03), R * 0.86, R * 0.86, S(lod, 16))
    cyl(part, (0, 0, H - 0.03), (0, 0, H - 0.03), R * 0.86, R * 0.86, S(lod, 16))
    if lod < 2:
        for t in (0.12, 0.3, 0.7, 0.88):
            r = R * (0.86 + 0.14 * math.sin(math.pi * t)) + 0.006
            cyl(m.p("Iron"), (0, 0, H * t - 0.02), (0, 0, H * t + 0.02), r, r, S(lod, 16), False)
    return m.out()


def p_barrel_holder(spec, lod):
    """Chantier : berceau de bois et deux tonneaux couchés, robinet (bbox ±0,68 x 1,25)."""
    m = M()
    w = m.p("Wood_Dark")
    for x in (-0.6, 0.6):
        box(w, (x - 0.05, -0.33, 0), (x + 0.05, 0.33, 0.62))
        box(w, (x - 0.05, -0.36, 0.55), (x + 0.05, 0.36, 0.62))
    box(w, (-0.66, -0.3, 0.25), (0.66, -0.22, 0.32))
    box(w, (-0.66, 0.22, 0.25), (0.66, 0.3, 0.32))
    for z0 in (0.33, 0.33):
        pass
    for k, (z, s) in enumerate(((0.62, 1.0),)):
        parts = p_barrel(spec, lod, 1.2, 0.3)
        for p in parts:
            pm = m.p(p.mat.name.replace("MI_Decor_", ""))
            off = len(pm.v)
            rot = Matrix.Rotation(math.pi / 2, 3, "Y")
            pm.v += [rot @ v + Vector((-0.6, 0, z + 0.3)) for v in p.v]
            pm.f += [tuple(i + off for i in f) for f in p.f]
            pm.uv += p.uv
            pm.cn += p.cn
    if lod == 0:
        cyl(m.p("Brass"), (0.6, 0, 0.82), (0.66, 0, 0.82), 0.02, 0.02, 6)
    return m.out()


def p_chest(spec, lod):
    """Coffre ferré à couvercle bombé (bbox ±0,64 x 0,69 x ±0,38)."""
    m = M()
    w = m.p("Wood_Dark")
    box(w, (-0.62, -0.36, 0), (0.62, 0.36, 0.45))
    lid = m.p("Wood_Dark")
    n = S(lod, 8)
    for k in range(n):
        a0, a1 = math.pi * k / n, math.pi * (k + 1) / n
        y0, z0 = -0.36 * math.cos(a0), 0.45 + 0.22 * math.sin(a0)
        y1, z1 = -0.36 * math.cos(a1), 0.45 + 0.22 * math.sin(a1)
        i = len(lid.v)
        lid.v += [Vector((-0.62, y0, z0)), Vector((0.62, y0, z0)), Vector((0.62, y1, z1)), Vector((-0.62, y1, z1))]
        lid.f.append((i, i + 1, i + 2, i + 3))
        lid.uv.append([(0, k / n), (1.2, k / n), (1.2, (k + 1) / n), (0, (k + 1) / n)])
        lid.cn.append(None)
        for x in (-0.62, 0.62):
            i = len(lid.v)
            lid.v += [Vector((x, 0, 0.45)), Vector((x, y0, z0)), Vector((x, y1, z1))]
            lid.f.append((i, i + 1, i + 2) if x > 0 else (i, i + 2, i + 1))
            lid.uv.append([(0, 0), (y0, z0), (y1, z1)])
            lid.cn.append(None)
    if lod < 2:
        fe = m.p("Iron")
        for x in (-0.45, 0.45):
            box(fe, (x - 0.035, -0.38, 0.02), (x + 0.035, 0.38, 0.46))
        box(fe, (-0.07, -0.385, 0.32), (0.07, -0.36, 0.44))
        box(fe, (-0.64, -0.38, -0.02), (0.64, 0.38, 0.03))
    return m.out()


def p_table_large(spec, lod):
    """Grande table de bois massive à tréteaux (bbox ±1,42 x 0,81 x ±0,55)."""
    m = M()
    w = m.p("Wood_Plank")
    plank_row(w, -1.42, 1.42, -0.55, 0.55, 0.73, 0.81, {0: 5, 1: 3, 2: 1}[lod], axis="y")
    d = m.p("Wood_Dark")
    for x in (-1.1, 1.1):
        box(d, (x - 0.06, -0.42, 0.0), (x + 0.06, 0.42, 0.08))
        box(d, (x - 0.06, -0.06, 0.08), (x + 0.06, 0.06, 0.73))
        if lod < 2:
            box(d, (x - 0.05, -0.4, 0.62), (x + 0.05, 0.4, 0.73))
    if lod < 2:
        box(d, (-1.1, -0.04, 0.3), (1.1, 0.04, 0.38))
    return m.out()


def p_bench(spec, lod):
    m = M()
    w = m.p("Wood_Plank")
    plank_row(w, -1.39, 1.39, -0.27, 0.27, 0.45, 0.53, {0: 2, 1: 1, 2: 1}[lod], axis="y")
    d = m.p("Wood_Dark")
    for x in (-1.15, 1.15):
        box(d, (x - 0.05, -0.22, 0), (x + 0.05, 0.22, 0.45))
    return m.out()


def p_chair(spec, lod):
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.24, 0.24):
        for y in (-0.24, 0.22):
            top = 1.12 if y > 0 else 0.45
            box(d, (x - 0.03, y - 0.03, 0), (x + 0.03, y + 0.03, top))
    plank_row(m.p("Wood_Plank"), -0.29, 0.29, -0.29, 0.26, 0.42, 0.47, {0: 3, 1: 2, 2: 1}[lod], axis="x")
    if lod < 2:
        for z in (0.7, 0.95):
            box(d, (-0.24, 0.19, z), (0.24, 0.25, z + 0.1))
    return m.out()


def p_stool(spec, lod):
    m = M()
    cyl(m.p("Wood_Plank"), (0, 0, 0.52), (0, 0, 0.58), 0.24, 0.24, S(lod, 14))
    d = m.p("Wood_Dark")
    for k in range(3):
        a = k * 2 * math.pi / 3
        cyl(d, (math.cos(a) * 0.2, math.sin(a) * 0.2, 0), (math.cos(a) * 0.12, math.sin(a) * 0.12, 0.53), 0.025, 0.022, S(lod, 6))
    return m.out()


def p_bed(spec, lod):
    """Lit de bois couvert de fourrures (bbox ±0,94 x H x ±1,21, H selon bbox_ref)."""
    H = spec["bbox_ref"][3]
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.94, -1.21, 0.2), (0.94, 1.21, 0.36))
    for x in (-0.88, 0.88):
        for y in (-1.15, 1.15):
            box(d, (x - 0.06, y - 0.06, 0), (x + 0.06, y + 0.06, H if y > 0 else 0.55))
    box(d, (-0.94, 1.12, 0.36), (0.94, 1.21, H - 0.05))
    box(m.p("Cloth_White"), (-0.86, -1.12, 0.36), (0.86, 1.1, 0.5))
    fur = m.p("Fur")
    box(fur, (-0.9, -1.16, 0.5), (0.9, 0.55, 0.58))
    if lod < 2:
        box(m.p("Cloth_White"), (-0.6, 0.72, 0.5), (0.6, 1.05, 0.64))
    return m.out()


def p_candlestick_stand(spec, lod):
    """Chandelier sur pied en fer à cinq bougies (bbox ±0,37 x 1,30)."""
    m = M()
    fe = m.p("Iron")
    for k in range(3):
        a = k * 2 * math.pi / 3
        cyl(fe, (math.cos(a) * 0.3, math.sin(a) * 0.3, 0), (0, 0, 0.18), 0.02, 0.025, S(lod, 6), False)
    cyl(fe, (0, 0, 0.18), (0, 0, 1.12), 0.025, 0.02, S(lod, 8))
    cyl(fe, (-0.32, 0, 1.1), (0.32, 0, 1.1), 0.015, 0.015, S(lod, 6))
    for x in (-0.3, -0.15, 0, 0.15, 0.3):
        cyl(fe, (x, 0, 1.1), (x, 0, 1.13), 0.03, 0.035, S(lod, 8))
        candle(m, Vector((x, 0, 1.13)), 0.15, 0.018, lod)
    return m.out()


def p_candlestick_triple(spec, lod):
    m = M()
    br = m.p("Brass")
    cyl(br, (0, 0, 0), (0, 0, 0.03), 0.07, 0.06, S(lod, 12))
    cyl(br, (0, 0, 0.03), (0, 0, 0.25), 0.012, 0.012, S(lod, 6))
    cyl(br, (-0.18, 0, 0.24), (0.18, 0, 0.24), 0.01, 0.01, S(lod, 6))
    for x in (-0.18, 0, 0.18):
        cyl(br, (x, 0, 0.24), (x, 0, 0.27), 0.025, 0.03, S(lod, 8))
        candle(m, Vector((x, 0, 0.27)), 0.17, 0.015, lod)
    return m.out()


def p_candle(spec, lod):
    m = M()
    h = spec["height_m"][1] * 0.95
    candle(m, Vector((0, 0, 0)), h - 0.015, 0.045, lod)
    if lod == 0:
        cyl(m.p("Wax"), (0.02, 0.0, 0), (0.03, 0.0, h * 0.4), 0.012, 0.004, 5)
    return m.out()


def p_candlestick(spec, lod):
    """Bougeoir à anse (bbox X -0,18..0,08)."""
    m = M()
    br = m.p("Brass")
    cyl(br, (0, 0, 0), (0, 0, 0.02), 0.08, 0.075, S(lod, 12))
    cyl(br, (0, 0, 0.02), (0, 0, 0.05), 0.025, 0.03, S(lod, 8))
    API["tube"](br, [Vector((-0.07, 0, 0.015)), Vector((-0.17, 0, 0.03)), Vector((-0.17, 0, 0.08)), Vector((-0.1, 0, 0.06))],
                [0.008] * 4, S(lod, 5))
    candle(m, Vector((0, 0, 0.05)), 0.09, 0.018, lod)
    return m.out()


def p_banner(spec, lod, drop=1.55):
    """Bannière murale : potence de bois depuis le mur (x=0) et étoffe neutre."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (0, -0.06, 0.72), (1.61, 0.06, 0.84))
    box(d, (0, -0.06, 0.2), (0.1, 0.06, 0.84))
    API["tube"](d, [Vector((0.05, 0, 0.3)), Vector((0.8, 0, 0.75))], [0.03, 0.03], S(lod, 5))
    cyl(d, (0.85, -0.09, 0.64), (0.85, 0.09, 0.64), 0.02, 0.02, S(lod, 6))
    low = spec["bbox_ref"][2]   # bas de la pointe (glTF Y min)
    _cloth(m.p("Cloth_Red"), 0.45, 1.25, 0.64, 0.64 + (low - 0.64) / 1.18, lod)
    return m.out()


def _cloth(part, x0, x1, ztop, zbot, lod, y=0.0, pointed=True):
    """Étoffe pendante ondulée (pli sinusoïdal), pointe en bas."""
    nx, nz = {0: (8, 6), 1: (4, 3), 2: (2, 1)}[lod]
    grid = []
    for j in range(nz + 1):
        t = j / nz
        row = []
        for i in range(nx + 1):
            u = i / nx
            x = x0 + (x1 - x0) * u
            z = ztop + (zbot - ztop) * t
            if pointed and j == nz:
                z += (zbot - ztop) * 0.18 * (1 - abs(u - 0.5) * 2)
            yy = y + 0.04 * math.sin(u * math.pi * 3) * t
            row.append(Vector((x, yy, z)))
        grid.append(row)
    for j in range(nz):
        for i in range(nx):
            k = len(part.v)
            part.v += [grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]]
            part.f.append((k, k + 1, k + 2, k + 3))
            part.uv.append([(i / nx, 1 - j / nz), ((i + 1) / nx, 1 - j / nz), ((i + 1) / nx, 1 - (j + 1) / nz), (i / nx, 1 - (j + 1) / nz)])
            part.cn.append(None)


# ------------------------------------------------- bannières sur mât (12/12/2026)
# Playtest du camp de l'Oracle (ORA-01) : les bannières murales Banner_1/2 étaient posées
# en plein air, sans mur ni mât. Bannière sur mât : poteau planté, potence, étoffe qui
# flotte au vent (poids de flottement exportés en COLOR_0, cf. Part.wind dans
# build_decor.py). Convention du moteur : l'étoffe est dans le plan X-Z Blender, donc
# face à l'axe Z local glTF (axe de battement de gbuffer_geometry.vert).
# ORA-02 (choix du propriétaire) : bannière de service = pictogramme du service peint
# sur l'étoffe (atlas Cloth_Pictos, case spec["picto"], ordre SIGN_SERVICES).
_BANNER_POLE_H = 4.5     # hauteur du poteau (m) : bas de l'étoffe à ≈ 2,2 m, au-dessus des têtes
_BANNER_ARM = 1.12       # portée de la potence depuis l'axe du poteau
_BANNER_CLOTH = (0.20, 1.05, 1.70)   # x0, x1 de l'étoffe, longueur (0,85 x 1,7 m)


def _cloth_sheet(part, x0, x1, ztop, length, lod, y, tile=None, back=False, cols=8, rows=4):
    """Étoffe pendante (une face) avec poids de flottement : 0 au bord haut (attaché),
    croissant jusqu'à 1 au bas. \p tile : case de l'atlas (U,V restreints) ou None (toile
    unie, UV plein). \p back : face arrière (sens d'enroulement et U inversés pour lire le
    pictogramme à l'endroit). Pointe en bas (bord inférieur en V)."""
    nx, nz = {0: (6, 10), 1: (3, 5), 2: (1, 2)}[lod]
    if tile is None:
        u0, u1, v0, v1 = 0.0, 1.0, 0.0, 1.0
    else:
        r, c = divmod(int(tile), cols)
        u0, u1 = c / cols + 0.002, (c + 1) / cols - 0.002
        v1, v0 = 1 - r / rows - 0.002, 1 - (r + 1) / rows + 0.002
    grid, wts, uvs = [], [], []
    for j in range(nz + 1):
        t = j / nz
        row, wrow, uvrow = [], [], []
        for i in range(nx + 1):
            u = i / nx
            x = x0 + (x1 - x0) * u
            z = ztop - length * t
            if j == nz:
                z -= length * 0.10 * (1 - abs(u - 0.5) * 2)       # pointe
            yy = y + 0.025 * math.sin(u * math.pi * 2.0) * t         # pli au repos
            row.append(Vector((x, yy, z)))
            wrow.append(min(1.0, t ** 1.15))
            uu = u1 - (u1 - u0) * u if back else u0 + (u1 - u0) * u
            uvrow.append((uu, v1 - (v1 - v0) * t))
        grid.append(row)
        wts.append(wrow)
        uvs.append(uvrow)
    for j in range(nz):
        for i in range(nx):
            k = len(part.v)
            quad = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]
            if back:
                quad = list(reversed(quad))
            part.v += [grid[a][b] for a, b in quad]
            part.f.append((k, k + 1, k + 2, k + 3))
            part.uv.append([uvs[a][b] for a, b in quad])
            part.cn.append(None)
            part.wind.append([wts[a][b] for a, b in quad])


def _banner_on_pole(m, lod, cloth_tex, tile):
    """Poteau, potence, jambe de force, chapeau, tringle et étoffe double face."""
    d = m.p("Wood_Dark")
    H, arm = _BANNER_POLE_H, _BANNER_ARM
    cyl(d, (0, 0, -0.25), (0, 0, H), 0.055, 0.045, S(lod, 8))                     # poteau (enfoncé)
    if lod < 2:                                                                  # pied en croix
        box(d, (-0.36, -0.04, 0.0), (0.36, 0.04, 0.08))
        box(d, (-0.04, -0.36, 0.0), (0.04, 0.36, 0.08))
    box(d, (0.0, -0.035, H - 0.36), (arm, 0.035, H - 0.28))                     # potence
    if lod < 2:
        API["tube"](d, [Vector((0.03, 0, H - 0.95)), Vector((0.62, 0, H - 0.33))], [0.025, 0.025], S(lod, 5))
        cyl(m.p("Iron"), (0, 0, H), (0, 0, H + 0.14), 0.05, 0.005, S(lod, 8))   # pointe de fer
    x0, x1, length = _BANNER_CLOTH
    ztop = H - 0.40
    cyl(d, (x0 - 0.05, 0, ztop), (x1 + 0.05, 0, ztop), 0.018, 0.018, S(lod, 6))  # tringle
    for k in range(2):                                                           # attaches
        x = x0 + 0.08 if k == 0 else x1 - 0.08
        cyl(m.p("Iron"), (x, 0, ztop), (x, 0, H - 0.32), 0.006, 0.006, 4, False)
    part = m.p(cloth_tex)
    _cloth_sheet(part, x0, x1, ztop - 0.02, length, lod, -0.006, tile, back=False)
    _cloth_sheet(part, x0, x1, ztop - 0.02, length, lod, 0.006, tile, back=True)
    part.smooth = True


def p_banner_standing(spec, lod):
    """Bannière unie sur mât (étoffe spec["cloth"], Cloth_Red par défaut)."""
    m = M()
    _banner_on_pole(m, lod, spec.get("cloth", "Cloth_Red"), None)
    return m.out()


def p_banner_service(spec, lod):
    """Bannière de service sur mât : pictogramme peint (atlas Cloth_Pictos)."""
    m = M()
    _banner_on_pole(m, lod, "Cloth_Pictos", int(spec["picto"]))
    return m.out()


def p_banner_cloth(spec, lod):
    m = M()
    h = spec["bbox_ref"][3] - spec["bbox_ref"][2]
    cyl(m.p("Wood_Dark"), (-0.41, 0, -0.02), (0.41, 0, -0.02), 0.02, 0.02, S(lod, 6))
    _cloth(m.p("Cloth_Red"), -0.38, 0.38, -0.02, -0.02 + (-h + 0.02) / 1.18, lod)
    return m.out()


def p_shield(spec, lod):
    """Bouclier rond de planches à umbo de fer, face vers -Y (bbox ±0,31, ép. 0,18)."""
    m = M()
    w = m.p("Wood_Plank")
    n = S(lod, 20)
    cyl(w, (0, -0.06, 0), (0, 0, 0), 0.31, 0.31, n)
    cyl(m.p("Iron"), (0, -0.062, 0), (0, -0.04, 0), 0.315, 0.315, n, False)
    cyl(m.p("Iron"), (0, -0.06, 0), (0, -0.18, 0), 0.09, 0.03, S(lod, 12))
    # Disque dans le plan XZ, face (umbo) vers -Y Blender = +Z glTF (repère d'origine).
    return m.out()


def p_weapon_stand(spec, lod):
    """Râtelier d'armes : bâti de bois, lances et haches (bbox ±0,69 x 1,11 x ±0,49)."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.65, 0.65):
        box(d, (x - 0.04, -0.45, 0), (x + 0.04, 0.45, 0.06))
        box(d, (x - 0.04, -0.04, 0), (x + 0.04, 0.04, 1.0))
    box(d, (-0.69, -0.05, 0.92), (0.69, 0.05, 1.0))
    box(d, (-0.69, -0.12, 0.25), (0.69, 0.12, 0.3))
    fe = m.p("Iron")
    for k, x in enumerate([-0.45, -0.25, -0.05, 0.15, 0.35, 0.5][: (6 if lod == 0 else 3)]):
        cyl(m.p("Wood_Plank"), (x, 0.08, 0.25), (x, -0.02, 1.08), 0.016, 0.016, S(lod, 6))
        if k % 2 == 0:
            cyl(fe, (x, -0.02, 1.0), (x, -0.03, 1.11), 0.02, 0.002, S(lod, 6))
        else:
            box(fe, (x - 0.002, -0.06, 0.95), (x + 0.012, 0.05, 1.06))
    return m.out()


def p_torch_metal(spec, lod):
    """Torche murale : patte de fer au mur (y=0), torche inclinée (bbox ±0,11)."""
    m = M()
    fe = m.p("Iron")
    box(fe, (-0.1, -0.02, -0.15), (0.1, 0.0, 0.05))  # patte murale
    API["tube"](fe, [Vector((0, -0.01, -0.05)), Vector((0, -0.25, 0.1))], [0.012, 0.012], S(lod, 5))
    cyl(fe, (0, -0.25, 0.02), (0, -0.28, 0.12), 0.045, 0.05, S(lod, 8))
    cyl(m.p("Wood_Dark"), (0, -0.2, -0.28), (0, -0.3, 0.2), 0.022, 0.03, S(lod, 6))
    cyl(m.p("Rope"), (0, -0.29, 0.18), (0, -0.31, 0.37), 0.05, 0.03, S(lod, 8))
    return m.out()


def p_mug(spec, lod):
    m = M()
    w = m.p("Wood_Plank")
    lathe(w, [(0.065, 0), (0.07, 0.1), (0.068, 0.18)], S(lod, 12))
    cyl(w, (0, 0, 0.01), (0, 0, 0.01), 0.065, 0.065, S(lod, 12))
    if lod < 2:
        for t in (0.03, 0.15):
            cyl(m.p("Iron"), (0, 0, t), (0, 0, t + 0.012), 0.072, 0.07, S(lod, 12), False)
        API["tube"](w, [Vector((0.06, 0, 0.14)), Vector((0.115, 0, 0.12)), Vector((0.115, 0, 0.05)), Vector((0.06, 0, 0.04))],
                    [0.012] * 4, S(lod, 5))
    return m.out()


def p_plate(spec, lod):
    m = M()
    lathe(m.p("Wood_Plank"), [(0.001, 0.0), (0.13, 0.004), (0.17, 0.02)], S(lod, 16))
    return m.out()


def p_pot(spec, lod, lid=False):
    m = M()
    c = m.p("Ceramic")
    lathe(c, [(0.12, 0), (0.24, 0.05), (0.27, 0.12), (0.22, 0.18), (0.2, 0.2)], S(lod, 16))
    cyl(c, (0, 0, 0.005), (0, 0, 0.005), 0.12, 0.12, S(lod, 16))
    if lid:
        lathe(c, [(0.21, 0.19), (0.12, 0.23), (0.03, 0.24), (0.02, 0.26)], S(lod, 12))
    return m.out()


def p_pot_lid(spec, lod): return p_pot(spec, lod, True)


def _bottle(m, base, H, R, tex, lod, neck=0.35):
    lathe(m.p(tex), [(R * 0.8, 0), (R, H * 0.08), (R, H * (1 - neck) * 0.9), (R * 0.35, H * (1 - neck)),
                     (R * 0.3, H * 0.92), (R * 0.36, H * 0.95)], S(lod, 12))
    cyl(m.p(tex), base, base, R * 0.8, R * 0.8, S(lod, 12))
    if lod < 2:
        cyl(m.p("Wood_Plank"), (base.x, base.y, H * 0.93), (base.x, base.y, H), R * 0.3, R * 0.28, S(lod, 6))


def p_potion(spec, lod):
    m = M()
    H = spec["bbox_ref"][3]
    R = spec["bbox_ref"][1]
    tex = {"Potion_1": "Glass_Green", "Potion_2": "Glass_Amber", "Potion_4": "Glass_Clear"}.get(spec["id"], "Glass_Green")
    lathe(m.p(tex), [(R * 0.5, 0), (R, H * 0.25), (R * 0.95, H * 0.55), (R * 0.3, H * 0.72), (R * 0.28, H * 0.9)], S(lod, 12))
    cyl(m.p("Wood_Plank"), (0, 0, H * 0.88), (0, 0, H), R * 0.3, R * 0.27, S(lod, 6))
    return m.out()


def p_bottle(spec, lod):
    m = M()
    _bottle(m, Vector((0, 0, 0)), spec["bbox_ref"][3], spec["bbox_ref"][1], "Glass_Green", lod)
    return m.out()


def p_small_bottles(spec, lod):
    m = M()
    for k, x in enumerate((-0.075, 0.0, 0.07)[: (3 if lod < 2 else 1)]):
        _bottle_at(m, x, 0.12 + 0.03 * (k % 2), 0.028, ("Glass_Amber", "Glass_Green", "Glass_Clear")[k], lod)
    return m.out()


def _bottle_at(m, x, H, R, tex, lod):
    p = m.p(tex)
    i = len(p.v)
    lathe(p, [(R * 0.8, 0), (R, H * 0.1), (R, H * 0.6), (R * 0.4, H * 0.75), (R * 0.35, H)], S(lod, 10))
    for k in range(i, len(p.v)):
        p.v[k] = p.v[k] + Vector((x, 0, 0))


def p_shelf_bottles(spec, lod):
    """Étagère murale chargée de fioles (bbox ±0,57 x 0,63, profondeur 0,29)."""
    m = M()
    d = m.p("Wood_Dark")
    for z in (0.0, 0.3, 0.58):
        box(d, (-0.57, -0.29, z), (0.57, -0.01, z + 0.04))
    for x in (-0.55, 0.55):
        box(d, (x - 0.02, -0.29, 0), (x + 0.02, -0.01, 0.62))
    rng = random.Random(spec["seed"])
    n = {0: 12, 1: 6, 2: 0}[lod]
    for k in range(n):
        x = -0.48 + 0.96 * (k % 6) / 5
        z = 0.04 if k < 6 else 0.34
        p = m.p(("Glass_Amber", "Glass_Green", "Glass_Clear")[k % 3])
        i = len(p.v)
        h = rng.uniform(0.12, 0.22)
        lathe(p, [(0.03, 0), (0.035, h * 0.6), (0.012, h * 0.8), (0.012, h)], S(lod, 8))
        for q in range(i, len(p.v)):
            p.v[q] = p.v[q] + Vector((x, -0.15, z))
    return m.out()


def _book(m, mn, mx, lod):
    box(m.p("Book_Covers"), mn, mx, uv=2.0)
    if lod == 0:
        box(m.p("Paper"), (mn[0] + 0.004, mn[1] - 0.002, mn[2] + 0.006), (mx[0] - 0.012, mx[1] + 0.002, mx[2] - 0.006), uv=2.0)


def p_book_flat(spec, lod):
    m = M()
    b = spec["bbox_ref"]  # glTF : X, Y (haut), Z (profondeur)
    _book(m, (b[0], -b[5], 0.0), (b[1], -b[4], b[3] - b[2]), lod)
    return m.out()


def p_book_standing(spec, lod):
    m = M()
    b = spec["bbox_ref"]
    _book(m, (b[0], -b[5], 0.0), (b[1], -b[4], b[3]), lod)
    return m.out()


def p_book_stack(spec, lod):
    m = M()
    rng = random.Random(spec["seed"])
    z = 0.0
    top = spec["bbox_ref"][3]
    while z < top - 0.02:
        h = rng.uniform(0.03, 0.05)
        w, d = rng.uniform(0.2, 0.28), rng.uniform(0.15, 0.22)
        xf = Matrix.Rotation(rng.uniform(-0.25, 0.25), 4, "Z")
        box(m.p("Book_Covers"), (-w / 2, -d / 2, z), (w / 2, d / 2, z + h), 2.0, xf)
        z += h
    return m.out()


def p_book_group(spec, lod):
    """Rangée de livres debout (largeur selon bbox_ref)."""
    m = M()
    b = spec["bbox_ref"]
    rng = random.Random(spec["seed"])
    x = b[0]
    while x < b[1] - 0.02:
        t = rng.uniform(0.03, 0.06)
        h = rng.uniform(0.2, b[3])
        box(m.p("Book_Covers"), (x, -0.09 if lod < 2 else -0.09, 0), (x + t, 0.14, h), 2.0)
        x += t + 0.003
    return m.out()


# ================================================================== extérieurs
def p_stall(spec, lod):
    """Étal de marché à auvent rayé (bbox ±0,92 x 2,62 x ±0,46)."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.88, 0.88):
        for y in (-0.42, 0.42):
            box(d, (x - 0.04, y - 0.04, 0), (x + 0.04, y + 0.04, 2.3 if y > 0 else 2.05))
    plank_row(m.p("Wood_Plank"), -0.92, 0.92, -0.46, 0.46, 0.8, 0.86, {0: 4, 1: 2, 2: 1}[lod], axis="y")
    box(d, (-0.9, -0.44, 0.0), (0.9, -0.4, 0.8))
    aw = m.p("Cloth_Striped")
    i = len(aw.v)
    aw.v += [Vector((-0.92, -0.46, 2.05)), Vector((0.92, -0.46, 2.05)), Vector((0.92, 0.46, 2.6)), Vector((-0.92, 0.46, 2.6))]
    aw.f.append((i, i + 1, i + 2, i + 3))
    aw.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
    aw.cn.append(None)
    if lod == 0:
        _cloth(aw, -0.92, 0.92, 2.05, 1.85, 1, y=-0.46, pointed=False)
    return m.out()


def p_stall_cart(spec, lod):
    """Charrette-étal : caisse, grandes roues, brancards vers -X, auvent (bbox X -2,11..0,91)."""
    m = M()
    d = m.p("Wood_Dark")
    box(m.p("Wood_Plank"), (-0.85, -0.5, 0.55), (0.85, 0.5, 0.62))
    for y in (-0.5, 0.5):
        box(m.p("Wood_Plank"), (-0.85, y - 0.03, 0.62), (0.85, y + 0.03, 0.95))
    wheel(m, (0, -0.53 + 0.05, 0.55), 0.55, 0.08, lod, axis="y")
    wheel(m, (0, 0.53 - 0.05, 0.55), 0.55, 0.08, lod, axis="y")
    for y in (-0.35, 0.35):
        box(d, (-2.11, y - 0.03, 0.5), (-0.85, y + 0.03, 0.58))
    for x in (-0.8, 0.8):
        for y in (-0.45, 0.45):
            box(d, (x - 0.03, y - 0.03, 0.6), (x + 0.03, y + 0.03, 2.4))
    aw = m.p("Cloth_Striped")
    i = len(aw.v)
    aw.v += [Vector((-0.91, -0.53, 2.3)), Vector((0.91, -0.53, 2.3)), Vector((0.91, 0.53, 2.63)), Vector((-0.91, 0.53, 2.63))]
    aw.f.append((i, i + 1, i + 2, i + 3))
    aw.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
    aw.cn.append(None)
    box(d, (-0.15, -0.05, 0.0), (-0.05, 0.05, 0.55))  # béquille
    return m.out()


def p_wagon(spec, lod, loaded=False):
    """Chariot à quatre roues, timon vers +Y (bbox X ±0,98 ; glTF Z -3,15..0,87)."""
    m = M()
    w = m.p("Wood_Plank")
    box(w, (-0.75, -0.8, 0.62), (0.75, 1.9, 0.7))
    for x in (-0.75, 0.75):
        box(w, (x - 0.03 if x < 0 else x - 0.03, -0.8, 0.7), (x + 0.03, 1.9, 1.05))
    for y in (-0.8, 1.9):
        box(w, (-0.75, y - 0.03, 0.7), (0.75, y + 0.03, 1.0))
    for y in (-0.3, 1.45):
        wheel(m, (-0.9, y, 0.58), 0.58, 0.1, lod)
        wheel(m, (0.9, y, 0.58), 0.58, 0.1, lod)
    d = m.p("Wood_Dark")
    box(d, (-0.05, 1.9, 0.45), (0.05, 3.15, 0.53))
    box(d, (-0.4, 3.0, 0.45), (0.4, 3.08, 0.53))
    if lod < 2 and not loaded:  # arceaux de bâche (hauteur d'origine 1,53 m)
        for y in (-0.6, 0.55, 1.7):
            API["tube"](d, [Vector((-0.74, y, 1.0)), Vector((-0.55, y, 1.42)), Vector((0.0, y, 1.53)),
                            Vector((0.55, y, 1.42)), Vector((0.74, y, 1.0))], [0.025] * 5, 4)
        box(d, (-0.03, -0.6, 1.49), (0.03, 1.7, 1.53))
    if loaded:
        rng = random.Random(spec["seed"])
        for k in range({0: 7, 1: 4, 2: 2}[lod]):
            x, y = rng.uniform(-0.45, 0.45), rng.uniform(-0.55, 1.6)
            if k % 3 == 0:
                for p in p_barrel(spec, lod, 0.7, 0.26):
                    _merge(m, p, Matrix.Translation((x, y, 0.7)))
            elif k % 3 == 1:
                box(m.p("Wood_Plank"), (x - 0.25, y - 0.2, 0.7), (x + 0.25, y + 0.2, 1.05))
            else:
                box(m.p("Canvas"), (x - 0.28, y - 0.22, 0.7), (x + 0.28, y + 0.22, 1.2))
    return m.out()


def _merge(m, p, xf):
    pm = m.p(p.mat.name.replace("MI_Decor_", ""))
    off = len(pm.v)
    pm.v += [xf @ Vector(v) for v in p.v]
    pm.f += [tuple(i + off for i in f) for f in p.f]
    pm.uv += p.uv
    pm.cn += p.cn


def p_wagon_loaded(spec, lod): return p_wagon(spec, lod, True)


def p_cage(spec, lod, W=0.85, H=0.8):
    """Cage de fer à barreaux rivetés, socle de planches."""
    if spec["id"] == "Cage_Large":
        W, H = 2.2, 2.2
    m = M()
    fe = m.p("Iron")
    h2 = W / 2
    box(m.p("Wood_Dark"), (-h2, -h2, -0.04 if W < 1 else 0), (h2, h2, 0.06))
    nb = {0: 7, 1: 4, 2: 2}[lod]
    r = 0.012 if W < 1 else 0.025
    for k in range(nb):
        t = -h2 + W * (k + 0.5) / nb
        for a, b in (((t, -h2), (t, -h2)), ((t, h2), (t, h2)), ((-h2, t), (-h2, t)), ((h2, t), (h2, t))):
            cyl(fe, (a[0], a[1], 0.06), (b[0], b[1], H), r, r, S(lod, 5), False)
    for z in (0.08, H - 0.03, H * 0.5):
        for (a, b) in (((-h2, -h2), (h2, -h2)), ((h2, -h2), (h2, h2)), ((h2, h2), (-h2, h2)), ((-h2, h2), (-h2, -h2))):
            box(fe, (min(a[0], b[0]) - 0.015, min(a[1], b[1]) - 0.015, z - 0.02), (max(a[0], b[0]) + 0.015, max(a[1], b[1]) + 0.015, z + 0.02))
    box(fe, (-h2, -h2, H - 0.02), (h2, h2, H))
    return m.out()


def p_ext_border(spec, lod):
    """Bordure de pierres sèches basse (remplace Prop_ExteriorBorder_*, hauteur 0,13 m)."""
    m = M()
    b = spec["bbox_ref"]
    x0, x1, y0, y1 = b[0], b[1], -b[5], -b[4]
    rng = random.Random(spec["seed"])
    st = m.p("Stone_Wall")
    corner = spec["id"].endswith("Corner")
    n = {0: 9, 1: 5, 2: 2}[lod]
    for k in range(n):
        if corner:
            # deux bras en L le long des axes
            if k % 2 == 0:
                a, bb = x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n
                box(st, (a, y0, 0), (bb - 0.01, y0 + 0.16, 0.1 + rng.uniform(0, 0.03)), 0.5)
            else:
                a, bb = y0 + (y1 - y0) * k / n, y0 + (y1 - y0) * (k + 1) / n
                box(st, (x1 - 0.16, a, 0), (x1, bb - 0.01, 0.1 + rng.uniform(0, 0.03)), 0.5)
        else:
            a, bb = x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n
            box(st, (a, y0 + rng.uniform(0, 0.08), 0), (bb - 0.012, y1 - rng.uniform(0, 0.08), 0.1 + rng.uniform(0, 0.03)), 0.5)
    return m.out()


def p_brick(spec, lod):
    """Gravats de maçonnerie : moellon éclaté (remplace Prop_Brick1-4)."""
    m = M()
    b = spec["bbox_ref"]
    rng = random.Random(spec["seed"])
    st = m.p("Stone_Wall")
    xf = Matrix.Rotation(rng.uniform(-0.5, 0.5), 4, "Z") @ Matrix.Rotation(rng.uniform(-0.2, 0.2), 4, "X")
    box(st, (b[0] * 0.9, -b[5] * 0.9, b[2]), (b[1] * 0.9, -b[4] * 0.9, b[3] * 0.85), 0.5, xf)
    if lod == 0:
        box(st, (b[0] * 0.3, -b[5] * 0.4, b[3] * 0.5), (b[1] * 0.6, -b[4] * 0.3, b[3]), 0.5)
    return m.out()


def p_support(spec, lod):
    """Étai de chantier : poteau incliné, semelle et cale (bbox d'origine conservée)."""
    m = M()
    d = m.p("Wood_Weathered")
    # glTF : Y 1,21..2,92, Z -0,12..1,92 -> Blender Z 1,21..2,92, Y -1,92..0,12
    API["tube"](d, [Vector((0, -1.85, 1.24)), Vector((0, 0.05, 2.88))], [0.09, 0.08], S(lod, 4))
    box(d, (-0.1, -1.92, 1.21), (0.1, -1.7, 1.3))
    if lod < 2:
        box(d, (-0.1, -0.02, 2.75), (0.1, 0.12, 2.92))
    return m.out()


def p_balcony(spec, lod):
    """Garde-corps de bois à balustres (remplace Balcony_*), mêmes cotes."""
    m = M()
    b = spec["bbox_ref"]
    d = m.p("Wood_Dark")
    corner = "Corner" in spec["id"]
    cross = "Cross" in spec["id"]
    spans = [((b[0], -1.0), (b[1], -1.0))] if not corner else [((b[0], 1.0), (1.0, 1.0)), ((1.0, 1.0), (1.0, -b[4]))]
    # Blender Y du garde-corps : -Z_gltf (0,9..1,1 -> -1,1..-0,9)
    spans = [((x0, -abs(y0)), (x1, -abs(y1))) for (x0, y0), (x1, y1) in spans] if not corner else \
        [((b[0], -1.0), (1.0, -1.0)), ((1.0, -1.0), (1.0, 1.0))]
    for (x0, y0), (x1, y1) in spans:
        L = math.hypot(x1 - x0, y1 - y0)
        dx, dy = (x1 - x0) / L, (y1 - y0) / L
        nx, ny = -dy * 0.05, dx * 0.05
        box(d, (min(x0, x1) - abs(nx) - 0.02, min(y0, y1) - abs(ny) - 0.02, -0.11),
            (max(x0, x1) + abs(nx) + 0.02, max(y0, y1) + abs(ny) + 0.02, -0.02))
        box(d, (min(x0, x1) - abs(nx) - 0.02, min(y0, y1) - abs(ny) - 0.02, 1.04),
            (max(x0, x1) + abs(nx) + 0.02, max(y0, y1) + abs(ny) + 0.02, 1.12))
        if cross and lod < 2:
            for k in range(int(L / 1.0)):
                ax, ay = x0 + dx * k, y0 + dy * k
                bx, by = ax + dx, ay + dy
                API["tube"](d, [Vector((ax, ay, 0.0)), Vector((bx, by, 1.04))], [0.025, 0.025], 4)
                API["tube"](d, [Vector((ax, ay, 1.04)), Vector((bx, by, 0.0))], [0.025, 0.025], 4)
        else:
            nb = {0: int(L / 0.14), 1: int(L / 0.3), 2: int(L / 0.6)}[lod]
            for k in range(nb + 1):
                px, py = x0 + dx * L * k / max(1, nb), y0 + dy * L * k / max(1, nb)
                if lod == 0:
                    lathe_at(d, px, py, [(0.03, -0.02), (0.045, 0.25), (0.025, 0.5), (0.045, 0.8), (0.03, 1.04)], 6)
                else:
                    box(d, (px - 0.03, py - 0.03, -0.02), (px + 0.03, py + 0.03, 1.04))
    return m.out()


def lathe_at(part, x, y, profile, sides):
    i = len(part.v)
    lathe(part, profile, sides)
    for k in range(i, len(part.v)):
        part.v[k] = part.v[k] + Vector((x, y, 0))


def p_door(spec, lod):
    """Porte de planches cloutée à pentures, gond en x=0 (remplace Door_*), mêmes cotes ;
    _Round : linteau en plein cintre."""
    m = M()
    b = spec["bbox_ref"]
    W, H = b[1] - 0.02, b[3]
    T = min(0.11, (b[5] - b[4]) * 0.8)
    rnd = spec["id"].endswith("Round")
    tex = "Wood_Dark" if spec["id"].startswith(("Door_2", "Door_8")) else "Wood_Plank"
    w = m.p(tex)
    n = {0: 6, 1: 3, 2: 1}[lod]
    for k in range(n):
        x0, x1 = W * k / n + 0.004, W * (k + 1) / n - 0.004
        xc = (x0 + x1) / 2 - W / 2
        top = H if not rnd else (H - 0.22) + 0.22 * math.sqrt(max(0.0, 1 - (xc / (W / 2)) ** 2))
        box(w, (x0, -T / 2, 0.04), (x1, T / 2, top), 1.0)
    if lod < 2:
        fe = m.p("Iron")
        for z in (0.35, H - 0.5):
            box(fe, (0.0, -T / 2 - 0.012, z), (W * 0.85, -T / 2, z + 0.06))
            box(fe, (0.0, T / 2, z), (W * 0.85, T / 2 + 0.012, z + 0.06))
        if spec["id"].startswith(("Door_4", "Door_8")):
            API["tube"](fe, [Vector((0.1, -T / 2 - 0.006, 0.45)), Vector((W - 0.1, -T / 2 - 0.006, H - 0.55))], [0.015, 0.015], 4)
        cyl(fe, (W * 0.85, -T / 2 - 0.05, 1.0), (W * 0.85, -T / 2, 1.0), 0.04, 0.04, S(lod, 8))
    return m.out()


def p_door_frame(spec, lod):
    """Encadrement de porte (bois sombre ou pierre), plein cintre pour _Round, mêmes cotes."""
    m = M()
    b = spec["bbox_ref"]
    stone = "Brick" in spec["id"]
    tex = "Stone_Wall" if stone else "Wood_Dark"
    p = m.p(tex)
    hw, H = b[1], b[3]
    y0, y1 = -b[5], -b[4]
    jw = 0.22 if stone else 0.16
    rnd = "Round" in spec["id"]
    spring = H - (hw - jw) - jw if rnd else H - jw
    box(p, (-hw, y0, 0), (-hw + jw, y1, spring), 0.7)
    box(p, (hw - jw, y0, 0), (hw, y1, spring), 0.7)
    if not rnd:
        box(p, (-hw, y0, H - jw), (hw, y1, H), 0.7)
    else:
        n = S(lod, 10)
        r_in, r_out = hw - jw, hw
        for k in range(n):
            a0, a1 = math.pi * k / n, math.pi * (k + 1) / n
            pts = []
            for a, r in ((a0, r_out), (a1, r_out), (a1, r_in), (a0, r_in)):
                pts.append((math.cos(a) * r, spring + math.sin(a) * r))
            for (yy0, yy1) in ((y0, y0), (y1, y1)):
                i = len(p.v)
                p.v += [Vector((x, yy0, z)) for x, z in pts]
                p.f.append((i, i + 1, i + 2, i + 3) if yy0 == y1 else (i + 3, i + 2, i + 1, i))
                p.uv.append([(x * 0.7, z * 0.7) for x, z in pts])
                p.cn.append(None)
            for e in ((0, 1), (2, 3)):
                (xa, za), (xb, zb) = pts[e[0]], pts[e[1]]
                i = len(p.v)
                p.v += [Vector((xa, y0, za)), Vector((xb, y0, zb)), Vector((xb, y1, zb)), Vector((xa, y1, za))]
                p.f.append((i, i + 1, i + 2, i + 3) if e[0] == 0 else (i + 3, i + 2, i + 1, i))
                p.uv.append([(0, 0), (0.3, 0), (0.3, 0.3), (0, 0.3)])
                p.cn.append(None)
    return m.out()


def p_wall_woodgrid(spec, lod):
    """Mur à colombage : panneau d'enduit et pans de bois (remplace Wall_Plaster_WoodGrid)."""
    m = M()
    # glTF Z -0,31..0,09 -> Blender Y -0,09..0,31
    box(m.p("Plaster"), (-1.0, -0.05, 0), (1.0, 0.31, 3.12), 1.0)
    d = m.p("Wood_Dark")
    y0, y1 = -0.09, -0.04
    for x in (-0.94, 0.0, 0.94):
        box(d, (x - 0.08 if abs(x) < 0.9 else (x - 0.06 if x > 0 else x - 0.06), y0, 0), (x + 0.06, y1, 3.12))
    for z in (0.0, 1.5, 3.0):
        box(d, (-1.0, y0, z), (1.0, y1, z + 0.12))
    if lod < 2:
        for (xa, za, xb, zb) in ((-0.9, 0.12, -0.05, 1.5), (0.05, 1.5, 0.9, 3.0), (0.9, 0.12, 0.05, 1.5), (-0.05, 1.5, -0.9, 3.0)):
            API["tube"](d, [Vector((xa, (y0 + y1) / 2, za)), Vector((xb, (y0 + y1) / 2, zb))], [0.045, 0.045], 4)
    return m.out()


# ---------------------------------------------------------------- nouveaux objets
def p_coop(spec, lod):
    m = M()
    w = m.p("Wood_Weathered")
    plank_row(w, -1.0, 1.0, -0.75, -0.72, 0.3, 1.4, {0: 8, 1: 4, 2: 1}[lod])
    plank_row(w, -1.0, 1.0, 0.72, 0.75, 0.3, 1.25, {0: 8, 1: 4, 2: 1}[lod])
    for x in (-1.0, 0.97):
        box(w, (x, -0.75, 0.3), (x + 0.03, 0.75, 1.3))
    d = m.p("Wood_Dark")
    for x in (-0.95, 0.95):
        for y in (-0.7, 0.7):
            box(d, (x - 0.04, y - 0.04, 0), (x + 0.04, y + 0.04, 1.45))
    box(w, (-1.0, -0.75, 0.3), (1.0, 0.75, 0.34))
    xf = Matrix.Rotation(-0.1, 4, "X")
    plank_row(m.p("Wood_Plank"), -1.05, 1.05, -0.85, 0.85, 1.42, 1.47, {0: 6, 1: 3, 2: 1}[lod])
    if lod < 2:
        API["tube"](d, [Vector((0.6, -0.76, 0.32)), Vector((0.75, -1.2, 0.0))], [0.08, 0.08], 4)
        box(d, (0.45, -0.77, 0.4), (0.75, -0.75, 0.7))
    box(m.p("Straw"), (-0.95, -0.7, 0.34), (0.95, 0.7, 0.4), 0.5)
    return m.out()


def p_hut_branch(spec, lod):
    """Hutte de branchages et de peaux (horde, T1 pl.13)."""
    m = M()
    rng = random.Random(spec["seed"])
    d = m.p("Wood_Weathered")
    n = {0: 14, 1: 8, 2: 5}[lod]
    R, H = 1.75, 3.0
    for k in range(n):
        a = 2 * math.pi * k / n
        cyl(d, (math.cos(a) * R, math.sin(a) * R, -0.1), (math.cos(a + 0.2) * 0.12, math.sin(a + 0.2) * 0.12, H + rng.uniform(0, 0.3)),
            0.05, 0.03, 4, False)
    skin = m.p("Leather")
    sides = S(lod, 10)
    for k in range(sides):
        if k == 0:
            continue  # ouverture d'entrée
        a0, a1 = 2 * math.pi * k / sides, 2 * math.pi * (k + 1) / sides
        i = len(skin.v)
        skin.v += [Vector((math.cos(a0) * R * 0.98, math.sin(a0) * R * 0.98, 0)), Vector((math.cos(a1) * R * 0.98, math.sin(a1) * R * 0.98, 0)),
                   Vector((math.cos(a1) * 0.4, math.sin(a1) * 0.4, H * 0.8)), Vector((math.cos(a0) * 0.4, math.sin(a0) * 0.4, H * 0.8))]
        skin.f.append((i, i + 1, i + 2, i + 3))
        skin.uv.append([(k, 0), (k + 1, 0), (k + 1, 2), (k, 2)])
        skin.cn.append(None)
    return m.out()


def _tent(m, lod, R, H, tex, wall=0.0, poles=True):
    sides = S(lod, 14)
    t = m.p(tex)
    for k in range(sides):
        a0, a1 = 2 * math.pi * k / sides, 2 * math.pi * (k + 1) / sides
        p0, p1 = Vector((math.cos(a0) * R, math.sin(a0) * R, wall)), Vector((math.cos(a1) * R, math.sin(a1) * R, wall))
        apex = Vector((0, 0, H))
        i = len(t.v)
        t.v += [p0, p1, apex]
        t.f.append((i, i + 1, i + 2))
        t.uv.append([(k / sides * 4, 0), ((k + 1) / sides * 4, 0), ((k + 0.5) / sides * 4, 2)])
        t.cn.append(None)
        if wall > 0:
            i = len(t.v)
            t.v += [Vector((p0.x, p0.y, 0)), Vector((p1.x, p1.y, 0)), p1, p0]
            t.f.append((i, i + 1, i + 2, i + 3))
            t.uv.append([(k / sides * 4, 0), ((k + 1) / sides * 4, 0), ((k + 1) / sides * 4, wall), (k / sides * 4, wall)])
            t.cn.append(None)
    if poles:
        cyl(m.p("Wood_Dark"), (0, 0, 0), (0, 0, H + 0.4), 0.05, 0.04, S(lod, 6))


def p_tent_pavilion(spec, lod):
    m = M()
    _tent(m, lod, 2.0, 4.0, "Cloth_White", wall=1.6)
    if lod == 0:
        for k in range(8):
            a = 2 * math.pi * k / 8
            API["tube"](m.p("Rope"), [Vector((math.cos(a) * 2.0, math.sin(a) * 2.0, 1.6)), Vector((math.cos(a) * 3.0, math.sin(a) * 3.0, 0.0))], [0.01, 0.01], 3)
    return m.out()


def p_tent_striped(spec, lod):
    """Pavillon rond à toit conique (5 m). Playtest ORA-50 (20/12/2026 soir) : la fiche peut
    choisir sa toile (`cloth`) : variantes vert uni et bleu uni du camp de l'Oracle."""
    m = M()
    _tent(m, lod, 3.0, 5.0, spec.get("cloth", "Cloth_Striped"), wall=1.9)
    return m.out()


def p_tent_awning(spec, lod):
    """Tente-auvent de toile sur perches (5 x 4 m, H 2,5)."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-2.4, 0, 2.4):
        cyl(d, (x, -1.9, 0), (x, -1.9, 2.5), 0.05, 0.045, S(lod, 6))
        cyl(d, (x, 1.9, 0), (x, 1.9, 1.3), 0.05, 0.045, S(lod, 6))
    c = m.p("Canvas")
    i = len(c.v)
    c.v += [Vector((-2.5, -2.0, 2.5)), Vector((2.5, -2.0, 2.5)), Vector((2.5, 2.0, 1.3)), Vector((-2.5, 2.0, 1.3))]
    c.f.append((i, i + 1, i + 2, i + 3))
    c.uv.append([(0, 0), (3, 0), (3, 3), (0, 3)])
    c.cn.append(None)
    _cloth(c, -2.5, 2.5, 1.3, 0.6, lod, y=2.0, pointed=False)
    if lod < 2:
        box(m.p("Fur"), (-1.2, -0.8, 0), (0.6, 0.8, 0.08))
    return m.out()


def p_trough(spec, lod):
    m = M()
    st = m.p("Stone_Wall")
    box(st, (-1.0, -0.4, 0), (1.0, 0.4, 0.12), 0.5)
    box(st, (-1.0, -0.4, 0.12), (1.0, -0.3, 0.7), 0.5)
    box(st, (-1.0, 0.3, 0.12), (1.0, 0.4, 0.7), 0.5)
    box(st, (-1.0, -0.3, 0.12), (-0.9, 0.3, 0.7), 0.5)
    box(st, (0.9, -0.3, 0.12), (1.0, 0.3, 0.7), 0.5)
    return m.out()


def p_campfire_spit(spec, lod):
    m = M()
    rng = random.Random(spec["seed"])
    st = m.p("Rock_Grey")
    for k in range({0: 10, 1: 6, 2: 4}[lod]):
        a = 2 * math.pi * k / 10
        box(st, (math.cos(a) * 0.5 - 0.08, math.sin(a) * 0.5 - 0.08, 0), (math.cos(a) * 0.5 + 0.08, math.sin(a) * 0.5 + 0.08, 0.14), 1.0,
            Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((0, 0, 0)))
    d = m.p("Wood_Dark")
    for k in range(5):
        a = 2 * math.pi * k / 5
        API["tube"](d, [Vector((math.cos(a) * 0.35, math.sin(a) * 0.35, 0.03)), Vector((0, 0, 0.32))], [0.04, 0.03], 5)
    for x in (-0.6, 0.6):
        API["tube"](d, [Vector((x, 0, 0)), Vector((x, 0, 1.15)), Vector((x - 0.1, 0, 1.3))], [0.03, 0.03, 0.02], 5)
        API["tube"](d, [Vector((x, 0, 1.15)), Vector((x + 0.1, 0, 1.3))], [0.025, 0.02], 4)
    cyl(d, (-0.7, 0, 1.17), (0.7, 0, 1.17), 0.018, 0.018, 5)
    return m.out()


def p_brazier_pole(spec, lod):
    """Brasero-torche sur perche : fagot lié au sommet (horde, T1 pl.11)."""
    m = M()
    d = m.p("Wood_Weathered")
    cyl(d, (0, 0, -0.2), (0, 0, 2.6), 0.08, 0.06, S(lod, 8))
    for k in range(3):
        a = 2 * math.pi * k / 3
        API["tube"](d, [Vector((math.cos(a) * 0.6, math.sin(a) * 0.6, 0)), Vector((0, 0, 0.8))], [0.05, 0.04], 4)
    br = m.p("Straw")
    cyl(br, (0, 0, 2.5), (0, 0, 3.2), 0.22, 0.32, S(lod, 10))
    if lod < 2:
        for z in (2.6, 2.95):
            cyl(m.p("Rope"), (0, 0, z), (0, 0, z + 0.05), 0.25 + (z - 2.5) * 0.12, 0.25 + (z - 2.5) * 0.12, S(lod, 10), False)
    return m.out()


def p_pike_stake(spec, lod):
    m = M()
    cyl(m.p("Wood_Weathered"), (0, 0, -0.2), (0.05, 0.02, 2.6), 0.045, 0.03, S(lod, 6))
    cyl(m.p("Iron"), (0.05, 0.02, 2.6), (0.055, 0.02, 2.85), 0.03, 0.002, S(lod, 6))
    return m.out()


def p_debris_wheel(spec, lod):
    """Roue brisée et planches de chariot au sol."""
    m = M()
    xf = Matrix.Translation((0, 0, 0.06)) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    tmp = M()
    wheel(tmp, (0, 0, 0), 0.7, 0.09, lod)
    for p in tmp.out():
        _merge(m, p, xf)
    w = m.p("Wood_Weathered")
    rng = random.Random(spec["seed"])
    for k in range({0: 4, 1: 2, 2: 0}[lod]):
        box(w, (-0.6, -0.08, 0), (0.6, 0.08, 0.04), 1.0,
            Matrix.Translation((rng.uniform(-0.4, 0.4), rng.uniform(0.6, 1.0), 0)) @ Matrix.Rotation(rng.uniform(0, 3), 4, "Z"))
    return m.out()


def p_palisade_stake(spec, lod):
    """Palissade de camp : pieux effilés liés (module 2 m, H 2,5)."""
    m = M()
    rng = random.Random(spec["seed"])
    d = m.p("Wood_Weathered")
    n = {0: 10, 1: 6, 2: 3}[lod]
    for k in range(n):
        x = -1.0 + 2.0 * (k + 0.5) / n
        h = 2.3 + rng.uniform(-0.1, 0.2)
        r = 2.0 / n / 2 * 0.95
        cyl(d, (x, 0, -0.3), (x, 0, h - 0.3), r, r * 0.95, S(lod, 6), False)
        cyl(d, (x, 0, h - 0.3), (x, 0, h), r * 0.95, 0.01, S(lod, 6), False)
    if lod < 2:
        for z in (0.5, 1.7):
            box(d, (-1.0, 0.1, z), (1.0, 0.18, z + 0.1))
    return m.out()


def p_palisade_rampart(spec, lod):
    """Rempart de rondins effilés avec chemin de ronde (module 4 m, H 9 m)."""
    m = M()
    rng = random.Random(spec["seed"])
    d = m.p("Wood_Weathered")
    n = {0: 12, 1: 7, 2: 4}[lod]
    for k in range(n):
        x = -2.0 + 4.0 * (k + 0.5) / n
        h = 8.0 + rng.uniform(-0.2, 0.3)
        r = 4.0 / n / 2 * 0.97
        cyl(d, (x, 0, -0.3), (x, 0, h), r, r * 0.92, S(lod, 8), False)
        cyl(d, (x, 0, h), (x, 0, h + 0.9), r * 0.92, 0.02, S(lod, 8), False)
    w = m.p("Wood_Plank")
    plank_row(w, -2.0, 2.0, 0.4, 1.9, 6.6, 6.7, {0: 8, 1: 4, 2: 1}[lod])
    for x in (-1.6, 0.0, 1.6):
        box(m.p("Wood_Dark"), (x - 0.1, 1.6, 0), (x + 0.1, 1.8, 6.6))
        if lod < 2:
            API["tube"](m.p("Wood_Dark"), [Vector((x, 1.7, 0)), Vector((x, 0.6, 6.55))], [0.08, 0.08], 4)
    return m.out()


def p_door_palace(spec, lod):
    """Porte monumentale double à panneaux (4 x 6 m), motifs géométriques neutres."""
    m = M()
    w = m.p("Wood_Dark")
    for side in (-1, 1):
        x0, x1 = (0.02, 1.98) if side > 0 else (-1.98, -0.02)
        box(w, (x0, -0.08, 0), (x1, 0.08, 6.0))
        if lod < 2:
            for r in range(4):
                for c in range(2):
                    px0 = x0 + 0.18 + c * (x1 - x0 - 0.36) / 2 + 0.05
                    px1 = px0 + (x1 - x0 - 0.36) / 2 - 0.1
                    pz0 = 0.3 + r * 1.4
                    box(m.p("Wood_Plank"), (px0, -0.12, pz0), (px1, -0.08, pz0 + 1.2))
        fe = m.p("Iron")
        cyl(fe, ((x0 + x1) / 2 + side * -0.7, -0.2, 2.9), ((x0 + x1) / 2 + side * -0.7, -0.08, 2.9), 0.12, 0.12, S(lod, 12))
    return m.out()


def p_throne_wood(spec, lod):
    """Trône de bois à dossier haut ajouré (H 2,2, assise 0,5)."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.45, -0.4, 0), (0.45, 0.4, 0.5))
    box(m.p("Cloth_Red"), (-0.4, -0.36, 0.5), (0.4, 0.36, 0.56))
    for x in (-0.42, 0.42):
        box(d, (x - 0.06, 0.28, 0.5), (x + 0.06, 0.4, 2.2))
        box(d, (x - 0.06, -0.4, 0.5), (x + 0.06, 0.4, 0.85))
    box(d, (-0.48, 0.28, 2.0), (0.48, 0.4, 2.12))
    if lod < 2:
        for k in range(5):
            x = -0.28 + k * 0.14
            box(d, (x - 0.025, 0.3, 0.56), (x + 0.025, 0.36, 2.0))
    return m.out()


def p_trophy_skull(spec, lod):
    """Trophée mural : écu de bois et crâne de bête à cornes (fond au mur, y=0)."""
    m = M()
    box(m.p("Wood_Dark"), (-0.25, -0.04, -0.3), (0.25, 0.0, 0.3))
    bone = m.p("Bone")
    lathe_at(bone, 0, 0, [(0.001, 0.0), (0.1, 0.03), (0.13, 0.15), (0.09, 0.28), (0.001, 0.3)], S(lod, 10))
    for p in (bone,):
        pass
    for s in (-1, 1):
        API["tube"](bone, [Vector((s * 0.1, -0.1, 0.18)), Vector((s * 0.3, -0.15, 0.28)), Vector((s * 0.4, -0.1, 0.45))],
                    [0.04, 0.03, 0.008], S(lod, 6))
    xf = Matrix.Translation((0, -0.12, -0.15))
    bone.v = [xf @ v for v in bone.v]
    for p in m.out():  # base au sol (accroché au mur à 1,8 m par le générateur)
        p.v = [v + Vector((0, 0, 0.3)) for v in p.v]
    return m.out()


def p_fireplace_arch(spec, lod):
    """Âtre en arc de pierre (2 x 1,8 m), manteau et foyer."""
    m = M()
    st = m.p("Stone_Wall")
    box(st, (-1.0, 0.0, 0), (-0.65, 0.5, 1.3), 0.7)
    box(st, (0.65, 0.0, 0), (1.0, 0.5, 1.3), 0.7)
    box(st, (-1.0, 0.0, 1.3), (1.0, 0.5, 1.8), 0.7)
    box(st, (-0.65, 0.4, 0), (0.65, 0.5, 1.3), 0.7)
    box(m.p("Wood_Dark"), (-1.1, -0.05, 1.45), (1.1, 0.55, 1.55))
    if lod < 2:
        for k in range(3):
            API["tube"](m.p("Wood_Dark"), [Vector((-0.35 + k * 0.1, 0.1 + k * 0.05, 0.08)), Vector((0.35 - k * 0.05, 0.25, 0.1))], [0.06, 0.06], 5)
    return m.out()


def p_carpet_runner(spec, lod):
    m = M()
    box(m.p("Cloth_Red"), (-1.0, -6.0, 0.0), (1.0, 6.0, 0.015), 0.5)
    if lod < 2:
        for x in (-0.95, 0.85):
            box(m.p("Cloth_Ochre"), (x, -6.0, 0.015), (x + 0.1, 6.0, 0.02), 0.5)
    return m.out()


def p_alembic(spec, lod):
    m = M()
    lathe(m.p("Brass"), [(0.001, 0), (0.14, 0.04), (0.16, 0.18), (0.08, 0.32), (0.03, 0.4)], S(lod, 12))
    API["tube"](m.p("Brass"), [Vector((0, 0, 0.4)), Vector((0.15, 0, 0.5)), Vector((0.35, 0, 0.3))], [0.02, 0.015, 0.012], S(lod, 6))
    lathe_at(m.p("Glass_Clear"), 0.42, 0, [(0.001, 0), (0.08, 0.04), (0.09, 0.14), (0.03, 0.24), (0.025, 0.3)], S(lod, 10))
    for k in range(3):
        a = 2 * math.pi * k / 3
        cyl(m.p("Iron"), (math.cos(a) * 0.13, math.sin(a) * 0.13, -0.15), (math.cos(a) * 0.12, math.sin(a) * 0.12, 0.05), 0.01, 0.01, 4, False)
    for p in m.out():
        p.v = [v + Vector((0, 0, 0.15)) for v in p.v]
    return m.out()


def p_crystal_ball(spec, lod):
    m = M()
    d = m.p("Wood_Dark")
    lathe(d, [(0.2, 0), (0.18, 0.05), (0.05, 0.15), (0.04, 0.8), (0.08, 0.9), (0.12, 0.95)], S(lod, 12))
    g = m.p("Glass_Clear")
    n = S(lod, 12)
    prof = [(0.15 * math.sin(math.pi * k / n) + 0.001, 0.95 + 0.15 - 0.15 * math.cos(math.pi * k / n)) for k in range(n + 1)]
    lathe(g, prof, n)
    return m.out()


def p_drinking_horn(spec, lod):
    m = M()
    API["tube"](m.p("Bone"), [Vector((0, 0, 0.02)), Vector((0.12, 0, 0.04)), Vector((0.26, 0, 0.12)), Vector((0.32, 0, 0.24))],
                [0.008, 0.025, 0.04, 0.05], S(lod, 10))
    if lod < 2:
        cyl(m.p("Brass"), (0.31, 0, 0.22), (0.33, 0, 0.26), 0.052, 0.052, S(lod, 10), False)
    return m.out()


# ===================================================================== militaire
def p_siege_tower(spec, lod):
    """Tour de siège en bois effilée (base 5 x 5, H 16 m), roues, pont-levis."""
    m = M()
    d = m.p("Wood_Dark")
    w = m.p("Wood_Plank")
    H = 15.5
    for (x, y) in ((-2.4, -2.4), (2.4, -2.4), (2.4, 2.4), (-2.4, 2.4)):
        API["tube"](d, [Vector((x, y, 0.5)), Vector((x * 0.62, y * 0.62, H))], [0.18, 0.14], 4)
    for lvl in range(5 if lod < 2 else 2):
        z = 0.6 + lvl * (H - 1) / (5 if lod < 2 else 2)
        s = 2.45 - (2.45 - 1.55) * z / H
        for side in range(4):
            xf = Matrix.Rotation(side * math.pi / 2, 4, "Z")
            box(d, (-s, -s - 0.1, z), (s, -s + 0.1, z + 0.2), 1.0, xf)
    for side in range(4):
        xf = Matrix.Rotation(side * math.pi / 2, 4, "Z")
        n = {0: 12, 1: 6, 2: 2}[lod]
        for k in range(n):
            t0, t1 = k / n, (k + 1) / n
            z0, z1 = 0.8 + t0 * (H - 0.8), 0.8 + t1 * (H - 0.8)
            s0, s1 = 2.45 - 0.9 * z0 / H, 2.45 - 0.9 * z1 / H
            i = len(w.v)
            w.v += [xf @ Vector((-s0, -s0, z0)), xf @ Vector((s0, -s0, z0)), xf @ Vector((s1, -s1, z1)), xf @ Vector((-s1, -s1, z1))]
            w.f.append((i, i + 1, i + 2, i + 3))
            w.uv.append([(0, z0 / 2), (s0, z0 / 2), (s1, z1 / 2), (0, z1 / 2)])
            w.cn.append(None)
    box(d, (-1.6, -1.6, H), (1.6, 1.6, H + 0.15))
    if lod < 2:
        for x in (-1.5, 1.5):
            box(d, (x - 0.06, -1.6, H), (x + 0.06, 1.6, H + 1.0))
        plank_row(w, -1.2, 1.2, -1.75, -1.65, H - 3.2, H, 6)
    for (x, y) in ((-2.5, -1.6), (-2.5, 1.6), (2.5, -1.6), (2.5, 1.6)):
        wheel(m, (x, y, 0.55), 0.55, 0.2, lod)
    return m.out()


def p_catapult(spec, lod):
    """Mangonneau : bâti de poutres, bras et cuiller (6 x 3 m)."""
    m = M()
    d = m.p("Wood_Dark")
    for y in (-1.2, 1.2):
        box(d, (-3.0, y - 0.15, 0.3), (3.0, y + 0.15, 0.6))
        API["tube"](d, [Vector((-1.0, y, 0.6)), Vector((0.0, y, 2.4))], [0.12, 0.1], 4)
        API["tube"](d, [Vector((1.0, y, 0.6)), Vector((0.0, y, 2.4))], [0.12, 0.1], 4)
    for x in (-2.6, 0.0, 2.6):
        box(d, (x - 0.12, -1.35, 0.3), (x + 0.12, 1.35, 0.55))
    box(d, (-0.15, -1.3, 2.3), (0.15, 1.3, 2.55))
    API["tube"](d, [Vector((-2.8, 0, 0.9)), Vector((0.0, 0, 1.4)), Vector((2.2, 0, 3.2))], [0.15, 0.14, 0.09], S(lod, 6))
    lathe_at(m.p("Wood_Plank"), -2.9, 0, [(0.001, 0.8), (0.35, 0.85), (0.4, 1.05)], S(lod, 10))
    if lod < 2:
        API["tube"](m.p("Rope"), [Vector((0.0, -1.2, 0.6)), Vector((0.0, 0, 1.35)), Vector((0.0, 1.2, 0.6))], [0.05, 0.08, 0.05], 6)
    for (x, y) in ((-2.4, -1.45), (-2.4, 1.45), (2.4, -1.45), (2.4, 1.45)):
        wheel(m, (x, y, 0.45), 0.45, 0.15, lod, axis="y")
    return m.out()


def p_mantlet(spec, lod):
    """Mantelet : pavois de planches incliné sur béquille (2,5 x 2 m)."""
    m = M()
    xf = Matrix.Rotation(-0.25, 4, "X")
    w = m.p("Wood_Plank")
    n = {0: 9, 1: 5, 2: 1}[lod]
    for k in range(n):
        x0, x1 = -1.25 + 2.5 * k / n + 0.01, -1.25 + 2.5 * (k + 1) / n - 0.01
        box(w, (x0, -0.06, 0.0), (x1, 0.06, 2.0), 1.0, xf)
    d = m.p("Wood_Dark")
    for z in (0.4, 1.6):
        box(d, (-1.25, 0.06, z), (1.25, 0.14, z + 0.12), 1.0, xf)
    for x in (-0.8, 0.8):
        API["tube"](d, [Vector((x, 1.2, 0.0)), Vector((x, 0.35, 1.55))], [0.05, 0.05], 4)
    return m.out()


def p_siege_ladder(spec, lod):
    """Échelle d'assaut de 10 m, posée à plat au sol."""
    m = M()
    d = m.p("Wood_Weathered")
    for x in (-0.3, 0.3):
        cyl(d, (x, -5.0, 0.07), (x * 0.85, 5.0, 0.07), 0.07, 0.06, S(lod, 6))
    for k in range({0: 28, 1: 14, 2: 5}[lod]):
        y = -4.8 + 9.6 * k / max(1, {0: 27, 1: 13, 2: 4}[lod])
        cyl(d, (-0.32, y, 0.07), (0.32, y, 0.07), 0.025, 0.025, S(lod, 5), False)
    return m.out()


def p_portcullis(spec, lod):
    """Herse de fer et bois à pointes (4 x 5 m), chaînes."""
    m = M()
    fe = m.p("Iron")
    n = {0: 9, 1: 5, 2: 3}[lod]
    for k in range(n):
        x = -1.9 + 3.8 * k / (n - 1)
        box(fe, (x - 0.05, -0.05, 0.25), (x + 0.05, 0.05, 5.0))
        cyl(fe, (x, 0, 0.25), (x, 0, 0.0), 0.05, 0.002, 4, False)
    for k in range({0: 7, 1: 4, 2: 2}[lod]):
        z = 0.6 + 4.2 * k / max(1, {0: 6, 1: 3, 2: 1}[lod])
        box(m.p("Wood_Dark"), (-2.0, 0.05, z), (2.0, 0.15, z + 0.14))
    if lod < 2:
        for x in (-1.5, 1.5):
            for k in range(8):
                cyl(fe, (x, 0, 5.0 + k * 0.12), (x, 0, 5.1 + k * 0.12), 0.03, 0.03, 5, False)
    return m.out()


def p_window_great(spec, lod):
    """Grande verrière à petits carreaux et meneaux (3 x 6 m), arc en ogive."""
    m = M()
    st = m.p("Stone_Wall")
    box(st, (-1.5, -0.15, 0), (-1.25, 0.15, 4.4), 0.7)
    box(st, (1.25, -0.15, 0), (1.5, 0.15, 4.4), 0.7)
    box(st, (-1.5, -0.15, 0), (1.5, 0.15, 0.25), 0.7)
    n = S(lod, 10)
    for side in (-1, 1):
        for k in range(n):
            a0, a1 = math.pi / 2 * k / n, math.pi / 2 * (k + 1) / n
            R = 2.5
            cx = -side * 1.0
            p0 = Vector((cx + side * R * math.cos(a0), 0, 4.4 + R * math.sin(a0) * 0.64))
            p1 = Vector((cx + side * R * math.cos(a1), 0, 4.4 + R * math.sin(a1) * 0.64))
            API["tube"](st, [p0, p1], [0.15, 0.15], 4)
    gl = m.p("Glass_Clear")
    box(gl, (-1.25, -0.02, 0.25), (1.25, 0.02, 4.4), 1.0)
    fe = m.p("Iron")
    if lod < 2:
        for x in (-0.42, 0.42):
            box(st, (x - 0.06, -0.08, 0.25), (x + 0.06, 0.08, 4.4), 0.7)
        step = 0.3 if lod == 0 else 0.6
        z = 0.25
        while z < 4.4:
            box(fe, (-1.25, -0.03, z), (1.25, 0.03, z + 0.015))
            z += step
        x = -1.25
        while x < 1.25:
            box(fe, (x, -0.03, 0.25), (x + 0.015, 0.03, 4.4))
            x += step
    return m.out()


def p_statue_niche(spec, lod):
    """Statue en niche : figure drapée neutre (sans visage identifiable), socle, niche."""
    m = M()
    st = m.p("Stone_Wall")
    box(st, (-0.8, 0.3, 0), (0.8, 0.6, 3.2), 0.7)
    box(st, (-0.8, -0.1, 0), (-0.6, 0.6, 3.2), 0.7)
    box(st, (0.6, -0.1, 0), (0.8, 0.6, 3.2), 0.7)
    box(st, (-0.8, -0.1, 2.95), (0.8, 0.6, 3.2), 0.7)
    sc = m.p("Rock_Grey")
    box(sc, (-0.45, -0.1, 0), (0.45, 0.3, 0.45), 1.0)
    n = S(lod, 12)
    lathe_at(sc, 0, 0.1, [(0.3, 0.45), (0.32, 0.9), (0.24, 1.6), (0.2, 2.05), (0.24, 2.15), (0.11, 2.25), (0.13, 2.45), (0.001, 2.55)], n)
    if lod < 2:
        API["tube"](sc, [Vector((-0.22, 0.05, 2.0)), Vector((-0.28, -0.05, 1.5)), Vector((-0.1, -0.12, 1.3))], [0.07, 0.06, 0.05], 6)
        API["tube"](sc, [Vector((0.22, 0.05, 2.0)), Vector((0.3, 0.0, 1.6)), Vector((0.25, -0.05, 1.2))], [0.07, 0.06, 0.05], 6)
    return m.out()


# ================================================================ enseignes
# Panneau de service sur potence (atelier décors, décision du 22/11/2026) : un
# pictogramme peint par service, sans texte ; le nom du service s'affiche dans la
# langue du joueur au survol ou au clic (client). Case de l'atlas = spec["picto"]
# (ordre SIGN_SERVICES de decor_textures.py, 8 x 4 cases).
def _board(part, x0, x1, z0, z1, t, tile, cols=8, rows=4):
    r, c = divmod(tile, cols)
    u0, u1 = c / cols + 0.004, (c + 1) / cols - 0.004
    v1, v0 = 1 - r / rows - 0.004, 1 - (r + 1) / rows + 0.004
    y0, y1 = -t / 2, t / 2
    quads = [  # face avant (-Y) puis arrière (+Y, U inversé pour lire le pictogramme à l'endroit)
        ([(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]),
        ([(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]),
    ]
    for pts, uv in quads:
        i = len(part.v)
        part.v += [Vector(q) for q in pts]
        part.f.append((i, i + 1, i + 2, i + 3))
        part.uv.append(uv)
        part.cn.append(None)
    part.smooth = False


def p_sign_service(spec, lod):
    m = M()
    wood, iron = m.p("Wood_Dark"), m.p("Iron")
    H, arm = 2.6, 0.95
    box(wood, (-0.06, -0.06, 0.0), (0.06, 0.06, H))                   # poteau
    box(wood, (0.06, -0.04, H - 0.30), (arm, 0.04, H - 0.22))          # potence
    if lod < 2:
        a, b = Vector((0.06, 0, H - 0.75)), Vector((0.55, 0, H - 0.27))
        cyl(wood, a, b, 0.03, 0.03, 4, False)                          # jambe de force
        box(wood, (-0.08, -0.08, H), (0.08, 0.08, H + 0.04))           # chapeau
    bx0, bx1, bz1 = 0.22, 0.86, H - 0.42
    bz0 = bz1 - 0.64
    for x in (bx0 + 0.06, bx1 - 0.06):                                 # tiges de suspension
        cyl(iron, (x, 0, bz1), (x, 0, H - 0.30), 0.008, 0.008, S(lod, 6), False)
    box(wood, (bx0, -0.018, bz0), (bx1, 0.018, bz1))                   # chant du panneau
    _board(m.p("Sign_Pictos"), bx0, bx1, bz0, bz1, 0.04, int(spec["picto"]))
    if lod == 0:
        box(iron, (bx0 - 0.01, -0.024, bz1 - 0.02), (bx1 + 0.01, 0.024, bz1 + 0.01))
    return m.out()


# ====================================================================== T2
# Atelier décors, tome 2 (n° 76-110). Repère Blender, 1 unité = 1 m.
def _jitter(part, i0, amp, seed):
    """Bosselle les sommets [i0:] (roche) par un bruit déterministe lié à la position."""
    for k in range(i0, len(part.v)):
        v = part.v[k]
        h = math.sin(v.x * 3.1 + seed) * math.cos(v.y * 2.7 - seed) + math.sin(v.z * 2.3 + seed * 0.7)
        h2 = math.sin(v.x * 7.9 - v.z * 6.1 + seed) * 0.4
        part.v[k] = v + Vector((h * 0.6, (h + h2) * 0.5, h2)) * amp


def p_rock_arch(spec, lod):
    """Arche rocheuse naturelle (n° 78) : ouverture ~6 x 8 m, piles massives."""
    m = M()
    part = m.p("Rock_Grey")
    n = {0: 22, 1: 14, 2: 8}[lod]
    pts, radii = [], []
    for k in range(n + 1):
        t = k / n
        a = math.pi * (1 - t)
        x = 4.6 * math.cos(a)
        z = -0.4 + 8.4 * math.sin(a) ** 0.8
        pts.append(Vector((x, 0, z)))
        radii.append(1.55 - 0.55 * math.sin(math.pi * t))
    i0 = len(part.v)
    API["tube"](part, pts, radii, S(lod, 14), 0.5)
    _jitter(part, i0, 0.32, spec["seed"] % 17)
    for x in (-4.6, 4.6):  # éboulis au pied
        i1 = len(part.v)
        cyl(part, (x, 0, -0.3), (x * 1.02, 0, 0.9), 2.0, 1.5, S(lod, 10))
        _jitter(part, i1, 0.25, spec["seed"] % 11 + x)
    for k in range(i0, len(part.v)):   # rien sous -0,3 m (ancrage au sol)
        if part.v[k].z < -0.3:
            part.v[k] = Vector((part.v[k].x, part.v[k].y, -0.3))
    return m.out()


def p_signpost(spec, lod):
    """Poteau indicateur à flèches de bois, sans inscription (n° 84)."""
    m = M()
    d, w = m.p("Wood_Dark"), m.p("Wood_Weathered")
    box(d, (-0.06, -0.06, 0.0), (0.06, 0.06, 2.5))
    if lod < 2:
        box(d, (-0.08, -0.08, 2.5), (0.08, 0.08, 2.56))
    for k, (z, ang) in enumerate(((2.25, 15), (1.95, 125), (1.65, 250))[:{0: 3, 1: 3, 2: 2}[lod]]):
        xf = Matrix.Rotation(math.radians(ang), 4, "Z")
        L = 0.85 if k != 1 else 0.7
        p = w
        i = len(p.v)
        box(p, (0.05, -0.02, z - 0.1), (L, 0.02, z + 0.1))
        tip = [Vector((L, -0.02, z - 0.13)), Vector((L + 0.18, -0.02, z)), Vector((L, -0.02, z + 0.13)),
               Vector((L, 0.02, z - 0.13)), Vector((L + 0.18, 0.02, z)), Vector((L, 0.02, z + 0.13))]
        j = len(p.v)
        p.v += tip
        for f in ((0, 1, 2), (5, 4, 3), (0, 3, 4, 1), (1, 4, 5, 2)):
            p.f.append(tuple(j + q for q in f))
            p.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)][:len(f)])
            p.cn.append(None)
        for q in range(i, len(p.v)):
            p.v[q] = xf @ p.v[q]
    return m.out()


def p_signpost_pole(spec, lod):
    """Poteau indicateur nu (playtest PAN-02, 20/12/2026 soir) : le générateur y fixe une
    planche Signpost_Arrow_1 par destination nommée, orientée vers elle, au lieu des trois
    planches fixes de Signpost_1 dont certaines restaient sans nom."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.06, -0.06, 0.0), (0.06, 0.06, 2.5))
    if lod < 2:
        box(d, (-0.08, -0.08, 2.5), (0.08, 0.08, 2.56))
    return m.out()


def p_signpost_arrow(spec, lod):
    """Une planche fléchée de poteau indicateur (playtest PAN-02) : part de l'axe du poteau
    vers +X (la pointe), centrée en hauteur sur l'origine (keep_origin). Le générateur la
    tourne vers la destination et la pose à la hauteur de son rang."""
    m = M()
    w = m.p("Wood_Weathered")
    L = 0.85
    box(w, (0.05, -0.02, -0.1), (L, 0.02, 0.1))
    tip = [Vector((L, -0.02, -0.13)), Vector((L + 0.18, -0.02, 0.0)), Vector((L, -0.02, 0.13)),
           Vector((L, 0.02, -0.13)), Vector((L + 0.18, 0.02, 0.0)), Vector((L, 0.02, 0.13))]
    j = len(w.v)
    w.v += tip
    for f in ((0, 1, 2), (5, 4, 3), (0, 3, 4, 1), (1, 4, 5, 2)):
        w.f.append(tuple(j + q for q in f))
        w.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)][:len(f)])
        w.cn.append(None)
    return m.out()


def p_gallows(spec, lod):
    """Gibet de bois sans pendu (n° 85) : estrade, montant 4 m, potence 2 m, jambe de force."""
    m = M()
    d, w = m.p("Wood_Dark"), m.p("Wood_Plank")
    plank_row(w, -1.3, 1.3, -1.3, 1.3, 0.55, 0.65, {0: 8, 1: 4, 2: 1}[lod], axis="x")
    for x in (-1.2, 1.2):
        for y in (-1.2, 1.2):
            box(d, (x - 0.08, y - 0.08, 0), (x + 0.08, y + 0.08, 0.55))
    box(d, (-1.0, -0.11, 0.65), (-0.78, 0.11, 4.4))
    box(d, (-1.0, -0.1, 4.2), (1.1, 0.1, 4.4))
    if lod < 2:
        cyl(d, (-0.9, 0, 3.3), (-0.1, 0, 4.22), 0.06, 0.06, 4, False)
        for k in range(4):  # marches
            z = 0.14 * (k + 1)
            box(w, (1.3 + 0.28 * (3 - k), -0.45, 0), (1.3 + 0.28 * (4 - k), 0.45, z))
    if lod == 0:
        cyl(m.p("Rope"), (0.85, 0, 4.2), (0.85, 0, 3.1), 0.018, 0.018, 5, False)
        cyl(m.p("Rope"), (0.85, 0, 3.1), (0.85, 0, 3.1), 0.12, 0.12, 8)
    return m.out()


def p_fountain(spec, lod):
    """Fontaine à vasque (n° 86) : bassin octogonal Ø 2,5 m, fût, vasque haute, eau."""
    m = M()
    s = m.p("Stone_Carved")
    sides = {0: 8, 1: 8, 2: 8}[lod]
    lathe(s, [(1.25, 0.0), (1.25, 0.55), (1.1, 0.6), (1.1, 0.12)], sides)
    cyl(s, (0, 0, 0.12), (0, 0, 0.12), 1.1, 1.1, sides)
    lathe(s, [(0.22, 0.1), (0.16, 0.5), (0.16, 1.0), (0.12, 1.15)], S(lod, 12))
    lathe(s, [(0.12, 1.12), (0.55, 1.3), (0.62, 1.42), (0.5, 1.42), (0.45, 1.32)], S(lod, 16))
    lathe(s, [(0.08, 1.3), (0.1, 1.55), (0.05, 1.7), (0.09, 1.78), (0.001, 1.85)], S(lod, 10))
    wtr = m.p("Water_Still")
    cyl(wtr, (0, 0, 0.45), (0, 0, 0.45), 1.12, 1.12, sides)
    cyl(wtr, (0, 0, 1.38), (0, 0, 1.38), 0.48, 0.48, S(lod, 16))
    return m.out()


def p_awning_striped(spec, lod):
    """Auvent rayé de marché sur quatre perches (n° 88), 3 x 2 m."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-1.45, 1.45):
        box(d, (x - 0.04, 0.9, 0), (x + 0.04, 0.98, 2.6))
        box(d, (x - 0.04, -1.0, 0), (x + 0.04, -0.92, 2.1))
    c = m.p("Cloth_Striped")
    nx = {0: 8, 1: 4, 2: 2}[lod]
    i = len(c.v)
    for j in range(2):
        for k in range(nx + 1):
            x = -1.55 + 3.1 * k / nx
            y = 1.0 if j == 0 else -1.05
            z = 2.62 if j == 0 else 2.12
            c.v.append(Vector((x, y, z - (0.06 * math.sin(math.pi * k / nx) if j else 0))))
    for k in range(nx):
        a, b = i + k, i + k + 1
        c.f.append((a, b, b + nx + 1, a + nx + 1))
        c.uv.append([(k / nx, 1), ((k + 1) / nx, 1), ((k + 1) / nx, 0), (k / nx, 0)])
        c.cn.append(None)
    if lod < 2:  # lambrequin festonné
        for k in range(nx):
            x0, x1 = -1.55 + 3.1 * k / nx, -1.55 + 3.1 * (k + 1) / nx
            j = len(c.v)
            c.v += [Vector((x0, -1.05, 2.12)), Vector((x1, -1.05, 2.12)), Vector(((x0 + x1) / 2, -1.06, 1.88))]
            c.f.append((j, j + 1, j + 2))
            c.uv.append([(0, 1), (1, 1), (0.5, 0)])
            c.cn.append(None)
    return m.out()


def p_bonfire_stack(spec, lod):
    """Bûcher de rondins empilés en tour carrée qui s'affine (n° 89), H 4 m, base 2 m."""
    m = M()
    w = m.p("Bark_Broad")
    layers = {0: 18, 1: 12, 2: 6}[lod]
    rng = random.Random(spec["seed"])
    for k in range(layers):
        t = k / max(1, layers - 1)
        half = 1.0 - 0.55 * t
        z = 0.12 + k * (3.75 / layers)
        r = 0.12 * (1 - 0.3 * t) * (18 / layers) ** 0.3
        for s in (-1, 1):
            if k % 2 == 0:
                cyl(w, (-half - 0.15, s * half, z), (half + 0.15, s * half + rng.uniform(-0.04, 0.04), z), r, r, S(lod, 7))
            else:
                cyl(w, (s * half, -half - 0.15, z), (s * half + rng.uniform(-0.04, 0.04), half + 0.15, z), r, r, S(lod, 7))
    if lod < 2:
        g = m.p("Straw")
        lathe(g, [(0.7, 0), (0.6, 0.6), (0.3, 1.2), (0.05, 1.4)], S(lod, 8))
    return m.out()


def p_skull_beast(spec, lod):
    """Crâne de grande bête à cornes de bélier, à demi enfoui (n° 90), ~3 x 2 m."""
    m = M()
    b = m.p("Bone")
    i0 = len(b.v)
    lathe(b, [(0.75, -0.05), (0.85, 0.3), (0.72, 0.72), (0.38, 0.98), (0.001, 1.04)], S(lod, 14))
    for k in range(i0, len(b.v)):
        v = b.v[k]
        b.v[k] = Vector((v.x - 0.5, v.y * 0.88, v.z))
    i1 = len(b.v)
    pts = [Vector((-0.2 + 1.8 * t, 0, 0.5 - 0.32 * t)) for t in [k / 6 for k in range(7)]]
    API["tube"](b, pts, [0.55 * (1 - 0.6 * t) for t in [k / 6 for k in range(7)]], S(lod, 12), 0.5, True)
    for k in range(i1, len(b.v)):
        v = b.v[k]
        b.v[k] = Vector((v.x, v.y, max(0.02, 0.5 - 0.32 * (v.x + 0.2) / 1.8 + (v.z - (0.5 - 0.32 * (v.x + 0.2) / 1.8)) * 0.7)))
    _jitter(b, i0, 0.025, 3)
    if lod < 2:  # orbites
        for y in (-1, 1):
            cyl(m.p("Wood_Dark"), (0.15, y * 0.36, 0.66), (0.15, y * 0.46, 0.64), 0.15, 0.1, S(lod, 8))
    for sgn in (-1, 1):  # cornes de bélier enroulées
        n = 12
        hp, hr = [], []
        for k in range(n + 1):
            t = k / n
            a = t * 1.6 * math.pi
            R = 0.6 * (1 - 0.45 * t)
            hp.append(Vector((-0.45 - R * math.sin(a), sgn * (0.6 + 0.55 * t), 0.4 + R * math.cos(a))))
            hr.append(0.24 * (1 - 0.8 * t) + 0.02)
        API["tube"](b, hp, hr, S(lod, 8), 0.5, True)
    if lod == 0:  # dents
        for k in range(6):
            x = 1.0 + k * 0.1
            for sgn in (-1, 1):
                cyl(b, (x, sgn * (0.2 - 0.02 * k), 0.24), (x, sgn * (0.2 - 0.02 * k), 0.08), 0.03, 0.004, 4)
    return m.out()


def p_pack_saddle(spec, lod):
    """Bât de mulet posé au sol (n° 91) : arçon de bois en A, deux sacoches de toile."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.38, 0.38):
        cyl(d, (x, -0.32, 0.0), (x, 0, 0.62), 0.03, 0.03, 5, False)
        cyl(d, (x, 0.32, 0.0), (x, 0, 0.62), 0.03, 0.03, 5, False)
    cyl(d, (-0.48, 0, 0.6), (0.48, 0, 0.6), 0.035, 0.035, S(lod, 6))
    for s in (-1, 1):
        box(m.p("Canvas"), (-0.42, s * 0.3 - 0.1, 0.02), (0.42, s * 0.3 + 0.1, 0.42))
        if lod < 2:
            box(m.p("Leather"), (-0.3, s * 0.42 - 0.02, 0.22), (0.3, s * 0.42 + 0.02, 0.4))
    if lod < 2:
        box(m.p("Leather"), (-0.45, -0.25, 0.5), (0.45, 0.25, 0.54))
    return m.out()


def p_trebuchet(spec, lod):
    """Trébuchet nain à contrepoids sur roues (n° 98), H ~9 m, base 5 x 4 m."""
    m = M()
    d, w = m.p("Wood_Dark"), m.p("Wood_Plank")
    for y in (-1.6, 1.6):
        box(d, (-2.5, y - 0.15, 0.45), (2.5, y + 0.15, 0.75))
        for x0 in (-1.8, 1.8):  # montants en A
            cyl(d, (x0, y, 0.75), (0, y * 0.75, 5.2), 0.14, 0.12, S(lod, 6), False)
        cyl(d, (0, y, 0.75), (0, y * 0.75, 5.2), 0.15, 0.13, S(lod, 6), False)
    for x in (-2.3, 0, 2.3):
        box(d, (x - 0.12, -1.75, 0.5), (x + 0.12, 1.75, 0.7))
    for x in (-1.9, 1.9):
        for y in (-1.95, 1.95):
            wheel(m, (x, y, 0.45), 0.45, 0.18, lod, 6, axis="y")
    cyl(m.p("Iron"), (0, -1.4, 5.2), (0, 1.4, 5.2), 0.1, 0.1, S(lod, 8))
    ang = math.radians(32)
    a = Vector((0, 0, 5.2))
    tip = a + Vector((math.cos(ang), 0, math.sin(ang))) * 6.2
    short = a - Vector((math.cos(ang), 0, math.sin(ang))) * 1.9
    cyl(d, short, tip, 0.2, 0.08, S(lod, 6))
    box(w, (short.x - 0.75, -0.75, short.z - 2.4), (short.x + 0.75, 0.75, short.z - 1.0))   # caisse du contrepoids
    if lod < 2:
        for k in (-0.5, 0.5):
            cyl(m.p("Iron"), (short.x, k, short.z), (short.x, k, short.z - 1.0), 0.03, 0.03, 4, False)
        cyl(m.p("Rope"), tip, tip - Vector((0.8, 0, 2.5)), 0.02, 0.02, 4, False)
    return m.out()


def p_chandelier_wheel(spec, lod):
    """Lustre-roue à bougies suspendu (n° 99, remplace Chandelier) : pivot au crochet (z = 0),
    roue de bois cerclée Ø 1,3 m à ~1,2 m sous le crochet."""
    m = M()
    z = -1.22
    R = 0.62
    cyl(m.p("Wood_Dark"), (0, 0, z - 0.05), (0, 0, z + 0.05), R, R, S(lod, 20), False)
    cyl(m.p("Wood_Dark"), (0, 0, z - 0.05), (0, 0, z + 0.05), R - 0.08, R - 0.08, S(lod, 20), False)
    cyl(m.p("Iron"), (0, 0, z - 0.06), (0, 0, z - 0.03), R + 0.01, R + 0.01, S(lod, 20), False)
    cyl(m.p("Wood_Dark"), (0, 0, z - 0.08), (0, 0, z + 0.08), 0.1, 0.1, S(lod, 8))
    for k in range(4):
        a = k * math.pi / 2
        cyl(m.p("Wood_Dark"), (0, 0, z), (math.cos(a) * (R - 0.05), math.sin(a) * (R - 0.05), z), 0.03, 0.03, 4, False)
    for k in range(3):
        a = k * 2 * math.pi / 3
        cyl(m.p("Iron"), (math.cos(a) * (R - 0.04), math.sin(a) * (R - 0.04), z + 0.05), (0, 0, -0.08), 0.008, 0.008, 4, False)
    cyl(m.p("Iron"), (0, 0, -0.08), (0, 0, 0.03), 0.02, 0.02, 4)
    n = {0: 12, 1: 8, 2: 6}[lod]
    for k in range(n):
        a = 2 * math.pi * (k + 0.5) / n
        candle(m, Vector((math.cos(a) * (R - 0.04), math.sin(a) * (R - 0.04), z + 0.05)), 0.16, 0.022, lod)
    return m.out()


def p_beam_truss(spec, lod):
    """Ferme de charpente apparente (n° 100) : entrait 8 m, arbalétriers, poinçon, contrefiches."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-4.0, -0.2, 0.0), (4.0, 0.2, 0.4))
    apex = Vector((0, 0, 3.2))
    for s in (-1, 1):
        cyl(d, Vector((s * 3.9, 0, 0.3)), apex, 0.18, 0.18, 4)
    box(d, (-0.16, -0.16, 0.4), (0.16, 0.16, 3.1))
    if lod < 2:
        for s in (-1, 1):
            cyl(d, Vector((0, 0, 0.9)), Vector((s * 1.9, 0, 1.8)), 0.1, 0.1, 4)
            for x in (s * 1.5, s * 3.0):
                cyl(m.p("Iron"), (x, -0.21, 0.2), (x, 0.21, 0.2), 0.025, 0.025, 6)
    return m.out()


def p_armchair_carved(spec, lod):
    """Fauteuil sculpté à volutes (n° 101), H 1,4 m, assise 0,45 m."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.3, 0.3):
        for y in (-0.26, 0.24):
            hgt = 0.62 if y < 0 else 1.32
            cyl(d, (x, y, 0), (x, y, hgt), 0.035, 0.03, S(lod, 8))
        box(d, (x - 0.04, -0.3, 0.62), (x + 0.04, 0.26, 0.68))           # accoudoirs
        if lod < 2:
            cyl(d, (x, -0.31, 0.6), (x, -0.31, 0.7), 0.06, 0.06, S(lod, 10))  # volutes
    box(d, (-0.32, -0.28, 0.4), (0.32, 0.26, 0.45))
    box(d, (-0.3, 0.2, 0.5), (0.3, 0.26, 1.28))
    if lod < 2:
        lathe_at(d, 0, 0.23, [(0.05, 1.28), (0.09, 1.34), (0.03, 1.42)], S(lod, 8))
        for x in (-0.3, 0.3):
            lathe_at(d, x, 0.24, [(0.045, 1.32), (0.06, 1.36), (0.001, 1.42)], S(lod, 8))
    c = m.p("Cloth_Red")
    box(c, (-0.28, -0.26, 0.45), (0.28, 0.22, 0.52))
    box(c, (-0.26, 0.17, 0.6), (0.26, 0.2, 1.18))
    return m.out()


def p_shelf_apothecary(spec, lod):
    """Étagère d'apothicaire chargée de bocaux et de fioles (n° 102), 2 x 0,4 x 2,2 m."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-1.0, 0.0, 1.0):
        box(d, (x - 0.03, -0.2, 0), (x + 0.03, 0.2, 2.2))
    zs = (0.05, 0.5, 0.95, 1.4, 1.85)
    for z in zs:
        box(d, (-1.0, -0.2, z - 0.03), (1.0, 0.2, z))
    box(d, (-1.0, 0.18, 0), (1.0, 0.2, 2.2))
    rng = random.Random(spec["seed"])
    per = {0: 7, 1: 4, 2: 0}[lod]
    texs = ("Glass_Amber", "Glass_Green", "Glass_Clear", "Ceramic")
    for z in zs[:4]:
        for k in range(per * 2):
            x = -0.92 + 1.84 * (k + 0.5) / (per * 2) + rng.uniform(-0.03, 0.03)
            if abs(x) < 0.06:
                continue
            H = rng.uniform(0.14, 0.32)
            R = rng.uniform(0.04, 0.08)
            tex = texs[rng.randrange(4)]
            p = m.p(tex)
            i = len(p.v)
            if tex == "Ceramic":
                lathe(p, [(R * 0.8, 0), (R * 1.1, H * 0.5), (R * 0.9, H * 0.85), (R * 0.95, H)], S(lod, 8))
            else:
                lathe(p, [(R * 0.8, 0), (R, H * 0.1), (R, H * 0.6), (R * 0.4, H * 0.78), (R * 0.35, H)], S(lod, 8))
            for q in range(i, len(p.v)):
                p.v[q] = p.v[q] + Vector((x, rng.uniform(-0.05, 0.05), z))
    return m.out()


def p_chain_hook(spec, lod):
    """Chaîne pendante à crochet (n° 103) : potence murale à 3 m, chaîne, crochet, mou au sol."""
    m = M()
    i = m.p("Iron")
    box(m.p("Wood_Dark"), (-0.1, 0.0, 2.6), (0.1, 0.12, 3.2))
    cyl(i, (0, 0.06, 3.0), (0, -0.4, 3.0), 0.025, 0.025, 6)
    n = {0: 26, 1: 12, 2: 4}[lod]
    top, bot = Vector((0, -0.4, 2.98)), Vector((0, -0.4, 0.55))
    for k in range(n):
        t0, t1 = k / n, (k + 0.75) / n
        a = top.lerp(bot, t0)
        b = top.lerp(bot, t1)
        if lod == 2:
            cyl(i, top, bot, 0.02, 0.02, 4, False)
            break
        rot = 0.03 if k % 2 else 0.0
        cyl(i, a + Vector((rot, 0, 0)), b + Vector((rot, 0, 0)), 0.018, 0.018, 4, False)
    hk = [Vector((0, -0.4, 0.55)), Vector((0, -0.4, 0.35)), Vector((0.06, -0.4, 0.22)), Vector((0.14, -0.4, 0.28)),
          Vector((0.15, -0.4, 0.38))]
    API["tube"](i, hk, [0.022, 0.024, 0.022, 0.018, 0.012], S(lod, 6), 0.5)
    if lod < 2:  # mou de chaîne posé au sol
        for k in range(10):
            a = k * 0.9
            p0 = Vector((0.25 + 0.18 * math.cos(a), -0.2 + 0.18 * math.sin(a), 0.02 + 0.012 * k))
            p1 = Vector((0.25 + 0.18 * math.cos(a + 0.7), -0.2 + 0.18 * math.sin(a + 0.7), 0.02 + 0.012 * k))
            cyl(i, p0, p1, 0.018, 0.018, 4, False)
    return m.out()


def p_door_knocker(spec, lod):
    """Heurtoir à anneau sur platine ronde à mufle (n° 104), Ø 0,25 m, origine au bas."""
    m = M()
    b = m.p("Brass")
    cyl(b, (0, 0, 0.16), (0, -0.03, 0.16), 0.11, 0.1, S(lod, 16))
    if lod < 2:  # mufle stylisé : museau et deux bosses
        cyl(b, (0, -0.03, 0.16), (0, -0.07, 0.15), 0.045, 0.03, S(lod, 8))
        for x in (-0.045, 0.045):
            cyl(b, (x, -0.03, 0.2), (x, -0.05, 0.2), 0.02, 0.012, 6)
    ring = []
    n = {0: 14, 1: 10, 2: 6}[lod]
    for k in range(n + 1):
        a = -math.pi / 2 + 2 * math.pi * k / n
        ring.append(Vector((0.09 * math.cos(a), -0.08, 0.1 + 0.09 * math.sin(a))))
    API["tube"](b, ring, [0.012] * len(ring), S(lod, 6), 0.5)
    return m.out()


def p_table_stone(spec, lod):
    """Table de pierre massive (n° 105), 2 x 0,9 m, H 0,9 m (sans runes)."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-1.0, -0.45, 0.72), (1.0, 0.45, 0.9))
    for x in (-0.68, 0.68):
        box(s, (x - 0.22, -0.32, 0.0), (x + 0.22, 0.32, 0.72))
        if lod < 2:
            box(s, (x - 0.27, -0.37, 0.0), (x + 0.27, 0.37, 0.08))
    return m.out()


def p_basket(spec, lod):
    """Corbeille tressée à anse (n° 107), Ø 0,5 m."""
    m = M()
    s = m.p("Straw")
    lathe(s, [(0.16, 0.0), (0.22, 0.06), (0.25, 0.24), (0.26, 0.3), (0.24, 0.3), (0.23, 0.25), (0.2, 0.06), (0.14, 0.03)], S(lod, 14))
    cyl(s, (0, 0, 0.02), (0, 0, 0.02), 0.15, 0.15, S(lod, 14))
    if lod < 2:
        pts = [Vector((0.24 * math.cos(a), 0, 0.3 + 0.22 * math.sin(a))) for a in [k * math.pi / 8 for k in range(9)]]
        API["tube"](s, pts, [0.015] * 9, 5, 0.5)
    return m.out()


def p_cushion_pile(spec, lod):
    """Tas de coussins et de fourrures (n° 108), ~2 x 2 m."""
    m = M()
    rng = random.Random(spec["seed"])
    fur = m.p("Fur")
    i0 = len(fur.v)
    lathe(fur, [(0.95, 0.0), (1.0, 0.04), (0.9, 0.09), (0.001, 0.1)], S(lod, 12))
    for k in range(i0, len(fur.v)):
        v = fur.v[k]
        fur.v[k] = Vector((v.x * 1.0, v.y * 0.85, v.z))
    n = {0: 7, 1: 5, 2: 3}[lod]
    for k in range(n):
        tex = ("Cloth_Red", "Cloth_Ochre", "Cloth_White", "Cloth_Striped")[k % 4]
        p = m.p(tex)
        i = len(p.v)
        r = rng.uniform(0.28, 0.4)
        lathe(p, [(r * 0.85, 0), (r, 0.06), (r * 0.9, 0.13), (0.001, 0.15)], S(lod, 10))
        a = rng.uniform(0, 6.28)
        cx, cy = rng.uniform(-0.55, 0.55), rng.uniform(-0.45, 0.45)
        z = 0.09 + (0.12 if k >= 4 else 0.0)
        xf = Matrix.Translation((cx, cy, z)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Diagonal((1.25, 0.9, 1.0, 1.0)) @ \
            Matrix.Rotation(rng.uniform(-0.25, 0.25), 4, "X")
        for q in range(i, len(p.v)):
            p.v[q] = xf @ p.v[q]
    return m.out()


def p_table_cloth(spec, lod):
    """Grande table couverte d'une nappe à carreaux (n° 109, variante de Table_Large)."""
    parts = p_table_large(spec, lod)
    m = M()
    for p in parts:
        _merge(m, p, Matrix.Identity(4))
    c = m.p("Cloth_Checked")
    box(c, (-1.3, -0.62, 0.81), (1.3, 0.62, 0.825))
    for s in (-1, 1):
        box(c, (-1.3, s * 0.62 - 0.006, 0.55), (1.3, s * 0.62 + 0.006, 0.825))
    return m.out()


def p_stepladder(spec, lod):
    """Escabeau de bois en A (n° 110), H ~2 m."""
    m = M()
    d = m.p("Wood_Plank")
    H, base = 2.0, 0.55
    for s in (-1, 1):
        for x in (-0.25, 0.25):
            cyl(d, (x, s * base, 0), (x * 0.8, s * 0.06, H), 0.03, 0.025, 4, False)
    nr = {0: 7, 1: 4, 2: 2}[lod]
    for k in range(nr):
        t = (k + 1) / (nr + 1)
        y = base * (1 - t) + 0.06 * t
        x = 0.25 * (1 - t) + 0.2 * t
        box(d, (-x, -y - 0.05, H * t - 0.015), (x, -y + 0.05, H * t + 0.015))
    box(d, (-0.24, -0.1, H - 0.02), (0.24, 0.1, H + 0.03))
    return m.out()


def p_ground_cracked(spec, lod):
    """Plaque de sol craquelé (n° 80), 4 x 4 m, posée à plat (bord découpé en alpha)."""
    m = M()
    p = m.p("Ground_Cracked", True)
    n = {0: 6, 1: 3, 2: 1}[lod]
    i0 = len(p.v)
    for j in range(n + 1):
        for i in range(n + 1):
            x, y = -2 + 4 * i / n, -2 + 4 * j / n
            z = 0.03 + (0.025 * math.sin(x * 2.1 + y * 1.3) if 0 < i < n and 0 < j < n else 0.0)
            p.v.append(Vector((x, y, z)))
    for j in range(n):
        for i in range(n):
            a = i0 + j * (n + 1) + i
            p.f.append((a, a + 1, a + n + 2, a + n + 1))
            p.uv.append([(i / n, j / n), ((i + 1) / n, j / n), ((i + 1) / n, (j + 1) / n), (i / n, (j + 1) / n)])
            p.cn.append(None)
    p.smooth = True
    return m.out()


# =========================================================== tombes anciennes
# Demande du propriétaire (22/11/2026) : cimetières aux tombes ANCIENNES — tas de
# cailloux envahis de mousse, croix de bois plus ou moins bien faites, vieilles stèles.
def _stone(part, c, r, h, seed, lod):
    """Caillou bosselé (demi-ellipsoïde enfoncé) centré en c, rayon r, hauteur h."""
    i0 = len(part.v)
    n = S(lod, 7)
    lathe(part, [(r, -0.03), (r * 0.95, h * 0.45), (r * 0.6, h * 0.85), (0.001, h)], n)
    for k in range(i0, len(part.v)):
        v = part.v[k]
        part.v[k] = Vector((c.x + v.x * (1.0 + 0.25 * math.sin(seed + k)), c.y + v.y * (0.8 + 0.2 * math.cos(seed * 1.7 + k)),
                            max(-0.03, c.z + v.z * (0.85 + 0.3 * math.sin(seed * 0.7 + k * 1.3)))))


def p_grave_cairn(spec, lod):
    """Tombe ancienne : tas de cailloux allongé (~2 x 0,9 m), à demi enfoui et moussu."""
    m = M()
    rng = random.Random(spec["seed"])
    n = {0: 26, 1: 12, 2: 5}[lod]
    big = {0: 0, 1: 0, 2: 1}[lod]
    for k in range(n):
        tex = "Rock_Mossy" if rng.random() < 0.55 else "Rock_Grey"
        u, v = rng.uniform(-1, 1), rng.uniform(-1, 1)
        if u * u + v * v > 1.0:
            u, v = u * 0.7, v * 0.7
        x, y = u * 0.95, v * 0.42
        hump = 0.16 * (1 - (u * u + v * v)) + 0.02
        r = rng.uniform(0.1, 0.2) * (1.6 if big else 1.0)
        _stone(m.p(tex), Vector((x, y, hump * rng.uniform(0.3, 0.8))), r, rng.uniform(0.08, 0.16) + hump * 0.4, k + spec["seed"], lod)
    return m.out()


def p_cross_wood(spec, lod):
    """Croix de bois de qualité variable : _1 équarrie et assemblée (usée), _2 branches
    liées de corde, _3 vieille, penchée, bras cassé."""
    m = M()
    v = spec["id"][-1]
    rng = random.Random(spec["seed"])
    if v == "1":
        w = m.p("Wood_Weathered")
        box(w, (-0.05, -0.04, -0.25), (0.05, 0.04, 1.3))
        box(w, (-0.36, -0.035, 0.88), (0.36, 0.035, 0.98))
        if lod < 2:
            box(w, (-0.07, -0.05, -0.05), (0.07, 0.05, 0.05))
        return m.out()
    if v == "2":
        b = m.p("Bark_Dark")
        pts = [Vector((rng.uniform(-0.03, 0.03), rng.uniform(-0.02, 0.02), -0.25 + 1.35 * k / 4)) for k in range(5)]
        API["tube"](b, pts, [0.045, 0.042, 0.04, 0.036, 0.032], S(lod, 6), 0.5, True)
        arm = [Vector((-0.32, 0.0, 0.8)), Vector((0.0, 0.03, 0.83)), Vector((0.3, 0.0, 0.79))]
        API["tube"](b, arm, [0.03, 0.032, 0.026], S(lod, 6), 0.5, True)
        if lod < 2:
            r = m.p("Rope")
            for k in range(3):
                cyl(r, (-0.05, -0.045, 0.78 + 0.02 * k), (0.05, 0.045, 0.84 - 0.02 * k), 0.012, 0.012, 4, False)
                cyl(r, (0.05, -0.045, 0.78 + 0.02 * k), (-0.05, 0.045, 0.84 - 0.02 * k), 0.012, 0.012, 4, False)
        return m.out()
    w = m.p("Wood_Weathered")
    i0 = len(w.v)
    box(w, (-0.05, -0.04, -0.25), (0.05, 0.04, 0.95))
    box(w, (-0.3, -0.035, 0.62), (0.05, 0.035, 0.7))           # bras gauche seul
    if lod < 2:                                                    # moignon du bras cassé
        box(w, (0.05, -0.03, 0.63), (0.13, 0.03, 0.69))
    tilt = Matrix.Rotation(math.radians(14), 4, "Y") @ Matrix.Rotation(math.radians(6), 4, "X")
    for k in range(i0, len(w.v)):
        w.v[k] = tilt @ w.v[k]
    if lod < 2:                                                    # bras tombé dans l'herbe
        box(w, (0.1, 0.15, 0.0), (0.42, 0.21, 0.06))
    return m.out()


def p_grave_stone_old(spec, lod):
    """Vieille stèle de pierre usée, moussue et penchée, à demi enfoncée."""
    m = M()
    s = m.p("Rock_Mossy")
    i0 = len(s.v)
    box(s, (-0.28, -0.08, -0.3), (0.28, 0.08, 0.55))
    cyl(s, (0, -0.08, 0.55), (0, 0.08, 0.55), 0.28, 0.28, S(lod, 10))
    _jitter(s, i0, 0.012, spec["seed"] % 13)
    tilt = Matrix.Rotation(math.radians(-9), 4, "X") @ Matrix.Rotation(math.radians(5), 4, "Y")
    for k in range(i0, len(s.v)):
        v = tilt @ s.v[k]
        s.v[k] = Vector((v.x, v.y, max(v.z, -0.3)))
    if lod < 2:
        _stone(m.p("Rock_Grey"), Vector((0.05, 0.55, 0.0)), 0.5, 0.06, spec["seed"], lod)   # dalle enfoncée
    return m.out()


def p_turret_corner(spec, lod):
    """Tourelle d'angle ronde à flèche d'ardoise (n° 92) : Ø 3 m, corps 9 m (3 niveaux),
    flèche conique 5 m ; posée sur l'angle avant gauche des maisons hautes à ardoise."""
    m = M()
    n = S(lod, 18)
    # n° 241 (Magistrya, v1.0.143) : variante de pierre ocre (spec « stone » / « body »).
    stone, body = spec.get("stone", "Stone_Wall"), spec.get("body", "Plaster")
    cyl(m.p(stone), (0, 0, -0.2), (0, 0, 1.0), 1.55, 1.55, n, cap=False)
    cyl(m.p(body), (0, 0, 1.0), (0, 0, 9.0), 1.5, 1.5, n, cap=False)
    cyl(m.p("Wood_Dark"), (0, 0, 8.85), (0, 0, 9.1), 1.6, 1.6, n)
    lathe(m.p("Shingle_Slate"), [(1.75, 9.0), (1.45, 10.0), (0.8, 12.0), (0.25, 13.6), (0.02, 14.0)], n)
    if lod < 2:
        cyl(m.p("Iron"), (0, 0, 13.9), (0, 0, 14.4), 0.03, 0.02, 5)
        for k in range(3 if lod == 0 else 2):
            a = math.radians(-120 + 60 * k)
            z = 3.4 + 3.0 * k
            c = Vector((math.cos(a) * 1.49, math.sin(a) * 1.49, z))
            t = Vector((-math.sin(a), math.cos(a), 0))
            nrm = Vector((math.cos(a), math.sin(a), 0))
            box_pts = [c - t * 0.25 - Vector((0, 0, 0.45)), c + t * 0.25 - Vector((0, 0, 0.45)),
                       c + t * 0.25 + Vector((0, 0, 0.45)), c - t * 0.25 + Vector((0, 0, 0.45))]
            g = m.p("Wood_Dark")
            i = len(g.v)
            g.v += [q + nrm * 0.02 for q in box_pts]
            g.f.append((i, i + 1, i + 2, i + 3))
            g.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
            g.cn.append(None)
    return m.out()


# ================================================================ architecture T2
# n° 93-97 : pièces de kit en pierre (places, halles, palais, temples, cachots).
def _ray_rect(cx, cz, dx, dz, xl, xr, zt):
    """Point où le rayon (cx, cz) + t (dx, dz) sort du rectangle [xl, xr] x ]-inf, zt]."""
    ts = []
    if dx > 1e-9:
        ts.append((xr - cx) / dx)
    if dx < -1e-9:
        ts.append((xl - cx) / dx)
    if dz > 1e-9:
        ts.append((zt - cz) / dz)
    t = min(ts) if ts else 0.0
    return cx + dx * t, cz + dz * t


def _arch_band(part, x0, x1, z_spring, rise, depth, thick, lod, y0=None, rect=None):
    """Arc en plein cintre (ou surbaissé si rise < demi-portée) de x0 à x1, naissance à
    z_spring, épaisseur radiale `thick`, profondeur `depth` (Y centré). `rect` =
    (x_gauche, x_droite, z_haut) : l'extrados suit ce rectangle (écoinçons pleins)."""
    n = {0: 14, 1: 8, 2: 5}[lod]
    cx, r = (x0 + x1) / 2, (x1 - x0) / 2
    yA, yB = (-depth / 2, depth / 2) if y0 is None else y0
    for k in range(n):
        a0, a1 = math.pi * k / n, math.pi * (k + 1) / n
        pts = []
        for a in (a0, a1):
            ci, si = math.cos(a), math.sin(a)
            if rect:
                xo, zo = _ray_rect(cx, z_spring, ci, si * (rise / r), *rect)
                pts.append((cx + r * ci, z_spring + rise * si, xo, zo))
            else:
                pts.append((cx + r * ci, z_spring + rise * si, cx + (r + thick) * ci, z_spring + (rise + thick) * si))
        (xi0, zi0, xo0, zo0), (xi1, zi1, xo1, zo1) = pts
        quads = [
            [(xi0, yA, zi0), (xi1, yA, zi1), (xo1, yA, zo1), (xo0, yA, zo0)],
            [(xo0, yB, zo0), (xo1, yB, zo1), (xi1, yB, zi1), (xi0, yB, zi0)],
            [(xi1, yA, zi1), (xi0, yA, zi0), (xi0, yB, zi0), (xi1, yB, zi1)],
            [(xo0, yA, zo0), (xo1, yA, zo1), (xo1, yB, zo1), (xo0, yB, zo0)],
        ]
        for q in quads:
            i = len(part.v)
            part.v += [Vector(v) for v in q]
            part.f.append((i, i + 1, i + 2, i + 3))
            part.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
            part.cn.append(None)
    part.smooth = False


def p_column_stone(spec, lod):
    """Colonne de pierre (n° 93) : base moulurée, fût Ø 0,6 m, chapiteau ; H 5 m."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-0.42, -0.42, 0.0), (0.42, 0.42, 0.3))
    lathe(s, [(0.36, 0.3), (0.34, 0.42), (0.3, 0.5), (0.3, 4.4), (0.34, 4.5), (0.4, 4.62)], S(lod, 14))
    box(s, (-0.45, -0.45, 4.62), (0.45, 0.45, 5.0))
    return m.out()


def p_arch_stone(spec, lod):
    """Arc en plein cintre posé sur deux colonnes (n° 93) : entraxe 4 m, sommet à ~7,4 m ;
    piles comprises (origine au pied, au centre)."""
    m = M()
    s = m.p("Stone_Carved")
    for x in (-2.0, 2.0):
        box(s, (x - 0.42, -0.42, 0.0), (x + 0.42, 0.42, 0.3))
        lathe_at(s, x, 0, [(0.36, 0.3), (0.3, 0.5), (0.3, 4.4), (0.4, 4.62)], S(lod, 12))
        box(s, (x - 0.45, -0.45, 4.62), (x + 0.45, 0.45, 5.0))
    _arch_band(s, -1.7, 1.7, 5.0, 1.7, 0.8, 0.55, lod, rect=(-2.45, 2.45, 7.25))
    box(s, (-2.45, -0.42, 7.25), (2.45, 0.42, 7.45))
    return m.out()


def p_stairs_street(spec, lod):
    """Escalier de rue en pierre (n° 94) : 2 m de large, 10 marches de 0,18 x 0,30 m,
    murets latéraux ; départ en y = 0, montée vers +Y."""
    m = M()
    s = m.p("Stone_Wall")
    for k in range(10):
        box(s, (-1.0, k * 0.3, 0.0), (1.0, (k + 1) * 0.3 + 0.02, (k + 1) * 0.18))
    if lod < 2:
        for x in (-1.25, 1.0):
            for k in range(10):
                box(s, (x, k * 0.3, 0.0), (x + 0.25, (k + 1) * 0.3, (k + 1) * 0.18 + 0.75))
    return m.out()


def p_flying_buttress(spec, lod):
    """Arc-boutant (n° 94-96) : culée massive et demi-arc rampant de 6 m de portée."""
    m = M()
    s = m.p("Stone_Wall")
    box(s, (-0.6, -0.5, 0.0), (0.6, 0.5, 6.0))
    if lod < 2:   # pinacle
        lathe_at(s, 0, 0, [(0.5, 6.0), (0.001, 7.4)], 4)
    n = {0: 12, 1: 7, 2: 4}[lod]
    for k in range(n):
        t0, t1 = k / n, (k + 1) / n
        def at(t, off):
            x = 0.6 + 5.4 * t
            z = 5.6 + 2.0 * math.sin(t * math.pi / 2) + off
            return x, z
        (x0, z0), (x1, z1) = at(t0, 0), at(t1, 0)
        th = 0.6
        q = [[(x0, -0.35, z0), (x1, -0.35, z1), (x1, -0.35, z1 - th), (x0, -0.35, z0 - th)],
             [(x1, 0.35, z1), (x0, 0.35, z0), (x0, 0.35, z0 - th), (x1, 0.35, z1 - th)],
             [(x0, 0.35, z0), (x1, 0.35, z1), (x1, -0.35, z1), (x0, -0.35, z0)],
             [(x0, -0.35, z0 - th), (x1, -0.35, z1 - th), (x1, 0.35, z1 - th), (x0, 0.35, z0 - th)]]
        for qq in q:
            i = len(s.v)
            s.v += [Vector(v) for v in qq]
            s.f.append((i, i + 1, i + 2, i + 3))
            s.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
            s.cn.append(None)
    return m.out()


def p_portal_gothic(spec, lod):
    """Portail gothique en ogive à rosace (n° 95) : baie 4 x 9 m, ébrasements, vantaux."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-3.2, -0.6, 0.0), (-2.0, 0.6, 9.0))
    box(s, (2.0, -0.6, 0.0), (3.2, 0.6, 9.0))
    n = {0: 10, 1: 6, 2: 3}[lod]
    for side in (-1, 1):   # ogive : deux arcs de cercle centrés sur l'autre naissance
        for k in range(n):
            a0, a1 = math.radians(60) * k / n, math.radians(60) * (k + 1) / n
            R = 4.0
            cx = -2.0 * side
            pts = []
            for a in (a0, a1):
                xi = cx + side * R * math.cos(a)
                zi = 5.5 + R * math.sin(a)
                # extrados : rayon prolongé jusqu'au cadre (piédroits x = ±2, linteau z = 9)
                xo, zo = _ray_rect(cx, 5.5, side * math.cos(a), math.sin(a), -2.0, 2.0, 9.0)
                pts.append((xi, zi, xo, zo))
            (xi0, zi0, xo0, zo0), (xi1, zi1, xo1, zo1) = pts
            for y0, y1 in ((-0.6, 0.6),):
                for qq in ([(xi0, y0, zi0), (xi1, y0, zi1), (xo1, y0, zo1), (xo0, y0, zo0)],
                           [(xo0, y1, zo0), (xo1, y1, zo1), (xi1, y1, zi1), (xi0, y1, zi0)],
                           [(xi1, y0, zi1), (xi0, y0, zi0), (xi0, y1, zi0), (xi1, y1, zi1)]):
                    i = len(s.v)
                    s.v += [Vector(v) for v in qq]
                    s.f.append((i, i + 1, i + 2, i + 3))
                    s.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
                    s.cn.append(None)
    box(s, (-3.2, -0.6, 9.0), (3.2, 0.6, 9.6))
    if lod < 2:   # rosace au-dessus du linteau
        cyl(m.p("Glass_Amber"), (0, -0.62, 7.2), (0, -0.55, 7.2), 0.9, 0.9, S(lod, 16))
        cyl(s, (0, -0.68, 7.2), (0, -0.6, 7.2), 1.05, 1.05, S(lod, 16), cap=False)
        box(s, (-2.0, -0.4, 5.3), (2.0, 0.4, 5.6))   # linteau du tympan
    box(s, (-2.0, -0.1, 5.6), (2.0, 0.1, 9.0))       # tympan (masqué par les écoinçons hors de l'ogive)
    d = m.p("Wood_Dark")
    box(d, (-2.0, -0.12, 0.0), (-0.02, 0.0, 5.3))
    box(d, (0.02, -0.12, 0.0), (2.0, 0.0, 5.3))
    if lod == 0:
        for z in (1.0, 2.6, 4.2):
            box(m.p("Iron"), (-1.9, -0.14, z), (1.9, -0.12, z + 0.08))
    return m.out()


def p_pillar_gothic(spec, lod):
    """Pilier gothique en faisceau (n° 96) : noyau et colonnettes, chapiteau, départ de
    quatre nervures d'ogive ; H ~12 m."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-0.7, -0.7, 0.0), (0.7, 0.7, 0.5))
    cyl(s, (0, 0, 0.5), (0, 0, 9.0), 0.5, 0.5, S(lod, 12))
    if lod < 2:
        for k in range(8):
            a = k * math.pi / 4
            cyl(s, (math.cos(a) * 0.5, math.sin(a) * 0.5, 0.5), (math.cos(a) * 0.5, math.sin(a) * 0.5, 9.0), 0.13, 0.13, S(lod, 6), False)
    box(s, (-0.75, -0.75, 9.0), (0.75, 0.75, 9.4))
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        pts = [Vector((math.cos(a) * 0.6 * t * 4, math.sin(a) * 0.6 * t * 4, 9.4 + 2.6 * math.sin(t * math.pi / 2))) for t in [j / 6 for j in range(7)]]
        API["tube"](s, pts, [0.2] * 7, S(lod, 6), 0.5, True)
    return m.out()


def p_dungeon_vault(spec, lod):
    """Travée de cachot (n° 97) : voûte en berceau plein cintre, 4 m de large, 4 m de long,
    H 4 m, murs bas de pierre."""
    m = M()
    s = m.p("Stone_Wall")
    for x in (-2.4, 2.0):
        box(s, (x, -2.0, 0.0), (x + 0.4, 2.0, 2.0))
    _arch_band(s, -2.0, 2.0, 2.0, 2.0, 4.0, 0.4, lod)
    box(m.p("Stone_Carved"), (-2.0, -2.0, -0.05), (2.0, 2.0, 0.0))
    if lod < 2:   # anneau scellé
        lathe_at(m.p("Iron"), -1.98, 0.6, [(0.04, 1.4), (0.04, 1.42)], 6)
        ring = [Vector((-1.95, 0.6 + 0.08 * math.cos(a), 1.32 + 0.08 * math.sin(a))) for a in [k * math.pi / 5 for k in range(11)]]
        API["tube"](m.p("Iron"), ring, [0.012] * 11, 5, 0.5)
    return m.out()


def p_dungeon_pillar(spec, lod):
    """Pilier massif de cachot (n° 97), 1 x 1 m, H 4 m, chanfreins."""
    m = M()
    s = m.p("Stone_Wall")
    box(s, (-0.55, -0.55, 0.0), (0.55, 0.55, 0.3))
    box(s, (-0.5, -0.5, 0.3), (0.5, 0.5, 3.6))
    box(s, (-0.6, -0.6, 3.6), (0.6, 0.6, 4.0))
    return m.out()


def p_dungeon_grate(spec, lod):
    """Grille de cachot en treillis (n° 97) : porte de fer 1,2 x 2,2 m à croisillons rivetés."""
    m = M()
    i = m.p("Iron")
    box(i, (-0.6, -0.03, 0.0), (0.6, 0.03, 0.06))
    box(i, (-0.6, -0.03, 2.14), (0.6, 0.03, 2.2))
    for x in (-0.6, 0.57):
        box(i, (x, -0.03, 0.0), (x + 0.03, 0.03, 2.2))
    nv = {0: 7, 1: 4, 2: 2}[lod]
    for k in range(nv):
        x = -0.45 + 0.9 * k / (nv - 1)
        box(i, (x - 0.012, -0.012, 0.0), (x + 0.012, 0.012, 2.2))
    nh = {0: 9, 1: 5, 2: 3}[lod]
    for k in range(nh):
        z = 0.2 + 1.8 * k / (nh - 1)
        box(i, (-0.6, -0.018, z - 0.012), (0.6, 0.018, z + 0.012))
    return m.out()


def p_dungeon_window(spec, lod):
    """Soupirail à barreaux (n° 97) : encadrement de pierre 0,8 x 0,5 m, quatre barreaux."""
    m = M()
    s = m.p("Stone_Wall")
    box(s, (-0.5, -0.15, 0.0), (0.5, 0.15, 0.12))
    box(s, (-0.5, -0.15, 0.62), (0.5, 0.15, 0.74))
    for x in (-0.5, 0.38):
        box(s, (x, -0.15, 0.12), (x + 0.12, 0.15, 0.62))
    for k in range(4 if lod < 2 else 2):
        x = -0.27 + 0.54 * k / (3 if lod < 2 else 1)
        cyl(m.p("Iron"), (x, 0, 0.12), (x, 0, 0.62), 0.015, 0.015, S(lod, 6), False)
    return m.out()


# ================================================================ ponts T2
# n° 81-83 : modules de pont posés par tools/world_gen (BuildBridges). Repère de pièce :
# X le long du pont (2 m), Z blender = haut, origine au DESSUS du tablier (dalles) ou
# au pied (garde-corps, arches). Collisions : game/data/collision/building_pieces.json.
def p_bridge_stone_deck(spec, lod):
    """Dalle de tablier de pont de pierre, 2 x 2 m, dessus à z = 0,01 (marchable)."""
    m = M()
    box(m.p("Stone_Wall"), (-1.0, -1.0, -0.35), (1.0, 1.0, 0.01))
    return m.out()


def p_bridge_stone_parapet(spec, lod):
    """Garde-corps de pierre de pont, 2 m, H 0,95 m, chaperon débordant."""
    m = M()
    s = m.p("Stone_Wall")
    box(s, (-1.0, -0.17, 0.0), (1.0, 0.17, 0.82))
    box(m.p("Stone_Carved"), (-1.0, -0.22, 0.82), (1.0, 0.22, 0.95))
    return m.out()


def p_bridge_stone_arch(spec, lod):
    """Parement d'arche de pont (n° 81) : panneau 2 x 3 m percé d'un plein cintre
    (ouverture 1,6 m), claveaux et bandeau ; même encombrement que Wall_Arch."""
    m = M()
    s = m.p("Stone_Wall")
    box(s, (-1.0, 0.0, 0.0), (-0.8, 0.3, 2.2))
    box(s, (0.8, 0.0, 0.0), (1.0, 0.3, 2.2))
    _arch_band(s, -0.8, 0.8, 2.2, 0.8, 0.3, 0.2, lod, y0=(0.0, 0.3), rect=(-1.0, 1.0, 3.0))
    if lod < 2:
        box(m.p("Stone_Carved"), (-1.0, -0.04, 2.85), (1.0, 0.34, 3.0))
    return m.out()


def p_boardwalk_deck(spec, lod):
    """Passerelle de planches sur pilotis (n° 83), module 2 x 2 m : dessus à z = 0,01,
    deux longerons, quatre pieux descendant à 1,6 m sous le tablier."""
    m = M()
    w = m.p("Wood_Weathered")
    n = {0: 8, 1: 4, 2: 1}[lod]
    for k in range(n):
        x0 = -1.0 + 2.0 * k / n + 0.01
        x1 = -1.0 + 2.0 * (k + 1) / n - 0.01
        box(w, (x0, -1.0, -0.05), (x1, 1.0, 0.01))
    d = m.p("Wood_Dark")
    for y in (-0.8, 0.8):
        box(d, (-1.0, y - 0.07, -0.25), (1.0, y + 0.07, -0.05))
        if lod < 2:
            for x in (-0.85, 0.85):
                cyl(d, (x, y, -1.6), (x, y, -0.05), 0.09, 0.08, S(lod, 6))
    return m.out()


def p_bridge_rope_deck(spec, lod):
    """Pont suspendu de cordes et planches (n° 82), module 2 m x 1,5 m : planches liées,
    poteaux aux extrémités, mains courantes de corde à 1,1 m."""
    m = M()
    w = m.p("Wood_Weathered")
    n = {0: 10, 1: 5, 2: 2}[lod]
    for k in range(n):
        x0 = -1.0 + 2.0 * k / n + 0.025
        x1 = -1.0 + 2.0 * (k + 1) / n - 0.025
        box(w, (x0, -0.75, -0.04), (x1, 0.75, 0.01))
    r = m.p("Rope")
    for y in (-0.8, 0.8):
        cyl(m.p("Wood_Dark"), (-1.0, y, -0.1), (-1.0, y, 1.2), 0.05, 0.045, S(lod, 6))
        for z0 in ((1.1, 0.0) if lod < 2 else (1.1,)):
            pts = [Vector((-1.0 + 2.0 * t, y, z0 + (0.0 if z0 == 0.0 else -0.12 * math.sin(math.pi * t)))) for t in [j / 6 for j in range(7)]]
            API["tube"](r, pts, [0.02] * 7, S(lod, 5), 0.5)
        if lod == 0:
            for k in range(4):
                x = -0.75 + 0.5 * k
                cyl(r, (x, y, 0.0), (x, y, 1.1 - 0.12 * math.sin(math.pi * (x + 1) / 2)), 0.01, 0.01, 4, False)
    return m.out()


# ====================================================================== T3
# Atelier décors, tome 3 (n° 112-142, sauf 111 automne, 118 = Cross_Wood, 140 fait au T1,
# 141 renvoyé aux PNJ).
def _quad(part, a, b, c, d, uv=((0, 0), (1, 0), (1, 1), (0, 1))):
    i = len(part.v)
    part.v += [Vector(a), Vector(b), Vector(c), Vector(d)]
    part.f.append((i, i + 1, i + 2, i + 3))
    part.uv.append(list(uv))
    part.cn.append(None)


def p_mushroom_bracket(spec, lod):
    """Polypores en étagère sur un tronc (n° 112) : demi-disques étagés, dos plat en y = 0
    (posé contre l'écorce), ~0,5 x 0,5 m."""
    m = M()
    rng = random.Random(spec["seed"])
    n = {0: 5, 1: 3, 2: 2}[lod]
    for k in range(n):
        p = m.p("Fur" if k % 2 else "Leather")
        R = rng.uniform(0.12, 0.25)
        z = 0.06 + k * 0.1 + rng.uniform(-0.02, 0.02)
        x = rng.uniform(-0.12, 0.12)
        i0 = len(p.v)
        sides = S(lod, 10)
        ring_top, ring_bot = [], []
        for s in range(sides + 1):
            a = math.pi * s / sides
            ring_top.append(Vector((x + R * math.cos(a), -R * 0.8 * math.sin(a), z + 0.03)))
            ring_bot.append(Vector((x + R * math.cos(a) * 0.95, -R * 0.75 * math.sin(a), z - 0.015)))
        ctr_t, ctr_b = Vector((x, 0, z + 0.05)), Vector((x, 0, z - 0.02))
        for s in range(sides):
            _quad(p, ring_bot[s], ring_bot[s + 1], ring_top[s + 1], ring_top[s])
            j = len(p.v)
            p.v += [ctr_t, ring_top[s], ring_top[s + 1]]
            p.f.append((j, j + 1, j + 2)); p.uv.append([(0.5, 0.5), (0, 1), (1, 1)]); p.cn.append(None)
            j = len(p.v)
            p.v += [ctr_b, ring_bot[s + 1], ring_bot[s]]
            p.f.append((j, j + 1, j + 2)); p.uv.append([(0.5, 0.5), (1, 1), (0, 1)]); p.cn.append(None)
    return m.out()


def p_duckweed(spec, lod):
    """Lentilles d'eau (n° 113) : nappe flottante 4 x 4 m, carte unique en alpha (MASK)."""
    m = M()
    p = m.p("Plant_Duckweed", True)
    _quad(p, (-2, -2, 0.0), (2, -2, 0.0), (2, 2, 0.0), (-2, 2, 0.0))
    return m.out()


def p_vine(spec, lod):
    """Lierre pendant (n° 114, remplace Prop_Vine*) : cartes de feuillage verticales qui
    remplissent la boîte de l'original (fit_bbox), accroche en haut."""
    m = M()
    p = m.p("Leaves_Ivy", True)
    b = spec["bbox_ref"]
    x0, x1, z0, z1 = b[0], b[1], b[2], b[3]
    y0, y1 = -b[5], -b[4]
    rng = random.Random(spec["seed"])
    n = {0: 9, 1: 5, 2: 2}[lod]
    for k in range(n):
        w = (x1 - x0) * rng.uniform(0.35, 0.6)
        cx = rng.uniform(x0 + w / 2, x1 - w / 2) if x1 - x0 > w else (x0 + x1) / 2
        y = rng.uniform(y0, y1)
        top = z1 - rng.uniform(0, 0.15) * (z1 - z0)
        bot = z0 + rng.uniform(0, 0.25) * (z1 - z0)
        _quad(p, (cx - w / 2, y, bot), (cx + w / 2, y, bot), (cx + w / 2, y, top), (cx - w / 2, y, top))
    if (y1 - y0) > 0.6:   # retombée horizontale (lierre qui déborde d'un mur)
        for k in range({0: 4, 1: 2, 2: 1}[lod]):
            w = (x1 - x0) * rng.uniform(0.4, 0.7)
            cx = rng.uniform(x0 + w / 2, x1 - w / 2)
            z = z1 - rng.uniform(0.0, 0.2)
            _quad(p, (cx - w / 2, y0, z), (cx + w / 2, y0, z), (cx + w / 2, y1, z), (cx - w / 2, y1, z))
    return m.out()


def p_daisies(spec, lod):
    """Marguerites (n° 115, remplace Flower_3_*) : cartes croisées, H ~0,45 m."""
    m = M()
    p = m.p("Plant_Daisy", True)
    group = spec["id"].endswith("Group")
    n = ({0: 6, 1: 4, 2: 2} if group else {0: 3, 1: 2, 2: 2})[lod]
    W = 0.7 if group else 0.32
    rng = random.Random(spec["seed"])
    for k in range(n):
        a = math.pi * k / n + rng.uniform(-0.2, 0.2)
        c = Vector((rng.uniform(-0.12, 0.12), rng.uniform(-0.12, 0.12), 0)) if group else Vector((0, 0, 0))
        dx = Vector((math.cos(a), math.sin(a), 0)) * W / 2
        h = rng.uniform(0.4, 0.48)
        _quad(p, c - dx, c + dx, c + dx + Vector((0, 0, h)), c - dx + Vector((0, 0, h)))
    return m.out()


def p_haystack(spec, lod):
    """Meule de foin conique sur perche (n° 116), Ø 3 m, H 3 m."""
    m = M()
    lathe(m.p("Straw"), [(1.45, 0.0), (1.5, 0.35), (1.35, 1.2), (0.95, 2.0), (0.45, 2.6), (0.08, 2.9), (0.001, 2.95)], S(lod, 14))
    if lod < 2:
        cyl(m.p("Wood_Dark"), (0, 0, 2.6), (0.03, 0.02, 3.3), 0.035, 0.03, 5)
        cyl(m.p("Rope"), (0, 0, 1.7), (0, 0, 1.75), 1.12, 1.12, S(lod, 14), cap=False)
    return m.out()


def p_rock_path_irregular(spec, lod):
    """Pavage irrégulier 2 x 2 m (n° 119, variante de RockPath_Square_Wide) : dalles de
    0,4-0,8 m bombées, dessus à ~0,16 m, sur une assise de terre.
    Playtest du 18/12/2026 : l'assise (visible dans les joints) passe de l'ocre clair, qui
    ressortait comme du sable jaune, à une terre tassée sombre (Soil_Joint)."""
    m = M()
    rng = random.Random(spec["seed"])
    s = m.p("Stone_Wall")
    box(m.p("Soil_Joint"), (-1.0, -1.0, -0.01), (1.0, 1.0, 0.06))
    y = -1.0
    while y < 0.99:
        h = rng.uniform(0.4, 0.75)
        y1 = min(1.0, y + h)
        x = -1.0 + rng.uniform(-0.2, 0.0)
        while x < 0.99:
            w = rng.uniform(0.4, 0.8)
            x1 = min(1.0, x + w)
            g = 0.03
            if lod < 2 or w > 0.55:
                box(s, (max(-1.0, x) + g, y + g, 0.06), (x1 - g, y1 - g, rng.uniform(0.13, 0.166)))
            x = x1
        y = y1
    return m.out()


def p_tub_wood(spec, lod):
    """Baquet de bain en douves cerclées (n° 120), Ø 1,4 m, H 0,7 m, eau."""
    m = M()
    lathe(m.p("Wood_Plank"), [(0.6, 0.0), (0.7, 0.68), (0.66, 0.7), (0.57, 0.08)], S(lod, 18))
    cyl(m.p("Wood_Plank"), (0, 0, 0.06), (0, 0, 0.06), 0.58, 0.58, S(lod, 18))
    cyl(m.p("Water_Still"), (0, 0, 0.55), (0, 0, 0.55), 0.665, 0.665, S(lod, 18))
    if lod < 2:
        for z in (0.12, 0.55):
            r = 0.6 + 0.1 * z / 0.68 + 0.008
            cyl(m.p("Iron"), (0, 0, z - 0.025), (0, 0, z + 0.025), r, r, S(lod, 18), cap=False)
    return m.out()


def p_brazier_column(spec, lod):
    """Brasero-vasque sur fût de pierre (n° 121), H 2 m, vasque Ø 0,6 m, braises."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-0.3, -0.3, 0.0), (0.3, 0.3, 0.2))
    lathe(s, [(0.18, 0.2), (0.15, 0.35), (0.15, 1.6), (0.2, 1.7)], S(lod, 12))
    lathe(m.p("Iron"), [(0.1, 1.7), (0.3, 1.85), (0.32, 2.0), (0.29, 2.0), (0.27, 1.9)], S(lod, 14))
    lathe(m.p("Rock_Red"), [(0.27, 1.92), (0.15, 1.98), (0.001, 2.0)], S(lod, 10))
    return m.out()


def p_drawbridge(spec, lod):
    """Pont-levis de planches abaissé (n° 122), 4 x 6 m, poutres, chaînes vers la porte ;
    dessus à z = 0,01 (marchable), long de Y (vers -Y = sortie)."""
    m = M()
    w = m.p("Wood_Dark")
    n = {0: 10, 1: 5, 2: 1}[lod]
    for k in range(n):
        x0 = -2.0 + 4.0 * k / n + 0.01
        x1 = -2.0 + 4.0 * (k + 1) / n - 0.01
        box(w, (x0, -6.0, -0.1), (x1, 0.0, 0.01))
    for x in (-1.7, 0.0, 1.7):
        box(m.p("Wood_Plank"), (x - 0.1, -6.0, -0.3), (x + 0.1, 0.0, -0.1))
    if lod < 2:
        for x in (-1.9, 1.9):
            cyl(m.p("Iron"), (x, -5.6, 0.02), (x, 0.2, 4.2), 0.03, 0.03, 5, False)
        for y in (-5.5, -3.0, -0.5):
            box(m.p("Iron"), (-2.0, y - 0.05, 0.01), (2.0, y + 0.05, 0.025))
    return m.out()


def p_chimney(spec, lod):
    """Souche de cheminée de pierre (n° 123, remplace Prop_Chimney*) : fût maçonné,
    bandeau, couronnement débordant, mitron."""
    m = M()
    b = spec["bbox_ref"]
    H = b[3]
    s = m.p("Stone_Wall")
    box(s, (-0.42, -0.42, 0.0), (0.42, 0.42, H - 0.35))
    box(m.p("Stone_Carved"), (-0.5, -0.5, H - 0.35), (0.5, 0.5, H - 0.2))
    if lod < 2:
        box(s, (-0.36, -0.36, H - 0.2), (0.36, 0.36, H - 0.05))
        cyl(m.p("Ceramic"), (0, 0, H - 0.05), (0, 0, H), 0.12, 0.1, S(lod, 8), cap=False)
    return m.out()


def p_tower_square_village(spec, lod):
    """Tour carrée de village (n° 124), 5 x 5 m, H 14 m : pierre, fenêtres étroites,
    toit pyramidal de bardeaux."""
    m = M()
    s = m.p("Stone_Wall")
    box(s, (-2.5, -2.5, 0.0), (2.5, 2.5, 10.5))
    box(m.p("Stone_Carved"), (-2.7, -2.7, 10.5), (2.7, 2.7, 10.8))
    r = m.p("Shingle")
    apex = Vector((0, 0, 14.0))
    cs = [Vector((-2.9, -2.9, 10.8)), Vector((2.9, -2.9, 10.8)), Vector((2.9, 2.9, 10.8)), Vector((-2.9, 2.9, 10.8))]
    for k in range(4):
        a, b = cs[k], cs[(k + 1) % 4]
        j = len(r.v)
        r.v += [a, b, apex]
        r.f.append((j, j + 1, j + 2)); r.uv.append([(0, 0), (3, 0), (1.5, 2)]); r.cn.append(None)
    d = m.p("Wood_Dark")
    box(d, (-0.55, -2.53, 0.0), (0.55, -2.5, 2.3))
    if lod < 2:
        for z in (4.0, 7.5):
            for (ax, ay) in ((0, -1), (1, 0), (0, 1), (-1, 0)):
                c = Vector((ax * 2.52, ay * 2.52, z))
                t = Vector((-ay, ax, 0)) * 0.18
                _quad(d, c - t, c + t, c + t + Vector((0, 0, 0.9)), c - t + Vector((0, 0, 0.9)))
        cyl(m.p("Iron"), (0, 0, 13.9), (0, 0, 14.6), 0.03, 0.02, 5)
    return m.out()


def p_bridge_hump(spec, lod):
    """Pont de pierre en dos d'âne à une arche (n° 125) : portée 8 m (X), tablier 3,5 m,
    flèche du tablier 1 m, parapets ; origine au niveau des culées (dessus z = 0,01)."""
    m = M()
    s = m.p("Stone_Wall")
    n = {0: 12, 1: 8, 2: 4}[lod]
    def top(x):
        return 0.01 + 1.0 * math.cos(math.pi * x / 9.0)
    for k in range(n):
        xa, xb = -4.5 + 9.0 * k / n, -4.5 + 9.0 * (k + 1) / n
        ta, tb = top(xa), top(xb)
        _quad(m.p("Stone_Carved"), (xa, -1.75, ta), (xb, -1.75, tb), (xb, 1.75, tb), (xa, 1.75, ta))
        for y in (-1.75, 1.75):   # parapets
            ys = (y, y + (0.3 if y < 0 else -0.3))
            _quad(s, (xa, ys[0], ta), (xb, ys[0], tb), (xb, ys[0], tb + 0.8), (xa, ys[0], ta + 0.8))
            _quad(s, (xb, ys[1], tb), (xa, ys[1], ta), (xa, ys[1], ta + 0.8), (xb, ys[1], tb + 0.8))
            _quad(s, (xa, ys[0], ta + 0.8), (xb, ys[0], tb + 0.8), (xb, ys[1], tb + 0.8), (xa, ys[1], ta + 0.8))
    # tympans percés d'une arche en plein cintre (ouverture 6 m, sous le tablier)
    for y0, y1 in ((-1.75, -1.75), (1.75, 1.75)):
        _arch_band(s, -3.0, 3.0, -2.0, 2.4, 0.0, 0.3, lod, y0=(y0 - 0.001, y1 + 0.001), rect=(-4.5, 4.5, 0.6))
    _arch_band(s, -3.0, 3.0, -2.0, 2.4, 3.5, 0.3, lod)
    box(s, (-4.5, -1.75, -2.0), (-3.0, 1.75, 0.0))
    box(s, (3.0, -1.75, -2.0), (4.5, 1.75, 0.0))
    return m.out()


def p_door_barn(spec, lod):
    """Porte de grange à deux vantaux, écharpes en Z (n° 126), 3 x 3,5 m, franchissable."""
    m = M()
    w = m.p("Wood_Weathered")
    d = m.p("Wood_Dark")
    for s in (-1, 1):
        x0, x1 = (-1.5, -0.01) if s < 0 else (0.01, 1.5)
        n = {0: 6, 1: 3, 2: 1}[lod]
        for k in range(n):
            a = x0 + (x1 - x0) * k / n + 0.006
            b = x0 + (x1 - x0) * (k + 1) / n - 0.006
            box(w, (a, -0.06, 0.0), (b, 0.0, 3.5))
        for z in (0.4, 3.0):
            box(d, (x0, -0.1, z - 0.08), (x1, -0.06, z + 0.08))
        if lod < 2:
            cyl(d, (x0 + 0.1, -0.08, 0.5), (x1 - 0.1, -0.08, 2.9), 0.06, 0.06, 4, False)
    if lod == 0:
        for s in (-1, 1):
            for z in (0.6, 2.8):
                box(m.p("Iron"), (s * 1.45 - 0.25, -0.11, z - 0.03), (s * 1.45 + 0.25, -0.1, z + 0.03))
    return m.out()


def p_facade_dwarf_balcony(spec, lod):
    """Balcon nain à balustres (n° 127) : dalle sur corbeaux, balustrade, 3 m x 1,2 m ;
    à poser contre une façade (dos en y = 0), sol du balcon à z = 2,4."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-1.5, -1.2, 2.25), (1.5, 0.0, 2.4))
    for x in (-1.2, 0.0, 1.2):
        box(m.p("Stone_Wall"), (x - 0.15, -0.6, 1.7), (x + 0.15, 0.0, 2.25))
    box(s, (-1.5, -1.2, 3.25), (1.5, -1.05, 3.35))
    box(s, (-1.5, -1.2, 2.4), (-1.35, 0.0, 3.35))
    box(s, (1.35, -1.2, 2.4), (1.5, 0.0, 3.35))
    nb = {0: 11, 1: 6, 2: 3}[lod]
    for k in range(nb):
        x = -1.3 + 2.6 * k / (nb - 1)
        lathe_at(s, x, -1.12, [(0.04, 2.4), (0.07, 2.6), (0.04, 2.85), (0.06, 3.1), (0.04, 3.25)], S(lod, 6))
    return m.out()


def p_facade_dwarf_window(spec, lod):
    """Fenêtre naine à petits carreaux sous linteau de pierre (n° 127), 1,2 x 1,4 m ;
    dos en y = 0, appui à z = 0 (à poser sur un mur)."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-0.75, -0.12, 0.0), (0.75, 0.0, 0.12))
    box(s, (-0.8, -0.14, 1.4), (0.8, 0.0, 1.62))
    for x in (-0.75, 0.6):
        box(s, (x, -0.12, 0.12), (x + 0.15, 0.0, 1.4))
    box(m.p("Glass_Amber"), (-0.6, -0.05, 0.12), (0.6, -0.04, 1.4))
    if lod < 2:
        d = m.p("Wood_Dark")
        for k in (1, 2, 3):
            x = -0.6 + 1.2 * k / 4
            box(d, (x - 0.02, -0.07, 0.12), (x + 0.02, -0.05, 1.4))
        for k in (1, 2, 3, 4):
            z = 0.12 + 1.28 * k / 5
            box(d, (-0.6, -0.07, z - 0.02), (0.6, -0.05, z + 0.02))
    return m.out()


def p_vault_dwarf(spec, lod):
    """Travée de halle naine (n° 128) : quatre piliers trapus, arcs surbaissés, sol en
    damier ; travée 5 x 5 m, H 4,6 m."""
    m = M()
    s = m.p("Stone_Wall")
    for x in (-2.5, 2.5):
        for y in (-2.5, 2.5):
            box(s, (x - 0.4, y - 0.4, 0.0), (x + 0.4, y + 0.4, 3.2))
            box(m.p("Stone_Carved"), (x - 0.5, y - 0.5, 3.2), (x + 0.5, y + 0.5, 3.45))
    for y in (-2.5, 2.5):
        _arch_band(s, -2.1, 2.1, 3.45, 0.9, 0.6, 0.35, lod, y0=(y - 0.3, y + 0.3))
    for x in (-2.5, 2.5):
        i0 = len(s.v)
        _arch_band(s, -2.1, 2.1, 3.45, 0.9, 0.6, 0.35, lod, y0=(-0.3, 0.3))
        rz = Matrix.Translation((x, 0, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Z")
        for k in range(i0, len(s.v)):
            s.v[k] = rz @ s.v[k]
    f = m.p("Floor_Checker")
    _quad(f, (-2.9, -2.9, 0.01), (2.9, -2.9, 0.01), (2.9, 2.9, 0.01), (-2.9, 2.9, 0.01), ((0, 0), (2.9, 0), (2.9, 2.9), (0, 2.9)))
    return m.out()


def p_crucible_hanging(spec, lod):
    """Creuset suspendu à une potence de coulée (n° 129) : chevalet de bois, chaîne,
    creuset de fer Ø 1,2 m incliné ; H ~4,5 m."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-1.6, 1.6):
        cyl(d, (x, -0.9, 0.0), (x, 0.0, 4.3), 0.12, 0.1, S(lod, 6))
        cyl(d, (x, 0.9, 0.0), (x, 0.0, 4.3), 0.12, 0.1, S(lod, 6))
    box(d, (-1.8, -0.15, 4.2), (1.8, 0.15, 4.5))
    i = m.p("Iron")
    cyl(i, (0, 0, 4.2), (0, 0, 2.3), 0.03, 0.03, 4, False)
    tilt = Matrix.Translation((0, 0, 1.2)) @ Matrix.Rotation(math.radians(12), 4, "X")
    j0 = len(i.v)
    lathe(i, [(0.2, -0.55), (0.5, -0.45), (0.6, -0.1), (0.6, 0.25), (0.55, 0.28)], S(lod, 14))
    for k in range(j0, len(i.v)):
        i.v[k] = tilt @ i.v[k]
    lathe_at(m.p("Rock_Red"), 0, 0, [(0.5, 1.4), (0.001, 1.42)], S(lod, 10))
    for s in (-1, 1):
        cyl(i, (s * 0.6, 0, 1.45), (0, 0, 2.3), 0.02, 0.02, 4, False)
    return m.out()


def p_armor_stand(spec, lod):
    """Présentoir d'armure (n° 130) : croix de bois sur pied, cuirasse, heaume, H 1,9 m."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.3, -0.3, 0.0), (0.3, 0.3, 0.08))
    box(d, (-0.04, -0.04, 0.08), (0.04, 0.04, 1.6))
    box(d, (-0.32, -0.04, 1.42), (0.32, 0.04, 1.5))
    lathe(m.p("Iron"), [(0.16, 0.95), (0.22, 1.05), (0.26, 1.3), (0.24, 1.48), (0.12, 1.55)], S(lod, 12))
    lathe(m.p("Iron"), [(0.12, 1.58), (0.13, 1.7), (0.12, 1.82), (0.06, 1.9), (0.001, 1.91)], S(lod, 10))
    if lod < 2:
        for s in (-1, 1):   # épaulières
            cyl(m.p("Iron"), (s * 0.2, 0, 1.45), (s * 0.36, 0, 1.4), 0.1, 0.08, S(lod, 8))
        lathe(m.p("Leather"), [(0.24, 0.82), (0.26, 0.95)], S(lod, 12))
    return m.out()


def p_dummy(spec, lod):
    """Mannequin d'entraînement (n° 130, remplace Dummy) : poteau, bras, torse de toile
    rembourrée, tête de sac."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.3, -0.3, 0.0), (0.3, 0.3, 0.06))
    cyl(d, (0, 0, 0.0), (0, 0, 1.55), 0.06, 0.05, S(lod, 6))
    cyl(d, (-0.4, 0, 1.3), (0.4, 0, 1.3), 0.04, 0.04, S(lod, 6))
    lathe(m.p("Canvas"), [(0.12, 0.85), (0.24, 0.95), (0.27, 1.2), (0.24, 1.42), (0.12, 1.5)], S(lod, 10))
    lathe(m.p("Canvas"), [(0.08, 1.52), (0.13, 1.62), (0.12, 1.78), (0.04, 1.86)], S(lod, 8))
    if lod < 2:
        cyl(m.p("Rope"), (0, 0, 1.0), (0, 0, 1.05), 0.255, 0.255, S(lod, 10), cap=False)
    return m.out()


def p_desk_counter(spec, lod):
    """Bureau-comptoir à parchemins (n° 131), 2,5 x 0,8 m, H 1 m, casiers."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-1.25, -0.4, 0.9), (1.25, 0.4, 1.0))
    box(d, (-1.25, 0.32, 0.0), (1.25, 0.4, 0.9))
    for x in (-1.25, 1.17):
        box(d, (x, -0.4, 0.0), (x + 0.08, 0.4, 0.9))
    if lod < 2:
        box(m.p("Wood_Plank"), (-1.17, -0.38, 0.05), (1.17, 0.32, 0.1))
        for k in range(5):
            x = -1.0 + 0.5 * k
            box(m.p("Paper"), (x - 0.15, -0.2, 1.0), (x + 0.15, 0.1, 1.005))
        cyl(m.p("Paper"), (0.6, -0.1, 1.04), (0.95, -0.1, 1.04), 0.035, 0.035, S(lod, 8))
    return m.out()


def p_frame_scaffold(spec, lod):
    """Bâti d'échafaudage à échelle (n° 132), 2 x 1,2 m, H 4 m : montants, plateaux, échelle."""
    m = M()
    d = m.p("Wood_Weathered")
    for x in (-1.0, 1.0):
        for y in (-0.6, 0.6):
            box(d, (x - 0.05, y - 0.05, 0.0), (x + 0.05, y + 0.05, 4.0))
    for z in (2.0, 3.9):
        plank_row(m.p("Wood_Plank"), -1.05, 1.05, -0.65, 0.65, z, z + 0.05, {0: 5, 1: 3, 2: 1}[lod], axis="x")
    if lod < 2:
        for y in (-0.6, 0.6):
            cyl(d, (-1.0, y, 0.2), (1.0, y, 1.9), 0.03, 0.03, 4, False)
        for x in (-0.7, -0.3):
            cyl(d, (x, -0.75, 0.0), (x, -0.75, 4.0), 0.03, 0.03, 4, False)
        for k in range(12):
            z = 0.3 + k * 0.32
            cyl(d, (-0.7, -0.75, z), (-0.3, -0.75, z), 0.02, 0.02, 4, False)
    return m.out()


def p_wagon_armored(spec, lod):
    """Chariot blindé nain (n° 133), 6 x 2,5 m, H 3,5 m : caisse bardée de plaques
    rivetées, toit en bâtière, meurtrières, quatre roues cerclées."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-3.0, -1.1, 0.7), (3.0, 1.1, 0.9))
    box(m.p("Iron"), (-2.8, -1.15, 0.9), (2.8, 1.15, 2.7))
    r = m.p("Iron")
    for s in (-1, 1):
        _quad(r, (-2.9, s * 1.2, 2.7), (2.9, s * 1.2, 2.7), (2.9, 0.0, 3.5), (-2.9, 0.0, 3.5))
    for x in (-2.9, 2.9):
        j = len(r.v)
        r.v += [Vector((x, -1.2, 2.7)), Vector((x, 1.2, 2.7)), Vector((x, 0, 3.5))]
        r.f.append((j, j + 1, j + 2)); r.uv.append([(0, 0), (1, 0), (0.5, 1)]); r.cn.append(None)
    if lod < 2:
        for x in (-2.0, -0.7, 0.7, 2.0):
            for s in (-1, 1):
                box(d, (x - 0.2, s * 1.16 - 0.01, 1.9), (x + 0.2, s * 1.16 + 0.01, 2.0))   # meurtrières
        for z in (1.2, 2.4):
            for s in (-1, 1):
                box(m.p("Brass"), (-2.8, s * 1.17 - 0.01, z - 0.03), (2.8, s * 1.17 + 0.01, z + 0.03))
        box(d, (3.0, -0.08, 0.6), (4.0, 0.08, 0.75))   # timon
    for x in (-2.0, 2.0):
        for y in (-1.25, 1.25):
            wheel(m, (x, y, 0.65), 0.65, 0.2, lod, 8, axis="y")
    return m.out()


def p_stool_low(spec, lod):
    """Tabouret bas nain (n° 134), assise 0,35 m, trois pieds."""
    m = M()
    cyl(m.p("Wood_Plank"), (0, 0, 0.29), (0, 0, 0.35), 0.2, 0.2, S(lod, 12))
    for k in range(3):
        a = k * 2 * math.pi / 3
        cyl(m.p("Wood_Dark"), (math.cos(a) * 0.17, math.sin(a) * 0.17, 0.0), (math.cos(a) * 0.1, math.sin(a) * 0.1, 0.29), 0.025, 0.022, 5, False)
    return m.out()


def p_daybed(spec, lod):
    """Divan à coussins (n° 135), 2 x 0,9 m : châssis sculpté, matelas, dossier d'un bout."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-1.0, -0.45, 0.15), (1.0, 0.45, 0.32))
    for x in (-0.9, 0.9):
        for y in (-0.35, 0.35):
            lathe_at(d, x, y, [(0.04, 0.0), (0.06, 0.08), (0.04, 0.15)], S(lod, 6))
    box(d, (-1.0, -0.45, 0.32), (-0.9, 0.45, 0.8))
    box(m.p("Cloth_Red"), (-0.9, -0.42, 0.32), (1.0, 0.42, 0.45))
    if lod < 2:
        for k, x in enumerate((-0.65, -0.3)):
            lathe_at(m.p("Cloth_Ochre" if k else "Cloth_Striped"), x, 0, [(0.001, 0.45), (0.2, 0.5), (0.22, 0.6), (0.001, 0.66)], S(lod, 8))
    return m.out()


def p_carafe(spec, lod):
    """Carafe de verre (n° 136), H 0,35 m."""
    m = M()
    lathe(m.p("Glass_Clear"), [(0.06, 0.0), (0.09, 0.05), (0.1, 0.14), (0.05, 0.24), (0.035, 0.31), (0.045, 0.35)], S(lod, 12))
    cyl(m.p("Glass_Clear"), (0, 0, 0.0), (0, 0, 0.0), 0.06, 0.06, S(lod, 12))
    return m.out()


def p_glass_flute(spec, lod):
    """Flûte de verre (n° 136), H 0,22 m."""
    m = M()
    lathe(m.p("Glass_Clear"), [(0.035, 0.0), (0.006, 0.01), (0.005, 0.09), (0.025, 0.12), (0.03, 0.22)], S(lod, 10))
    return m.out()


def p_bed_canopy(spec, lod):
    """Lit à baldaquin à colonnes torses (n° 137), 2,2 x 1,8 m, H 2,4 m."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.9, -1.1, 0.2), (0.9, 1.1, 0.45))
    box(m.p("Cloth_White"), (-0.85, -1.05, 0.45), (0.85, 1.05, 0.62))
    box(m.p("Cloth_Red"), (-0.86, -1.06, 0.5), (0.86, 0.3, 0.64))
    box(d, (-0.9, 1.0, 0.45), (0.9, 1.1, 1.4))
    for x in (-0.85, 0.85):
        for y in (-1.05, 1.05):
            n = {0: 16, 1: 8, 2: 2}[lod]
            pts = [Vector((x + 0.025 * math.cos(k * 1.3), y + 0.025 * math.sin(k * 1.3), 2.4 * k / n)) for k in range(n + 1)]
            API["tube"](d, pts, [0.05] * (n + 1), S(lod, 6), 0.5)
    box(d, (-0.9, -1.1, 2.3), (0.9, 1.1, 2.4))
    c = m.p("Cloth_Red")
    for x in (-0.92, 0.92):
        _quad(c, (x, -1.1, 2.3), (x, 1.1, 2.3), (x, 1.1, 1.5), (x, -1.1, 1.7))
    _quad(c, (-0.92, 1.12, 2.3), (0.92, 1.12, 2.3), (0.92, 1.12, 1.45), (-0.92, 1.12, 1.45))
    return m.out()


def p_goblet_metal(spec, lod):
    """Gobelet de métal (n° 138), H 0,15 m."""
    m = M()
    lathe(m.p("Brass"), [(0.04, 0.0), (0.012, 0.02), (0.012, 0.06), (0.045, 0.09), (0.05, 0.15), (0.045, 0.15), (0.04, 0.095)], S(lod, 10))
    cyl(m.p("Brass"), (0, 0, 0.0), (0, 0, 0.0), 0.04, 0.04, S(lod, 10))
    return m.out()


def p_bowl_wood(spec, lod):
    """Écuelle de bois (n° 138), Ø 0,18 m."""
    m = M()
    lathe(m.p("Wood_Plank"), [(0.05, 0.0), (0.085, 0.03), (0.095, 0.07), (0.085, 0.07), (0.075, 0.035), (0.001, 0.02)], S(lod, 12))
    return m.out()


def p_food_platter(spec, lod):
    """Corbeille de fruits et de pains (n° 139), Ø 0,4 m."""
    m = M()
    lathe(m.p("Straw"), [(0.12, 0.0), (0.2, 0.06), (0.21, 0.1), (0.19, 0.1), (0.17, 0.065), (0.001, 0.02)], S(lod, 12))
    rng = random.Random(spec["seed"])
    for k in range({0: 7, 1: 4, 2: 2}[lod]):
        tex = ("Cloth_Red", "Cloth_Ochre", "Bone")[k % 3]
        x, y = rng.uniform(-0.1, 0.1), rng.uniform(-0.1, 0.1)
        r = rng.uniform(0.035, 0.05) if tex != "Bone" else 0.06
        lathe_at(m.p(tex), x, y, [(0.001, 0.05), (r, 0.05 + r), (0.001, 0.05 + 2 * r)], S(lod, 8))
    return m.out()


def p_pouch_large(spec, lod):
    """Bourse de cuir à gemmes (n° 142, remplace Pouch_Large) : sac noué, gemmes au pied."""
    m = M()
    lathe(m.p("Leather"), [(0.06, 0.0), (0.1, 0.04), (0.095, 0.09), (0.04, 0.125), (0.05, 0.16)], S(lod, 10))
    if lod < 2:
        cyl(m.p("Rope"), (0, 0, 0.12), (0, 0, 0.13), 0.045, 0.045, S(lod, 8), cap=False)
        for k, (x, y) in enumerate(((0.09, -0.03), (0.1, 0.03), (0.07, 0.05))):
            lathe_at(m.p(("Glass_Green", "Glass_Amber", "Glass_Clear")[k]), x, y, [(0.001, 0.0), (0.012, 0.01), (0.001, 0.02)], 5)
    return m.out()


# ====================================================================== T4
# Atelier décors, tome 4 (n° 143-169 ; 170 = Tent_Striped_1, fait au T1).
def p_flower_garden(spec, lod):
    """Massif de fleurs de jardin (n° 143) : _1 iris violets, _2 lis blancs ; H ~0,8 m."""
    m = M()
    p = m.p("Plant_Iris" if spec["id"].endswith("1") else "Plant_GardenLily", True)
    rng = random.Random(spec["seed"])
    n = {0: 6, 1: 4, 2: 2}[lod]
    for k in range(n):
        a = math.pi * k / n + rng.uniform(-0.2, 0.2)
        c = Vector((rng.uniform(-0.15, 0.15), rng.uniform(-0.15, 0.15), 0))
        dx = Vector((math.cos(a), math.sin(a), 0)) * 0.45
        h = rng.uniform(0.75, 0.9)
        _quad(p, c - dx, c + dx, c + dx + Vector((0, 0, h)), c - dx + Vector((0, 0, h)))
    return m.out()


def p_cypress_potted(spec, lod):
    """Cyprès taillé en bac (n° 144) : bac de terre cuite 0,8 m, fuseau de feuillage, H 2,5 m."""
    m = M()
    lathe(m.p("Ceramic"), [(0.32, 0.0), (0.4, 0.55), (0.44, 0.6), (0.42, 0.62), (0.36, 0.58)], S(lod, 12))
    cyl(m.p("Rock_Ochre"), (0, 0, 0.55), (0, 0, 0.55), 0.38, 0.38, S(lod, 12))
    cyl(m.p("Bark_Dark"), (0, 0, 0.5), (0, 0, 0.9), 0.05, 0.04, 5)
    lathe(m.p("Hedge"), [(0.001, 0.8), (0.32, 1.05), (0.38, 1.5), (0.3, 2.0), (0.14, 2.35), (0.001, 2.5)], S(lod, 12))
    return m.out()


def p_hedge(spec, lod):
    """Buis taillé (n° 145) : _1 boule Ø 1,5 m sur pied court, _2 module de haie 2 x 1,2 x 1,2 m."""
    m = M()
    h = m.p("Hedge")
    if spec["id"].endswith("1"):
        lathe(h, [(0.001, 0.0), (0.5, 0.08), (0.75, 0.75), (0.55, 1.35), (0.001, 1.5)], S(lod, 14))
    else:
        i0 = len(h.v)
        box(h, (-1.0, -0.6, 0.0), (1.0, 0.6, 1.2))
        _jitter(h, i0, 0.02, spec["seed"] % 7)
    return m.out()


def _statue_figure(m, base_z, H, lod):
    """Silhouette drapée neutre, sans visage (décision du propriétaire, Q18) : robe
    évasée, épaules, bras croisés, tête ovale ; hauteur H (m) depuis base_z."""
    s = m.p("Stone_Carved")
    k = H / 1.6
    lathe_at(s, 0, 0, [(0.32 * k, base_z), (0.28 * k, base_z + 0.25 * H), (0.21 * k, base_z + 0.55 * H),
                        (0.24 * k, base_z + 0.76 * H), (0.2 * k, base_z + 0.8 * H), (0.07 * k, base_z + 0.84 * H)], S(lod, 14))
    lathe_at(s, 0, 0, [(0.001, base_z + 0.84 * H), (0.1 * k, base_z + 0.89 * H), (0.105 * k, base_z + 0.95 * H),
                        (0.06 * k, base_z + 0.99 * H), (0.001, base_z + H)], S(lod, 10))
    if lod < 2:   # bras repliés sur la poitrine, voile tombant dans le dos
        cyl(s, (-0.23 * k, 0.0, base_z + 0.75 * H), (0.08 * k, -0.2 * k, base_z + 0.62 * H), 0.06 * k, 0.05 * k, 6)
        cyl(s, (0.23 * k, 0.0, base_z + 0.75 * H), (-0.08 * k, -0.2 * k, base_z + 0.65 * H), 0.06 * k, 0.05 * k, 6)
        box(s, (-0.16 * k, 0.12 * k, base_z + 0.35 * H), (0.16 * k, 0.2 * k, base_z + 0.92 * H))


def p_statue_garden(spec, lod):
    """Statue de jardin (n° 147) : _1 figure drapée sur colonne (H 4 m), _2 sur socle (H 2,6 m)."""
    m = M()
    s = m.p("Stone_Carved")
    if spec["id"].endswith("1"):
        box(s, (-0.4, -0.4, 0.0), (0.4, 0.4, 0.3))
        lathe(s, [(0.25, 0.3), (0.22, 0.45), (0.22, 2.1), (0.3, 2.3)], S(lod, 12))
        box(s, (-0.35, -0.35, 2.3), (0.35, 0.35, 2.4))
        _statue_figure(m, 2.4, 1.6, lod)
    else:
        box(s, (-0.45, -0.45, 0.0), (0.45, 0.45, 0.2))
        box(s, (-0.36, -0.36, 0.2), (0.36, 0.36, 0.95))
        box(s, (-0.42, -0.42, 0.95), (0.42, 0.42, 1.05))
        _statue_figure(m, 1.05, 1.55, lod)
    return m.out()


def p_urn_stone(spec, lod):
    """Urne de pierre sur socle (n° 148), H 1,6 m."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-0.3, -0.3, 0.0), (0.3, 0.3, 0.7))
    box(s, (-0.34, -0.34, 0.7), (0.34, 0.34, 0.78))
    lathe(s, [(0.12, 0.78), (0.08, 0.86), (0.16, 0.92), (0.3, 1.15), (0.28, 1.35), (0.2, 1.45), (0.24, 1.52), (0.2, 1.55), (0.001, 1.53)], S(lod, 14))
    if lod < 2:
        for sgn in (-1, 1):
            pts = [Vector((sgn * (0.28 + 0.08 * math.sin(a)), 0, 1.2 + 0.18 * (1 - math.cos(a)) / 2 + 0.1 * math.sin(a))) for a in [k * math.pi / 5 for k in range(6)]]
            API["tube"](s, pts, [0.025] * 6, 5, 0.5)
    return m.out()


def p_gravestone(spec, lod):
    """Pierre tombale brute (n° 149) : _1 dalle dressée arrondie, _2 bloc fruste, _3 stèle
    haute fendue ; usées, moussues, base enfoncée de 0,3 m."""
    m = M()
    v = spec["id"][-1]
    s = m.p("Rock_Mossy" if v != "2" else "Rock_Grey")
    i0 = len(s.v)
    if v == "1":
        box(s, (-0.32, -0.09, -0.3), (0.32, 0.09, 0.7))
        cyl(s, (0, -0.09, 0.7), (0, 0.09, 0.7), 0.32, 0.32, S(lod, 10))
    elif v == "2":
        box(s, (-0.35, -0.2, -0.3), (0.35, 0.2, 0.55))
    else:
        box(s, (-0.25, -0.1, -0.3), (0.25, 0.1, 1.2))
        box(s, (-0.2, -0.1, 1.2), (0.2, 0.1, 1.45))
    _jitter(s, i0, 0.02, spec["seed"] % 11)
    tilt = Matrix.Rotation(math.radians(random.Random(spec["seed"]).uniform(-8, 8)), 4, "X")
    for k in range(i0, len(s.v)):
        q = tilt @ s.v[k]
        s.v[k] = Vector((q.x, q.y, max(q.z, -0.3)))
    return m.out()


def p_fence_iron(spec, lod):
    """Grille de fer forgé à piques (n° 150), module 2 m ; _Ornament : volutes ; remplace
    Prop_MetalFence_* (même boîte) ou module neuf Fence_Iron_Spear_1 (H 2 m)."""
    m = M()
    i = m.p("Iron")
    if "bbox_ref" in spec:
        H = spec["bbox_ref"][3]
    else:
        H = 2.0
    box(i, (-0.97, -0.03, 0.1), (0.97, 0.03, 0.16))
    box(i, (-0.97, -0.03, H * 0.82), (0.97, 0.03, H * 0.82 + 0.06))
    for x in (-0.97, 0.97):
        box(m.p("Stone_Carved") if x < 0 else i, (x - 0.05, -0.06, 0.0), (x + 0.05, 0.06, H * 0.9))
    nb = {0: 9, 1: 5, 2: 3}[lod]
    for k in range(nb):
        x = -0.8 + 1.6 * k / (nb - 1)
        cyl(i, (x, 0, 0.1), (x, 0, H * 0.94), 0.012, 0.012, S(lod, 6), False)
        if lod < 2:
            cyl(i, (x, 0, H * 0.94), (x, 0, H), 0.03, 0.001, 4)
    if lod < 2 and spec["id"].endswith("Ornament"):
        for k in range(nb - 1):
            x = -0.8 + 1.6 * (k + 0.5) / (nb - 1)
            pts = [Vector((x + 0.06 * math.cos(a), 0, H * 0.5 + 0.08 * math.sin(a) + 0.02 * a)) for a in [j * math.pi / 3 for j in range(8)]]
            API["tube"](i, pts, [0.008] * 8, 4, 0.5)
    return m.out()


def p_stall_tent_market(spec, lod):
    """Tente de marché à auvent frangé sur mâts rayés (n° 151), 3 x 3 m, mât 4 m ;
    _1 rouge, _2 rayée, _3 bleue."""
    m = M()
    tex = {"1": "Cloth_Red", "2": "Cloth_Striped", "3": "Cloth_Blue"}[spec["id"][-1]]
    c = m.p(tex)
    for x in (-1.5, 1.5):
        for y in (-1.5, 1.5):
            cyl(m.p("Wood_Plank") if (x > 0) == (y > 0) else m.p("Cloth_White"), (x, y, 0.0), (x, y, 2.6), 0.05, 0.045, S(lod, 6))
    cyl(m.p("Wood_Dark"), (0, 0, 2.6), (0, 0, 4.0), 0.06, 0.05, S(lod, 6))
    apex = Vector((0, 0, 3.8))
    cs = [Vector((-1.6, -1.6, 2.6)), Vector((1.6, -1.6, 2.6)), Vector((1.6, 1.6, 2.6)), Vector((-1.6, 1.6, 2.6))]
    for k in range(4):
        a, b = cs[k], cs[(k + 1) % 4]
        j = len(c.v)
        c.v += [a, b, apex]
        c.f.append((j, j + 1, j + 2)); c.uv.append([(0, 0), (1, 0), (0.5, 1)]); c.cn.append(None)
        nf = {0: 6, 1: 3, 2: 1}[lod]   # lambrequin frangé
        for q in range(nf):
            p0, p1 = a.lerp(b, q / nf), a.lerp(b, (q + 1) / nf)
            j = len(c.v)
            c.v += [p0, p1, (p0 + p1) / 2 - Vector((0, 0, 0.35))]
            c.f.append((j, j + 1, j + 2)); c.uv.append([(0, 1), (1, 1), (0.5, 0)]); c.cn.append(None)
    box(m.p("Wood_Plank"), (-1.2, -1.45, 0.8), (1.2, -0.9, 0.86))
    return m.out()


def p_cage_poultry(spec, lod):
    """Cage à volailles d'osier (n° 152), 0,8 x 0,5 x 0,45 m."""
    m = M()
    s = m.p("Straw")
    box(s, (-0.4, -0.25, 0.0), (0.4, 0.25, 0.04))
    box(s, (-0.4, -0.25, 0.41), (0.4, 0.25, 0.45))
    nb = {0: 10, 1: 6, 2: 3}[lod]
    for k in range(nb):
        x = -0.38 + 0.76 * k / (nb - 1)
        for y in (-0.24, 0.24):
            cyl(s, (x, y, 0.04), (x, y, 0.41), 0.01, 0.01, 4, False)
    for x in (-0.39, 0.39):
        for k in range(4 if lod < 2 else 2):
            y = -0.2 + 0.4 * k / 3
            cyl(s, (x, y, 0.04), (x, y, 0.41), 0.01, 0.01, 4, False)
    return m.out()


def p_cloth_rolls(spec, lod):
    """Rouleaux d'étoffe de drapier sur chevalet (n° 153), 1,2 m."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.55, 0.55):
        cyl(d, (x, -0.3, 0.0), (x, 0.0, 0.9), 0.025, 0.025, 4, False)
        cyl(d, (x, 0.3, 0.0), (x, 0.0, 0.9), 0.025, 0.025, 4, False)
    for k, (tex, y, z) in enumerate((("Cloth_Red", -0.13, 0.82), ("Cloth_Blue", 0.13, 0.82), ("Cloth_Ochre", 0.0, 0.98),
                                       ("Cloth_White", -0.12, 1.12), ("Cloth_Striped", 0.12, 1.12))[:{0: 5, 1: 3, 2: 2}[lod]]):
        cyl(m.p(tex), (-0.6, y, z), (0.6, y, z), 0.09, 0.09, S(lod, 10))
    return m.out()


def p_gate_city_iron(spec, lod):
    """Porte de ville à deux vantaux ouverts (n° 154) : vantaux de chêne 2,2 x 4,2 m à
    pentures en croix et tirants rivetés, ouverts à 90° vers l'intérieur (+Z glTF = -Y)."""
    m = M()
    w, i = m.p("Wood_Dark"), m.p("Iron")
    for sgn in (-1, 1):
        x = sgn * 2.35
        box(w, (x - 0.08, -2.25, 0.0), (x + 0.08, -0.05, 4.2))
        for z in (0.6, 2.1, 3.6):
            box(i, (x - 0.1, -2.2, z - 0.05), (x + 0.1, -0.1, z + 0.05))
        if lod < 2:
            pts = [Vector((x - 0.1 * sgn, -0.15, 0.4)), Vector((x - 0.1 * sgn, -2.1, 3.8))]
            cyl(i, pts[0], pts[1], 0.04, 0.04, 4, False)
            cyl(i, Vector((x - 0.1 * sgn, -2.1, 0.4)), Vector((x - 0.1 * sgn, -0.15, 3.8)), 0.04, 0.04, 4, False)
            if lod == 0:
                for z in (0.6, 2.1, 3.6):
                    for yy in (-0.4, -1.1, -1.8):
                        cyl(i, (x - 0.11 * sgn, yy, z), (x - 0.14 * sgn, yy, z), 0.025, 0.02, 5)
        cyl(i, (x, -0.02, 0.2), (x, -0.02, 4.0), 0.05, 0.05, S(lod, 6))
    return m.out()


def p_gallery_wood(spec, lod):
    """Galerie de bois en encorbellement (n° 155), module 2 m : plancher 1,2 m sur
    aisseliers, garde-corps à balustres ; dos en y = 0, plancher à z = 3."""
    m = M()
    d = m.p("Wood_Dark")
    plank_row(m.p("Wood_Plank"), -1.0, 1.0, -1.2, 0.0, 2.92, 3.0, {0: 6, 1: 3, 2: 1}[lod], axis="x")
    for x in (-0.9, 0.9):
        box(d, (x - 0.07, -1.2, 2.78), (x + 0.07, 0.0, 2.92))
        cyl(d, (x, 0.0, 1.9), (x, -0.95, 2.8), 0.05, 0.05, 4, False)
        box(d, (x - 0.06, -1.18, 3.0), (x + 0.06, -1.06, 4.0))
    box(d, (-1.0, -1.18, 3.95), (1.0, -1.06, 4.05))
    nb = {0: 9, 1: 5, 2: 2}[lod]
    for k in range(nb):
        x = -0.8 + 1.6 * k / max(1, nb - 1)
        box(d, (x - 0.025, -1.14, 3.0), (x + 0.025, -1.1, 3.95))
    return m.out()


def p_stairs_gallery(spec, lod):
    """Escalier extérieur de bois montant à une galerie (n° 155) : 1 m de large, 12 marches
    de 0,25 m, limons et rampe ; départ en y = 0 vers +Y."""
    m = M()
    d, w = m.p("Wood_Dark"), m.p("Wood_Plank")
    for k in range(12):
        z = (k + 1) * 0.25
        box(w, (-0.5, k * 0.3, z - 0.05), (0.5, k * 0.3 + 0.32, z))
    for x in (-0.55, 0.5):
        cyl(d, (x + 0.025, 0.0, 0.05), (x + 0.025, 3.6, 3.1), 0.05, 0.05, 4, False)
    if lod < 2:
        cyl(d, (0.55, 0.0, 1.0), (0.55, 3.6, 3.95), 0.03, 0.03, 4, False)
        for k in range(0, 12, 3):
            cyl(d, (0.55, k * 0.3, (k + 1) * 0.25), (0.55, k * 0.3, (k + 1) * 0.25 + 0.95), 0.025, 0.025, 4, False)
    return m.out()


def p_window_leaded(spec, lod):
    """Fenêtre à vitraux plombés (n° 157), 0,8 x 1,4 m : _1 losanges, _2 petits carreaux ;
    dos en y = 0, appui à z = 0."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-0.5, -0.12, 0.0), (0.5, 0.0, 0.1))
    box(s, (-0.5, -0.12, 1.5), (0.5, 0.0, 1.62))
    for x in (-0.5, 0.4):
        box(s, (x, -0.12, 0.1), (x + 0.1, 0.0, 1.5))
    box(m.p("Glass_Green" if spec["id"].endswith("1") else "Glass_Amber"), (-0.4, -0.05, 0.1), (0.4, -0.04, 1.5))
    if lod < 2:
        i = m.p("Iron")
        if spec["id"].endswith("1"):   # résille de losanges dans le cadre
            for ix in range(4):
                for iz in range(7):
                    cx, cz = -0.3 + 0.2 * ix, 0.2 + 0.2 * iz
                    pts = [(cx, cz - 0.1), (cx + 0.1, cz), (cx, cz + 0.1), (cx - 0.1, cz)]
                    for q in range(4):
                        a, b = pts[q], pts[(q + 1) % 4]
                        cyl(i, (a[0], -0.06, a[1]), (b[0], -0.06, b[1]), 0.006, 0.006, 3, False)
        else:
            for k in range(1, 4):
                cyl(i, (-0.4 + 0.2 * k, -0.06, 0.1), (-0.4 + 0.2 * k, -0.06, 1.5), 0.008, 0.008, 3, False)
            for k in range(1, 7):
                cyl(i, (-0.4, -0.06, 0.1 + 0.2 * k), (0.4, -0.06, 0.1 + 0.2 * k), 0.008, 0.008, 3, False)
    return m.out()


def p_stalls_gothic(spec, lod):
    """Stalle gothique de bois sculpté à pinacles (n° 158), module 1 x 0,7 x 3 m."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.5, -0.35, 0.0), (0.5, 0.35, 0.1))
    box(d, (-0.45, -0.3, 0.42), (0.45, 0.3, 0.48))
    box(d, (-0.5, 0.28, 0.1), (0.5, 0.35, 2.4))
    for x in (-0.5, 0.45):
        box(d, (x, -0.35, 0.1), (x + 0.05, 0.35, 1.0))
    box(d, (-0.5, -0.35, 2.4), (0.5, 0.35, 2.5))
    if lod < 2:
        for x in (-0.45, 0.0, 0.45):
            lathe_at(d, x, -0.3, [(0.06, 2.5), (0.05, 2.7), (0.001, 3.0)], 4)
        _arch_band(d, -0.4, 0.4, 1.8, 0.45, 0.06, 0.06, lod, y0=(-0.33, -0.27))
    return m.out()


def p_ruin_wall(spec, lod):
    """Ruine (n° 159) : _1 pan de mur de brique effondré (H 6 m), _2 arc brisé, _3 frise
    sculptée tombée (bloc couché)."""
    m = M()
    v = spec["id"][-1]
    rng = random.Random(spec["seed"])
    if v == "1":
        b = m.p("Brick_Red")
        n = 8
        for k in range(n):
            x0, x1 = -2.0 + 4.0 * k / n, -2.0 + 4.0 * (k + 1) / n
            top = 6.0 * (1 - abs((k + 0.5) / n - 0.35) * 1.4) + rng.uniform(-0.6, 0.6)
            box(b, (x0, -0.3, 0.0), (x1, 0.3, max(0.8, top)))
        if lod < 2:
            for k in range(6):   # briques tombées au pied du pan
                cx, cy = rng.uniform(-2.2, 2.2), rng.uniform(-1.6, -0.6)
                box(b, (cx - 0.25, cy - 0.12, 0.0), (cx + 0.25, cy + 0.12, rng.uniform(0.15, 0.3)))
    elif v == "2":
        s = m.p("Stone_Wall")
        box(s, (-2.6, -0.5, 0.0), (-1.8, 0.5, 2.6))   # pile effondrée
        box(s, (1.8, -0.5, 0.0), (2.6, 0.5, 4.5))     # pile portant le reste de l'arc
        # arc interrompu : 60 % des claveaux, depuis la pile gauche
        f0 = len(s.f)
        _arch_band(s, -1.8, 1.8, 4.5, 1.8, 1.0, 0.45, lod)
        n = {0: 14, 1: 8, 2: 5}[lod]
        keep = f0 + int(n * 0.6) * 4
        del s.f[keep:], s.uv[keep:], s.cn[keep:]
    else:
        s = m.p("Stone_Carved")
        box(s, (-1.4, -0.45, 0.0), (1.4, 0.45, 0.6))
        if lod < 2:   # frise : rang de rosettes en relief
            for k in range(5):
                x = -1.1 + 0.55 * k
                cyl(s, (x, -0.46, 0.3), (x, -0.52, 0.3), 0.16, 0.12, S(lod, 8))
    return m.out()


def p_tea_set(spec, lod):
    """Service de table (n° 160) : théière, quatre tasses, plat de gâteaux, sur plateau 0,6 m."""
    m = M()
    cer = m.p("Ceramic")
    box(m.p("Brass"), (-0.3, -0.22, 0.0), (0.3, 0.22, 0.02))
    lathe_at(cer, -0.12, 0.0, [(0.05, 0.02), (0.1, 0.08), (0.095, 0.16), (0.04, 0.2), (0.05, 0.22), (0.001, 0.25)], S(lod, 12))
    if lod < 2:
        cyl(cer, (-0.03, 0, 0.1), (0.02, 0, 0.19), 0.015, 0.01, 5)
    for k, (x, y) in enumerate(((0.08, -0.12), (0.18, -0.12), (0.08, 0.12), (0.18, 0.12))):
        lathe_at(cer, x, y, [(0.025, 0.02), (0.04, 0.06), (0.038, 0.06), (0.02, 0.025)], S(lod, 8))
    lathe_at(m.p("Bone"), 0.0, 0.14, [(0.001, 0.02), (0.08, 0.025), (0.06, 0.05), (0.001, 0.06)], S(lod, 10))
    return m.out()


def p_chair_gothic(spec, lod):
    """Fauteuil gothique à haut dossier (n° 161), H 1,8 m, assise 0,45 m, pinacles."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.28, 0.28):
        box(d, (x - 0.04, -0.25, 0.0), (x + 0.04, -0.17, 0.66))
        box(d, (x - 0.04, 0.2, 0.0), (x + 0.04, 0.28, 1.7))
        box(d, (x - 0.04, -0.27, 0.62), (x + 0.04, 0.28, 0.68))
        if lod < 2:
            lathe_at(d, x, 0.24, [(0.04, 1.7), (0.03, 1.75), (0.001, 1.82)], 4)
    box(m.p("Cloth_Red"), (-0.3, -0.25, 0.42), (0.3, 0.24, 0.5))
    box(d, (-0.26, 0.22, 0.5), (0.26, 0.26, 1.62))
    if lod < 2:
        _arch_band(d, -0.2, 0.2, 1.25, 0.32, 0.04, 0.04, lod, y0=(0.19, 0.22))
    return m.out()


def p_table_carved_long(spec, lod):
    """Longue table sculptée à piètement en lyre (n° 162), 4 x 1 m, H 0,78 m."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-2.0, -0.5, 0.7), (2.0, 0.5, 0.78))
    for x in (-1.6, 0.0, 1.6):
        box(d, (x - 0.35, -0.08, 0.0), (x + 0.35, 0.08, 0.08))
        lathe_at(d, x, 0, [(0.08, 0.08), (0.14, 0.2), (0.07, 0.38), (0.12, 0.55), (0.08, 0.7)], S(lod, 8))
    box(d, (-1.6, -0.04, 0.12), (1.6, 0.04, 0.2))
    return m.out()


def p_sconce_candle(spec, lod):
    """Applique murale à cinq bougies (n° 163), 0,6 m ; dos en y = 0, base à z = 0."""
    m = M()
    i = m.p("Brass")
    box(i, (-0.05, -0.03, 0.0), (0.05, 0.0, 0.3))
    cyl(i, (0, -0.03, 0.15), (0, -0.2, 0.15), 0.015, 0.015, 5)
    for k in range(5):
        x = -0.26 + 0.13 * k
        z = 0.22 + 0.08 * (1 - abs(k - 2) / 2)
        cyl(i, (0, -0.2, 0.15), (x, -0.2, z), 0.01, 0.01, 4, False)
        cyl(i, (x, -0.2, z), (x, -0.2, z + 0.02), 0.035, 0.03, 6)
        candle(m, Vector((x, -0.2, z + 0.02)), 0.12, 0.016, lod)
    return m.out()


def p_quill_inkwell(spec, lod):
    """Plume et encrier (n° 164), 0,3 m."""
    m = M()
    lathe(m.p("Glass_Clear"), [(0.035, 0.0), (0.04, 0.04), (0.02, 0.06), (0.022, 0.07)], S(lod, 10))
    cyl(m.p("Wood_Dark"), (0, 0, 0.0), (0, 0, 0.0), 0.035, 0.035, S(lod, 10))
    p = m.p("Paper")
    _quad(p, (0.0, 0.0, 0.06), (0.04, 0.0, 0.32), (0.07, 0.0, 0.3), (0.012, 0.0, 0.06))
    return m.out()


def p_mirror_standing(spec, lod):
    """Grand miroir sur pied à cadre sculpté (n° 165), H 2 m."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.4, 0.4):
        box(d, (x - 0.04, -0.3, 0.0), (x + 0.04, 0.3, 0.06))
        box(d, (x - 0.04, -0.04, 0.06), (x + 0.04, 0.04, 1.85))
        lathe_at(d, x, 0, [(0.04, 1.85), (0.06, 1.9), (0.001, 2.0)], 6)
    box(d, (-0.36, -0.05, 0.45), (0.36, 0.05, 0.52))
    box(d, (-0.36, -0.05, 1.75), (0.36, 0.05, 1.82))
    for x in (-0.36, 0.3):
        box(d, (x, -0.05, 0.52), (x + 0.06, 0.05, 1.75))
    box(m.p("Mirror"), (-0.3, -0.03, 0.52), (0.3, -0.02, 1.75))
    return m.out()


def p_sign_tavern_skull(spec, lod):
    """Enseigne d'auberge à crâne d'aurochs sur potence à volutes (n° 166), 1,5 x 1 m ;
    dos en y = 0 (façade), potence à z = 3."""
    m = M()
    i = m.p("Iron")
    box(i, (-0.05, -0.04, 2.4), (0.05, 0.0, 3.3))
    cyl(i, (0, -0.02, 3.2), (0, -1.5, 3.2), 0.025, 0.025, 5)
    if lod < 2:
        pts = [Vector((0, -0.02 - 0.5 * t, 2.55 + 0.55 * t + 0.15 * math.sin(t * 6))) for t in [k / 8 for k in range(9)]]
        API["tube"](i, pts, [0.015] * 9, 4, 0.5)
    b = m.p("Bone")
    lathe_at(b, 0, -1.0, [(0.001, 2.35), (0.12, 2.42), (0.2, 2.6), (0.18, 2.85), (0.001, 2.95)], S(lod, 10))
    for sgn in (-1, 1):
        pts = [Vector((sgn * (0.15 + 0.35 * t), -1.0, 2.8 + 0.25 * math.sin(t * 2.2))) for t in [k / 6 for k in range(7)]]
        API["tube"](b, pts, [0.06 * (1 - 0.8 * t) + 0.01 for t in [k / 6 for k in range(7)]], 6, 0.5, True)
    for y in (-0.75, -1.25):
        cyl(i, (0, y, 3.2), (0, y, 2.95), 0.006, 0.006, 3, False)
    for prt in m.parts.values():   # origine au point bas (le crâne), pose en façade par yOffset
        prt.v = [v - Vector((0, 0, 2.35)) for v in prt.v]
    return m.out()


def p_carpet_pattern(spec, lod):
    """Tapis à motifs losangés (n° 167), 4 x 8 m."""
    m = M()
    box(m.p("Carpet_Diamond"), (-2.0, -4.0, 0.0), (2.0, 4.0, 0.02), uv=0.125)
    return m.out()


def p_fireplace_mantel(spec, lod):
    """Cheminée à manteau (n° 168), 2 x 1,6 m : jambages, linteau mouluré, tablette, foyer."""
    m = M()
    s = m.p("Stone_Carved")
    for x in (-1.0, 0.65):
        box(s, (x, -0.45, 0.0), (x + 0.35, 0.0, 1.25))
    box(s, (-1.0, -0.45, 1.25), (1.0, 0.0, 1.5))
    box(s, (-1.1, -0.55, 1.5), (1.1, 0.0, 1.6))
    box(m.p("Stone_Wall"), (-0.65, -0.05, 0.0), (0.65, 0.0, 1.25))
    box(m.p("Rock_Red"), (-0.55, -0.4, 0.0), (0.55, -0.05, 0.03))
    if lod < 2:
        for k in range(3):
            cyl(m.p("Bark_Dark"), (-0.4 + 0.1 * k, -0.35 + 0.08 * k, 0.08), (0.4 - 0.1 * k, -0.2, 0.08 + 0.06 * k), 0.06, 0.06, 6)
    return m.out()


def p_watchpost_wood(spec, lod):
    """Guérite de bois carrée de camp (n° 169), 2 x 2 m, H 4 m : pilotis, plancher à 2 m,
    parapet de planches, toit à quatre pans, échelle ; sans croix."""
    m = M()
    d, w = m.p("Wood_Dark"), m.p("Wood_Plank")
    for x in (-0.95, 0.95):
        for y in (-0.95, 0.95):
            box(d, (x - 0.07, y - 0.07, 0.0), (x + 0.07, y + 0.07, 3.3))
    plank_row(w, -1.0, 1.0, -1.0, 1.0, 2.0, 2.06, {0: 5, 1: 3, 2: 1}[lod], axis="x")
    for (a, b) in (((-1.0, -1.0), (1.0, -0.94)), ((-1.0, 0.94), (1.0, 1.0)), ((-1.0, -1.0), (-0.94, 1.0)), ((0.94, -1.0), (1.0, 1.0))):
        box(w, (a[0], a[1], 2.06), (b[0], b[1], 2.95))
    r = m.p("Shingle")
    apex = Vector((0, 0, 4.0))
    cs = [Vector((-1.25, -1.25, 3.3)), Vector((1.25, -1.25, 3.3)), Vector((1.25, 1.25, 3.3)), Vector((-1.25, 1.25, 3.3))]
    for k in range(4):
        a, b = cs[k], cs[(k + 1) % 4]
        j = len(r.v)
        r.v += [a, b, apex]
        r.f.append((j, j + 1, j + 2)); r.uv.append([(0, 0), (2, 0), (1, 1)]); r.cn.append(None)
    if lod < 2:
        for x in (-0.25, 0.25):
            cyl(d, (x, -1.6, 0.0), (x, -1.0, 2.1), 0.03, 0.03, 4, False)
        for k in range(6):
            z = 0.3 + 0.3 * k
            yy = -1.6 + 0.6 * z / 2.1
            cyl(d, (-0.25, yy, z), (0.25, yy, z), 0.02, 0.02, 4, False)
    return m.out()


def p_gazebo(spec, lod):
    """Kiosque-rotonde à colonnes et coupole (n° 146), Ø 6,6 m, H ~7,2 m."""
    m = M()
    s = m.p("Stone_Carved")
    n = S(lod, 20)
    lathe(s, [(3.3, 0.0), (3.3, 0.3), (3.1, 0.3), (3.1, 0.5), (0.001, 0.5)], n)
    for k in range(8):
        a = k * math.pi / 4
        x, y = 2.75 * math.cos(a), 2.75 * math.sin(a)
        lathe_at(s, x, y, [(0.22, 0.5), (0.18, 0.62), (0.16, 4.3), (0.24, 4.5)], S(lod, 10))
    cyl(s, (0, 0, 4.5), (0, 0, 5.0), 3.1, 3.1, n, cap=False)
    cyl(s, (0, 0, 4.5), (0, 0, 5.0), 2.6, 2.6, n, cap=False)
    lathe(m.p("Shingle_Slate"), [(3.25, 5.0), (3.0, 5.6), (2.4, 6.3), (1.4, 6.85), (0.3, 7.05), (0.001, 7.08)], n)
    lathe(s, [(0.001, 4.98), (2.6, 4.98)], n)
    if lod < 2:
        lathe(m.p("Brass"), [(0.08, 7.05), (0.12, 7.15), (0.001, 7.3)], 6)
    return m.out()


# ====================================================================== T5
# Atelier décors, tome 5 (n° 171-185).
def p_log_fallen(spec, lod):
    """Tronc abattu couché (n° 172) : _1 8 m, _2 11 m, Ø ~0,6 m, chicots de branches,
    bout cassé ; légèrement enfoncé."""
    m = M()
    L = 8.0 if spec["id"].endswith("1") else 11.0
    rng = random.Random(spec["seed"])
    b = m.p("Bark_Dark")
    pts = [Vector((-L / 2 + L * k / 6, rng.uniform(-0.12, 0.12), 0.28 - 0.06 * k / 6)) for k in range(7)]
    API["tube"](b, pts, [0.34 - 0.12 * k / 6 for k in range(7)], S(lod, 10), 0.5, True)
    if lod < 2:
        for k in range(4):
            x = -L / 2 + L * (0.25 + 0.17 * k)
            a = rng.uniform(0, 6.28)
            d = Vector((rng.uniform(-0.3, 0.3), math.cos(a), abs(math.sin(a)) + 0.2)).normalized()
            p0 = Vector((x, 0, 0.3))
            cyl(b, p0, p0 + d * rng.uniform(0.6, 1.3), 0.08, 0.03, 5)
    return m.out()


def p_stump(spec, lod):
    """Souche à racines (n° 172), Ø ~0,9 m, H 0,6 m, dessus scié et grisé."""
    m = M()
    b = m.p("Bark_Dark")
    cyl(b, (0, 0, -0.1), (0, 0, 0.6), 0.42, 0.36, S(lod, 12), cap=False)
    cyl(m.p("Wood_Weathered"), (0, 0, 0.6), (0, 0, 0.6), 0.36, 0.36, S(lod, 12))
    for k in range({0: 6, 1: 4, 2: 0}[lod]):
        a = k * 2 * math.pi / 6 + 0.3
        d = Vector((math.cos(a), math.sin(a), 0))
        API["tube"](b, [d * 0.3 + Vector((0, 0, 0.3)), d * 0.75 + Vector((0, 0, 0.05)), d * 1.0 + Vector((0, 0, -0.05))],
                    [0.14, 0.08, 0.03], 5, 0.5, True)
    return m.out()


def p_pebble_river(spec, lod):
    """Galets de lit de ruisseau moussus (n° 173) : grappe de 4 à 9 galets, 0,2-0,8 m."""
    m = M()
    rng = random.Random(spec["seed"])
    n = {0: 9, 1: 5, 2: 3}[lod]
    big = 1.0 + 0.4 * (int(spec["id"][-1]) - 1)
    for k in range(n):
        tex = "Rock_Mossy" if rng.random() < 0.5 else "Rock_Grey"
        c = Vector((rng.uniform(-0.6, 0.6) * big, rng.uniform(-0.5, 0.5) * big, 0))
        r = rng.uniform(0.12, 0.35) * big
        _stone(m.p(tex), c, r, r * rng.uniform(0.45, 0.7), k + spec["seed"], lod)
    return m.out()


def p_hut_cone(spec, lod):
    """Hutte conique orkh de perches et de chaume (n° 174), Ø 4 m, H 5 m, porte basse."""
    m = M()
    n = S(lod, 14)
    lathe(m.p("Thatch"), [(2.05, 0.0), (1.9, 0.6), (1.3, 2.2), (0.6, 3.8), (0.12, 4.6), (0.001, 4.7)], n)
    d = m.p("Wood_Dark")
    for k in range({0: 6, 1: 3, 2: 0}[lod]):   # perches dépassant de la pointe
        a = k * 2 * math.pi / 6
        cyl(d, (math.cos(a) * 0.15, math.sin(a) * 0.15, 4.2), (math.cos(a) * 0.45, math.sin(a) * 0.45, 5.1), 0.04, 0.03, 4, False)
    # porte : encadrement de perches et peau tendue sur le flanc -Y
    box(m.p("Fur"), (-0.45, -2.0, 0.0), (0.45, -1.9, 1.5))
    for x in (-0.5, 0.5):
        cyl(d, (x, -2.0, 0.0), (x * 0.8, -1.75, 1.7), 0.05, 0.05, 4, False)
    if lod < 2:
        cyl(m.p("Rope"), (0, 0, 1.2), (0, 0, 1.25), 1.72, 1.72, n, cap=False)
    return m.out()


def p_chimney_drystone(spec, lod):
    """Cheminée de pierres sèches isolée, reste d'une hutte brûlée (n° 175), H 4,5 m,
    base 1,2 m, sommet ébréché."""
    m = M()
    s = m.p("Stone_Wall")
    i0 = len(s.v)
    box(s, (-0.6, -0.6, 0.0), (0.6, 0.6, 1.4))
    box(s, (-0.45, -0.45, 1.4), (0.45, 0.45, 3.6))
    box(s, (-0.38, -0.38, 3.6), (0.3, 0.38, 4.5))
    _jitter(s, i0, 0.04, spec["seed"] % 7)
    for k in range(i0, len(s.v)):
        s.v[k] = Vector((s.v[k].x, s.v[k].y, max(s.v[k].z, 0.0)))
    box(m.p("Rock_Red"), (-0.35, -0.62, 0.0), (0.35, -0.55, 0.8))   # âtre noirci
    if lod < 2:
        rng = random.Random(spec["seed"])
        for k in range(5):
            _stone(m.p("Rock_Grey"), Vector((rng.uniform(-1.4, 1.4), rng.uniform(-1.4, -0.7), 0)), 0.2, 0.15, k, lod)
    return m.out()


def p_stakes_chevaux(spec, lod):
    """Chevaux de frise (n° 176) : module 4 m de pieux géants (5-6 m) en X, liés de cordes."""
    m = M()
    d = m.p("Wood_Weathered")
    cyl(d, (-2.0, 0, 0.6), (2.0, 0, 0.6), 0.18, 0.18, S(lod, 8))
    for k in range(4):
        x = -1.5 + k
        for sgn in (-1, 1):
            a = math.radians(38)
            tip = Vector((x, sgn * math.cos(a) * 2.8, 0.6 + math.sin(a) * 2.8))
            base = Vector((x, -sgn * math.cos(a) * 0.6, 0.0))
            cyl(d, base, tip, 0.1, 0.02, S(lod, 6))
    if lod < 2:
        for k in range(4):
            x = -1.5 + k
            cyl(m.p("Rope"), (x - 0.12, 0, 0.6), (x + 0.12, 0, 0.6), 0.2, 0.2, S(lod, 8), cap=False)
    return m.out()


def p_ballista(spec, lod):
    """Baliste sur affût à roues (n° 177), 4 x 3 m, arc de 4 m, carreau engagé."""
    m = M()
    d = m.p("Wood_Dark")
    box(d, (-0.9, -1.6, 0.5), (0.9, 1.6, 0.7))
    for x in (-1.0, 1.0):
        for y in (-1.1, 1.1):
            wheel(m, (x, y, 0.5), 0.5, 0.15, lod, 6, axis="x")
    cyl(d, (0, 0, 0.7), (0, 0, 1.4), 0.15, 0.12, S(lod, 6))
    box(d, (-0.15, -1.8, 1.4), (0.15, 1.6, 1.6))                    # fût
    pts = [Vector((2.0 * math.sin(t), 1.1 - 0.5 * math.cos(t) ** 2, 1.55)) for t in [(k / 8 - 0.5) * 2.2 for k in range(9)]]
    API["tube"](d, pts, [0.06, 0.08, 0.1, 0.12, 0.13, 0.12, 0.1, 0.08, 0.06], S(lod, 6), 0.5)
    if lod < 2:
        cyl(m.p("Rope"), pts[0], Vector((0, -0.6, 1.62)), 0.015, 0.015, 3, False)
        cyl(m.p("Rope"), pts[-1], Vector((0, -0.6, 1.62)), 0.015, 0.015, 3, False)
        cyl(m.p("Iron"), (0, -0.6, 1.66), (0, 2.1, 1.66), 0.03, 0.03, 5)
        cyl(m.p("Iron"), (0, 2.1, 1.66), (0, 2.4, 1.66), 0.06, 0.001, 5)
    return m.out()


def p_war_drum(spec, lod):
    """Grand tambour de guerre sur fût (n° 178), Ø 1,5 m, H 1,2 m, peau tendue, cordages."""
    m = M()
    lathe(m.p("Wood_Dark"), [(0.55, 0.0), (0.72, 0.4), (0.75, 1.0), (0.74, 1.12)], S(lod, 16))
    cyl(m.p("Leather"), (0, 0, 1.12), (0, 0, 1.15), 0.76, 0.76, S(lod, 16))
    if lod < 2:
        for k in range(12 if lod == 0 else 6):
            a = k * 2 * math.pi / (12 if lod == 0 else 6)
            a2 = a + math.pi / (12 if lod == 0 else 6)
            cyl(m.p("Rope"), (0.74 * math.cos(a), 0.74 * math.sin(a), 1.12), (0.73 * math.cos(a2), 0.73 * math.sin(a2), 0.45), 0.012, 0.012, 3, False)
        for x in (-0.35, 0.35):
            cyl(m.p("Bone"), (x, -0.9, 0.02), (x * 0.6, -0.3, 0.06), 0.03, 0.05, 5)
    return m.out()


def p_treasure_pile(spec, lod):
    """Trésor (n° 179) : coffre ouvert débordant d'or, tas de pièces, sacs, coupe."""
    m = M()
    w, b = m.p("Wood_Dark"), m.p("Brass")
    box(w, (-0.5, -0.3, 0.0), (0.5, 0.3, 0.5))
    box(w, (-0.5, 0.25, 0.5), (0.5, 0.33, 1.0))                       # couvercle relevé
    lathe_at(b, 0, 0, [(0.48, 0.5), (0.35, 0.6), (0.001, 0.68)], S(lod, 10))
    lathe_at(b, 0.8, -0.2, [(0.5, 0.0), (0.3, 0.18), (0.001, 0.28)], S(lod, 12))
    if lod < 2:
        lathe_at(m.p("Leather"), -0.85, 0.1, [(0.18, 0.0), (0.22, 0.15), (0.08, 0.32), (0.1, 0.36)], S(lod, 8))
        lathe_at(b, 0.4, -0.65, [(0.05, 0.0), (0.015, 0.03), (0.015, 0.12), (0.06, 0.2)], S(lod, 8))
        for k in range(6):
            a = k * 1.1
            lathe_at(m.p(("Glass_Green", "Glass_Amber", "Glass_Clear")[k % 3]), 0.8 + 0.3 * math.cos(a), -0.2 + 0.3 * math.sin(a),
                     [(0.001, 0.12), (0.03, 0.15), (0.001, 0.19)], 5)
    return m.out()


def p_lantern_globe(spec, lod):
    """Lanterne-globe de verre suspendue (n° 180), Ø 0,5 m ; pivot au crochet (z = 0)."""
    m = M()
    i = m.p("Brass")
    cyl(i, (0, 0, 0.0), (0, 0, -0.35), 0.01, 0.01, 4, False)
    lathe(i, [(0.001, -0.33), (0.1, -0.35), (0.12, -0.38)], S(lod, 10))
    lathe(m.p("Glass_Amber"), [(0.12, -0.38), (0.24, -0.5), (0.25, -0.62), (0.2, -0.76), (0.1, -0.82)], S(lod, 14))
    lathe(i, [(0.1, -0.82), (0.12, -0.85), (0.001, -0.9)], S(lod, 10))
    candle(m, Vector((0, 0, -0.8)), 0.12, 0.025, lod)
    return m.out()


def p_torch_pole(spec, lod):
    """Mât-torche de camp (n° 181), H 3 m : perche fichée, panier de fer, flamme éteinte."""
    m = M()
    cyl(m.p("Wood_Dark"), (0, 0, 0.0), (0.03, 0.02, 2.7), 0.05, 0.04, S(lod, 6))
    lathe_at(m.p("Iron"), 0.03, 0.02, [(0.04, 2.65), (0.14, 2.8), (0.16, 3.0), (0.14, 3.0)], S(lod, 8))
    lathe_at(m.p("Rock_Red"), 0.03, 0.02, [(0.13, 2.92), (0.001, 2.98)], S(lod, 8))
    return m.out()


def p_bones_scatter(spec, lod):
    """Ossements épars (n° 182) : _1 crâne et os longs, _2 cage thoracique, _3 grand tas."""
    m = M()
    b = m.p("Bone")
    rng = random.Random(spec["seed"])
    v = spec["id"][-1]
    if v in ("1", "3"):
        n = 3 if v == "1" else 7
        for k in range(n):
            c = Vector((rng.uniform(-0.6, 0.6), rng.uniform(-0.5, 0.5), 0.1))
            lathe_at(b, c.x, c.y, [(0.001, 0.0), (0.1, 0.06), (0.11, 0.14), (0.06, 0.2), (0.001, 0.21)], S(lod, 8))
        for k in range({"1": 4, "3": 10}[v]):
            a = rng.uniform(0, 6.28)
            c = Vector((rng.uniform(-0.8, 0.8), rng.uniform(-0.7, 0.7), 0.04))
            d = Vector((math.cos(a), math.sin(a), 0.02)) * rng.uniform(0.25, 0.45)
            cyl(b, c - d, c + d, 0.03, 0.03, 5)
            if lod < 2:
                for e in (c - d, c + d):
                    lathe_at(b, e.x, e.y, [(0.001, 0.0), (0.045, 0.03), (0.001, 0.07)], 5)
    else:
        cyl(b, (-0.9, 0, 0.12), (0.9, 0, 0.12), 0.05, 0.04, 6)          # échine
        for k in range({0: 9, 1: 5, 2: 3}[lod]):
            x = -0.6 + 1.2 * k / 8
            r = 0.5 * math.sin(math.pi * (k + 1) / 10) + 0.15
            pts = [Vector((x, r * math.cos(t), 0.12 + r * math.sin(t) * 0.9)) for t in [j * math.pi / 6 for j in range(7)]]
            API["tube"](b, pts, [0.025] * 7, 4, 0.5)
        b.v = [q - Vector((0, 0, 0.08)) for q in b.v]   # posée au sol
    return m.out()


def p_termite_mound(spec, lod):
    """Termitière / cône de terre (n° 183), H ~2,5 m, cheminées secondaires."""
    m = M()
    o = m.p("Rock_Ochre")
    i0 = len(o.v)
    lathe(o, [(0.9, 0.0), (0.75, 0.6), (0.45, 1.6), (0.25, 2.3), (0.08, 2.55), (0.001, 2.6)], S(lod, 12))
    if lod < 2:
        for k in range(3):
            a = k * 2.1
            lathe_at(o, 0.45 * math.cos(a), 0.45 * math.sin(a), [(0.3, 0.0), (0.2, 0.7), (0.08, 1.2 + 0.2 * k), (0.001, 1.3 + 0.2 * k)], S(lod, 8))
    _jitter(o, i0, 0.05, spec["seed"] % 9)
    for k in range(i0, len(o.v)):
        o.v[k] = Vector((o.v[k].x, o.v[k].y, max(o.v[k].z, 0.0)))
    return m.out()


def p_wagon_steps(spec, lod):
    """Marchepied de roulotte (n° 184), 1 m : trois marches de bois sur limons."""
    m = M()
    d, w = m.p("Wood_Dark"), m.p("Wood_Plank")
    for x in (-0.3, 0.3):
        cyl(d, (x, -0.45, 0.0), (x, 0.3, 1.0), 0.035, 0.035, 4, False)
    for k in range(3):
        z = 0.25 + 0.3 * k
        y = -0.45 + 0.75 * z
        box(w, (-0.32, y - 0.1, z - 0.03), (0.32, y + 0.1, z + 0.02))
    return m.out()


def p_doll_rag(spec, lod):
    """Poupée de chiffon (n° 185), 0,3 m, assise."""
    m = M()
    c = m.p("Canvas")
    lathe(c, [(0.06, 0.02), (0.07, 0.08), (0.05, 0.16), (0.02, 0.17)], S(lod, 8))
    lathe(c, [(0.001, 0.17), (0.05, 0.2), (0.05, 0.25), (0.001, 0.28)], S(lod, 8))
    for x in (-0.03, 0.03):
        cyl(m.p("Cloth_Red"), (x, -0.02, 0.03), (x, -0.16, 0.02), 0.022, 0.02, 5)
    for x in (-0.065, 0.065):
        cyl(c, (x, 0, 0.14), (x * 1.6, -0.03, 0.06), 0.016, 0.014, 5)
    if lod < 2:
        box(m.p("Rope"), (-0.05, -0.01, 0.24), (0.05, 0.05, 0.3))
    return m.out()


# ======================================================================= Tome 6
def p_bunting_garland(spec, lod):
    """Guirlande de fanions sur deux mâts (n° 195) : portée 8 m, mâts 4,5 m, corde en
    chaînette, fanions triangulaires de quatre couleurs alternées."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-4.0, 4.0):
        cyl(d, (x, 0, 0), (x, 0, 4.5), 0.07, 0.05, S(lod, 6))
    n = {0: 24, 1: 12, 2: 6}[lod]
    sag = 1.0
    pts = [Vector((-4.0 + 8.0 * k / n, 0, 4.4 - sag * math.sin(math.pi * k / n))) for k in range(n + 1)]
    if lod < 2:
        API["tube"](m.p("Rope"), pts, [0.012] * len(pts), 4, 0.5)
    cols = ("Cloth_Red", "Cloth_Ochre", "Cloth_Blue", "Cloth_Green")
    nf = {0: 16, 1: 10, 2: 6}[lod]
    for k in range(nf):
        t0, t1 = (k + 0.15) / nf, (k + 0.85) / nf
        a = Vector((-4.0 + 8.0 * t0, 0, 4.4 - sag * math.sin(math.pi * t0)))
        b = Vector((-4.0 + 8.0 * t1, 0, 4.4 - sag * math.sin(math.pi * t1)))
        c = (a + b) / 2 - Vector((0, 0, 0.42))
        p = m.p(cols[k % 4])
        i = len(p.v)
        p.v += [a, b, c]
        p.f.append((i, i + 1, i + 2))
        p.uv.append([(0, 1), (1, 1), (0.5, 0)])
        p.cn.append(None)
    return m.out()


def p_bookcase_tall(spec, lod):
    """Grande bibliothèque murale (n° 196), 2,4 x 0,5 x 3 m : montants, six tablettes,
    rangées de livres de hauteurs variées, corniche."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-1.2, 0.0, 1.2):
        box(d, (x - 0.04, -0.25, 0), (x + 0.04, 0.25, 2.9))
    box(d, (-1.2, 0.22, 0), (1.2, 0.25, 2.9))
    zs = [0.08 + 0.47 * k for k in range(7)]
    for z in zs:
        box(d, (-1.2, -0.25, z - 0.04), (1.2, 0.25, z))
    box(d, (-1.28, -0.3, 2.9), (1.28, 0.3, 3.0))
    b = m.p("Book_Covers")
    rng = random.Random(spec["seed"])
    for z in zs[:-1]:
        for half in (-1, 1):
            x = 0.04 if half > 0 else -1.16
            end = 1.16 if half > 0 else -0.04
            step = {0: 1, 1: 2, 2: 6}[lod]
            while x < end - 0.03:
                wd = rng.uniform(0.03, 0.07) * step
                if x + wd > end:
                    break
                if rng.random() < 0.08 and lod == 0:
                    x += wd
                    continue
                hgt = rng.uniform(0.26, 0.4)
                box(b, (x, -0.21, z), (x + wd - 0.004, rng.uniform(0.0, 0.05), z + hgt), uv=2.0)
                x += wd
    return m.out()


def p_desk_scribe(spec, lod):
    """Pupitre de scribe incliné (n° 197), 1,1 x 0,7 x 1,1 m : plateau en pente,
    rebord porte-plume, tablette basse, livre ouvert et encrier."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.5, 0.5):
        for y in (-0.3, 0.3):
            h = 0.85 if y < 0 else 1.05
            box(d, (x - 0.035, y - 0.035, 0), (x + 0.035, y + 0.035, h))
    box(d, (-0.5, -0.3, 0.18), (0.5, 0.3, 0.21))
    xf = Matrix.Translation((0, 0, 0.95)) @ Matrix.Rotation(math.radians(18), 4, "X")
    box(d, (-0.55, -0.36, -0.02), (0.55, 0.36, 0.02), xf=xf)
    box(d, (-0.55, -0.4, -0.02), (0.55, -0.36, 0.05), xf=xf)
    if lod < 2:
        box(m.p("Paper"), (-0.32, -0.2, 0.02), (0.32, 0.2, 0.035), xf=xf)
        lathe_at(m.p("Glass_Green"), 0.42, 0.25, [(0.03, 1.09), (0.035, 1.12), (0.015, 1.16)], S(lod, 8))
    return m.out()


def p_paper_stack(spec, lod):
    """Piles de documents (n° 198) : _1 trois liasses ficelées, _2 pile haute et rouleaux."""
    m = M()
    p = m.p("Paper")
    rng = random.Random(spec["seed"])
    tall = spec["id"].endswith("_2")
    piles = [(-0.18, 0.0, 0.28), (0.12, 0.05, 0.18), (0.0, -0.22, 0.12)] if not tall else [(0.0, 0.0, 0.55)]
    for cx, cy, h in piles:
        z = 0.0
        while z < h:
            dz = rng.uniform(0.02, 0.05) if lod < 2 else h
            xf = Matrix.Translation((cx + rng.uniform(-0.01, 0.01), cy, z)) @ Matrix.Rotation(rng.uniform(-0.12, 0.12), 4, "Z")
            box(p, (-0.15, -0.11, 0), (0.15, 0.11, min(dz, h - z)), uv=3.0, xf=xf)
            z += dz
        if lod == 0 and not tall:
            box(m.p("Rope"), (cx - 0.01, cy - 0.12, 0), (cx + 0.01, cy + 0.12, h + 0.005))
    if tall:
        for k in range({0: 3, 1: 2, 2: 1}[lod]):
            y = -0.25 - 0.07 * k
            cyl(p, (-0.2, y, 0.035), (0.2, y, 0.035), 0.035, 0.035, S(lod, 8))
    return m.out()


def p_curtain_drape(spec, lod):
    """Tenture de velours drapée (n° 199), 2,4 x 3,5 m : tringle, plis verticaux,
    embrasses relevant le pan sur les côtés, frange au sol."""
    m = M()
    cyl(m.p("Brass"), (-1.25, 0.0, 3.45), (1.25, 0.0, 3.45), 0.025, 0.025, S(lod, 8))
    c = m.p("Cloth_Red")
    nx = {0: 24, 1: 14, 2: 6}[lod]
    nz = {0: 8, 1: 5, 2: 2}[lod]
    i0 = len(c.v)
    for j in range(nz + 1):
        z = 3.4 * (1 - j / nz)
        for k in range(nx + 1):
            u = k / nx
            side = abs(u - 0.5) * 2
            pinch = max(0.0, side - 0.55) * (1 - abs(z - 1.2) / 2.2) if z < 3.4 else 0
            x = (-1.2 + 2.4 * u) * (1 - 0.35 * max(0.0, pinch))
            y = -0.06 * math.sin(k * math.pi / 2 * (24 / nx) ** 0) - 0.04 * pinch
            c.v.append(Vector((x, y, z)))
    for j in range(nz):
        for k in range(nx):
            a = i0 + j * (nx + 1) + k
            c.f.append((a, a + 1, a + nx + 2, a + nx + 1))
            c.uv.append([(k / nx, 1 - j / nz), ((k + 1) / nx, 1 - j / nz), ((k + 1) / nx, 1 - (j + 1) / nz), (k / nx, 1 - (j + 1) / nz)])
            c.cn.append(None)
    if lod < 2:
        for x in (-0.9, 0.9):
            cyl(m.p("Cloth_Ochre"), (x * 1.0, -0.12, 1.2), (x * 1.0, 0.04, 1.2), 0.05, 0.05, 6)
    return m.out()


def p_pyre_stake(spec, lod):
    """Bûcher à poteau (n° 200) : fagots et bûches en cercle Ø 2 m, poteau de 3 m au
    centre, corde."""
    m = M()
    w = m.p("Bark_Broad")
    rng = random.Random(spec["seed"])
    n = {0: 22, 1: 12, 2: 6}[lod]
    for k in range(n):
        a = 2 * math.pi * k / n + rng.uniform(-0.1, 0.1)
        r0, r1 = 0.95, rng.uniform(0.05, 0.25)
        z1 = rng.uniform(0.6, 0.95)
        cyl(w, (r0 * math.cos(a), r0 * math.sin(a), 0.05), (r1 * math.cos(a), r1 * math.sin(a), z1), 0.07, 0.06, S(lod, 6))
    if lod < 2:
        for k in range(8):
            a = 2 * math.pi * k / 8 + 0.3
            c = Vector((0.6 * math.cos(a), 0.6 * math.sin(a), 0.12))
            dd = Vector((-math.sin(a), math.cos(a), 0)) * 0.4
            cyl(w, c - dd, c + dd, 0.09, 0.09, S(lod, 6))
    cyl(m.p("Wood_Dark"), (0, 0, 0), (0, 0, 3.0), 0.11, 0.09, S(lod, 8))
    if lod < 2:
        cyl(m.p("Rope"), (0, 0, 1.5), (0, 0, 1.65), 0.125, 0.125, S(lod, 8), False)
    return m.out()


def p_map_table(spec, lod):
    """Table de campagne pliante avec carte déroulée (n° 201), 1,8 x 1 x 0,85 m :
    tréteaux en X, plateau, carte imaginaire lestée de pierres, dague, bougeoir."""
    m = M()
    d = m.p("Wood_Dark")
    for x in (-0.7, 0.7):
        for s in (-1, 1):
            cyl(d, (x, -0.42 * s, 0), (x, 0.42 * s, 0.8), 0.03, 0.03, S(lod, 6))
    box(d, (-0.9, -0.5, 0.8), (0.9, 0.5, 0.85))
    p = m.p("Parchment_Map")
    _quad(p, (-0.62, -0.4, 0.856), (0.62, -0.4, 0.856), (0.62, 0.4, 0.856), (-0.62, 0.4, 0.856))
    if lod < 2:
        cyl(p, (-0.66, -0.4, 0.875), (-0.66, 0.4, 0.875), 0.022, 0.022, S(lod, 8))
        for x, y in ((0.55, 0.33), (0.55, -0.33)):
            lathe_at(m.p("Rock_Grey"), x, y, [(0.04, 0.85), (0.05, 0.88), (0.001, 0.91)], 6)
        candle(m, Vector((-0.8, 0.38, 0.85)), 0.16, 0.025, lod)
    return m.out()


def p_wardrobe_painted(spec, lod):
    """Armoire peinte (n° 202), 1,6 x 0,6 x 2,2 m : caisse, deux portes à panneaux,
    corniche, pieds tournés, poignées de laiton."""
    m = M()
    w = m.p("Wood_Painted")
    box(w, (-0.8, -0.3, 0.15), (0.8, 0.3, 2.05))
    box(w, (-0.86, -0.36, 2.05), (0.86, 0.36, 2.2))
    box(w, (-0.84, -0.34, 0.12), (0.84, 0.34, 0.2))
    for x in (-0.72, 0.72):
        for y in (-0.24, 0.24):
            lathe_at(m.p("Wood_Dark"), x, y, [(0.05, 0.0), (0.07, 0.06), (0.04, 0.12)], S(lod, 8))
    if lod < 2:
        o = m.p("Wood_Dark")
        for x0, x1 in ((-0.74, -0.04), (0.04, 0.74)):
            for z0, z1 in ((0.3, 1.0), (1.15, 1.95)):
                box(o, (x0 + 0.06, -0.32, z0), (x1 - 0.06, -0.3, z1))
        box(o, (-0.01, -0.32, 0.2), (0.01, -0.3, 2.05))
        for x in (-0.09, 0.09):
            lathe_at(m.p("Brass"), x, -0.32, [(0.001, 1.04), (0.02, 1.06), (0.001, 1.1)], 6)
    return m.out()


# ======================================================================= Tome 7
def p_obelisk_ruined(spec, lod):
    """Obélisque de grès de nécropole (n° 203) : _1 debout, fût brisé en biseau à 5,5 m ;
    _2 tronçon resté sur son socle, le reste couché dans le sable."""
    m = M()
    o = m.p("Rock_Ochre")
    box(o, (-0.9, -0.9, 0), (0.9, 0.9, 0.5))
    box(o, (-0.7, -0.7, 0.5), (0.7, 0.7, 0.8))
    standing = spec["id"].endswith("_1")
    top = 5.5 if standing else 1.6

    def shaft(part, z0, z1, h0, h1, xf=None, cut=0.0):
        c = [(-h0, -h0, z0), (h0, -h0, z0), (h0, h0, z0), (-h0, h0, z0),
             (-h1, -h1, z1 - cut), (h1, -h1, z1 + cut), (h1, h1, z1 + cut * 0.4), (-h1, h1, z1 - cut * 0.6)]
        c = [Vector(v) for v in c]
        if xf is not None:
            c = [xf @ v for v in c]
        for f in ((0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7), (4, 5, 6, 7)):
            _quad(part, *[c[k] for k in f])

    shaft(o, 0.8, top, 0.5, 0.5 - 0.03 * top, cut=0.25)
    if not standing:
        xf = Matrix.Translation((0.6, 0.0, 0.35)) @ Matrix.Rotation(math.radians(88), 4, "Y") @ Matrix.Rotation(0.2, 4, "Z")
        shaft(o, 0.0, 4.2, 0.45, 0.3, xf=xf, cut=0.15)
        if lod < 2:
            xf2 = Matrix.Translation((4.75, 0.3, 0.25)) @ Matrix.Rotation(math.radians(90), 4, "Y")
            shaft(o, 0.0, 0.9, 0.3, 0.001, xf=xf2)   # pyramidion tombé
    return m.out()


def p_colossus_feet(spec, lod):
    """Pieds d'un colosse brisé sur leur socle (n° 204), socle 4,4 x 3 m, H 3,4 m :
    deux pieds nus, jambes rompues à mi-mollet, éclats au pied du socle. Aucun visage
    (statues neutres, décision Q18)."""
    m = M()
    o = m.p("Rock_Ochre")
    box(o, (-2.2, -1.5, 0), (2.2, 1.5, 0.9))
    box(o, (-2.35, -1.65, 0), (2.35, 1.65, 0.25))
    i0 = len(o.v)
    for sx, h in ((-0.85, 3.4), (0.85, 2.5)):
        box(o, (sx - 0.55, -0.3, 0.9), (sx + 0.55, 0.85, 1.5))           # talon, cou-de-pied
        box(o, (sx - 0.55, -1.2, 0.9), (sx + 0.55, -0.3, 1.18))          # avant-pied
        lathe_at(o, sx, 0.35, [(0.6, 0.9), (0.62, 1.6), (0.55, 2.2), (0.62, h - 0.3), (0.55, h)], S(lod, 10))
        if lod < 2:
            for k in range(5):
                x = sx - 0.42 + 0.21 * k
                cyl(o, (x, -1.2, 1.0), (x, -1.45, 1.0), 0.11 - 0.01 * abs(k - 1), 0.09, S(lod, 6))
    _jitter(o, i0, 0.03, spec["seed"] % 11)
    if lod < 2:
        for k in range(4):
            _stone(m.p("Rock_Ochre"), Vector((-1.8 + 1.2 * k, -2.2 + 0.2 * k, 0)), 0.45, 0.35, spec["seed"] + k, lod)
    return m.out()


def p_mausoleum_small(spec, lod):
    """Petit mausolée de pierre (n° 205), 3 x 4 x 4,2 m : socle, murs, pilastres, porte
    de bronze sous arc, fronton, toit à deux pans de dalles, marches."""
    m = M()
    w, c = m.p("Stone_Wall"), m.p("Stone_Carved")
    box(c, (-1.7, -2.2, 0), (1.7, 2.2, 0.4))
    box(c, (-1.0, -2.75, 0), (1.0, -2.2, 0.2))
    box(c, (-1.0, -2.5, 0.2), (1.0, -2.2, 0.4))
    box(w, (-1.5, -2.0, 0.4), (1.5, 2.0, 3.0))
    for x in (-1.55, -0.75, 0.75, 1.55):
        box(c, (x - 0.12, -2.12, 0.4), (x + 0.12, -1.95, 3.0))
    box(c, (-1.65, -2.15, 3.0), (1.65, 2.15, 3.2))
    _arch_band(c, -0.55, 0.55, 2.0, 0.55, 0.12, 0.14, lod, y0=(-2.08, -1.96))
    box(m.p("Brass"), (-0.55, -2.03, 0.4), (0.55, -2.0, 2.0))
    r = m.p("Stone_Carved")
    for sg in (-1, 1):
        _quad(r, (sg * 1.75, -2.25, 3.2), (sg * 1.75, 2.25, 3.2), (0, 2.25, 4.2), (0, -2.25, 4.2))
        if sg > 0:
            r.f[-1] = tuple(reversed(r.f[-1]))
    for y in (-2.25, 2.25):
        tri = (Vector((-1.75, y, 3.2)), Vector((1.75, y, 3.2)), Vector((0, y, 4.2)))
        i = len(r.v)
        r.v += list(tri)
        r.f.append((i, i + 1, i + 2) if y > 0 else (i, i + 2, i + 1))
        r.uv.append([(0, 0), (1, 0), (0.5, 1)])
        r.cn.append(None)
    return m.out()


def p_stair_spiral(spec, lod):
    """Escalier de pierre en colimaçon (n° 206), Ø 2,6 m, H 3,2 m : noyau central,
    marches en éventail (un tour), main courante de corde au LOD0."""
    m = M()
    c = m.p("Stone_Carved")
    cyl(c, (0, 0, 0), (0, 0, 3.4), 0.18, 0.18, S(lod, 10))
    n = 16
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1.15) / n
        z = 0.2 * (k + 1)
        pts = [Vector((0.15 * math.cos(a0), 0.15 * math.sin(a0), z)), Vector((1.3 * math.cos(a0), 1.3 * math.sin(a0), z)),
               Vector((1.3 * math.cos(a1), 1.3 * math.sin(a1), z)), Vector((0.15 * math.cos(a1), 0.15 * math.sin(a1), z))]
        low = [p - Vector((0, 0, 0.18)) for p in pts]
        _quad(c, *pts)
        _quad(c, low[3], low[2], low[1], low[0])
        if lod < 2:
            _quad(c, low[0], low[1], pts[1], pts[0])
            _quad(c, low[1], low[2], pts[2], pts[1])
    if lod == 0:
        rail = [Vector((1.25 * math.cos(2 * math.pi * t / 24), 1.25 * math.sin(2 * math.pi * t / 24), 0.9 + 2.8 * t / 24)) for t in range(25)]
        API["tube"](m.p("Rope"), rail, [0.025] * 25, 4, 0.5)
    return m.out()


# ======================================================================= Tome 8
def p_window_rose(spec, lod):
    """Rosace de vitrail dans son cadre de pierre (n° 207), Ø 3 m, base à 0 (pièce de
    façade posée sur un mur ou un pignon) : disque de verre, anneau mouluré, rayons."""
    m = M()
    g = m.p("Glass_Rose")
    n = S(lod, 32)
    R, zc = 1.3, 1.5
    i = len(g.v)
    g.v.append(Vector((0, 0, zc)))
    for k in range(n):
        a = 2 * math.pi * k / n
        g.v.append(Vector((R * math.cos(a), 0, zc + R * math.sin(a))))
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        g.f.append((i, i + 1 + (k + 1) % n, i + 1 + k))
        g.uv.append([(0.5, 0.5), (0.5 + 0.48 * math.cos(a1), 0.5 + 0.48 * math.sin(a1)), (0.5 + 0.48 * math.cos(a0), 0.5 + 0.48 * math.sin(a0))])
        g.cn.append(None)
    c = m.p("Stone_Carved")
    xf = Matrix.Translation((0, 0, zc)) @ Matrix.Rotation(math.pi / 2, 4, "X")
    i0 = len(c.v)
    API["tube"](c, [Vector((0, 0, -0.12)), Vector((0, 0, 0.12))], [R + 0.2, R + 0.2], n, 1.0)
    API["tube"](c, [Vector((0, 0, 0.12)), Vector((0, 0, -0.12))], [R, R], n, 1.0)
    for k in range(n):   # faces avant et arrière de l'anneau
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        for y, sg in ((-0.12, 1), (0.12, -1)):
            q = [Vector((R * math.cos(a0), R * math.sin(a0), y)), Vector((R * math.cos(a1), R * math.sin(a1), y)),
                 Vector(((R + 0.2) * math.cos(a1), (R + 0.2) * math.sin(a1), y)), Vector(((R + 0.2) * math.cos(a0), (R + 0.2) * math.sin(a0), y))]
            _quad(c, *(q if sg > 0 else q[::-1]))
    c.v[i0:] = [xf @ v for v in c.v[i0:]]
    if lod < 2:
        for k in range(8):
            a = 2 * math.pi * k / 8
            cyl(c, (0.25 * math.cos(a), 0, zc + 0.25 * math.sin(a)), (R * math.cos(a), 0, zc + R * math.sin(a)), 0.035, 0.035, 4, False)
        cyl(c, (0, -0.04, zc), (0, 0.04, zc), 0.26, 0.26, S(lod, 16), False)
    return m.out()


def p_bed_pallet(spec, lod):
    """Paillasse de dortoir (n° 208), 2 x 0,9 m : cadre bas de planches, matelas de toile
    bourré de paille, couverture repliée."""
    m = M()
    d = m.p("Wood_Plank")
    box(d, (-1.0, -0.45, 0.1), (1.0, 0.45, 0.2))
    for x in (-0.95, 0.95):
        for y in (-0.4, 0.4):
            box(d, (x - 0.04, y - 0.04, 0), (x + 0.04, y + 0.04, 0.1))
    box(m.p("Canvas"), (-0.96, -0.41, 0.2), (0.96, 0.41, 0.32))
    if lod < 2:
        box(m.p("Cloth_Ochre"), (0.2, -0.43, 0.32), (0.9, 0.43, 0.38))
        box(m.p("Canvas"), (-0.92, -0.3, 0.32), (-0.6, 0.3, 0.42))   # traversin
    return m.out()


def p_earthwork_plank(spec, lod):
    """Levée de terre étayée de planches (n° 209), module 6 m : talus de terre, parement
    de planches verticales tenu par des pieux, côté défenseur en pente douce."""
    m = M()
    e = m.p("Earth")
    i0 = len(e.v)
    prof = [(-0.35, 0.0), (-0.35, 1.6), (0.3, 1.7), (2.2, 0.0)]
    for y0, y1 in ((-3.0, 3.0),):
        for k in range(len(prof) - 1):
            (a, za), (b, zb) = prof[k], prof[k + 1]
            _quad(e, (y0, a, za), (y1, a, za), (y1, b, zb), (y0, b, zb))
        for x, sg in ((-3.0, 1), (3.0, -1)):
            pts = [Vector((x, a, z)) for a, z in prof]
            i = len(e.v)
            e.v += pts
            e.f.append(tuple(i + j for j in (range(4) if sg < 0 else reversed(range(4)))))
            e.uv.append([(0, 0), (0, 1), (1, 1), (1, 0)])
            e.cn.append(None)
    _jitter(e, i0, 0.04, spec["seed"] % 7)
    for k in range(i0, len(e.v)):
        e.v[k] = Vector((e.v[k].x, e.v[k].y, max(e.v[k].z, 0.0)))
    w = m.p("Wood_Weathered")
    nb = {0: 24, 1: 12, 2: 4}[lod]
    rng = random.Random(spec["seed"])
    for k in range(nb):
        x0 = -3.0 + 6.0 * k / nb
        box(w, (x0 + 0.01, -0.45, 0), (x0 + 6.0 / nb - 0.01, -0.36, 1.7 + rng.uniform(-0.1, 0.1)))
    for x in (-2.8, -1.4, 0.0, 1.4, 2.8):
        cyl(m.p("Wood_Dark"), (x, -0.52, 0), (x, -0.52, 2.0), 0.07, 0.06, S(lod, 6))
    return m.out()


# ======================================================================= Tome 9
def p_gear_large(spec, lod):
    """Grand engrenage de bois cerclé de fer sur chevalet (n° 210), Ø 2,6 m : roue dentée
    debout, axe, deux montants en A, pignon de renvoi."""
    m = M()
    d, i = m.p("Wood_Dark"), m.p("Iron")
    R, zc = 1.15, 1.45
    n = S(lod, 24)
    cyl(d, (0, -0.12, zc), (0, 0.12, zc), R, R, n)
    cyl(i, (0, -0.13, zc), (0, 0.13, zc), R + 0.02, R + 0.02, n, cap=False)
    teeth = {0: 20, 1: 12, 2: 0}[lod]
    for k in range(teeth):
        a = 2 * math.pi * k / teeth
        xf = Matrix.Translation((0, 0, zc)) @ Matrix.Rotation(-a, 4, "Y")
        box(d, (R - 0.02, -0.1, -0.07), (R + 0.16, 0.1, 0.07), xf=xf)
    cyl(i, (0, -0.45, zc), (0, 0.45, zc), 0.08, 0.08, S(lod, 8))
    for y in (-0.38, 0.38):
        for sx in (-1, 1):
            cyl(d, (sx * 0.8, y, 0), (0, y, zc + 0.1), 0.06, 0.06, S(lod, 6))
        box(d, (-0.9, y - 0.06, 0), (0.9, y + 0.06, 0.12))
    if lod < 2:
        cyl(d, (1.55, -0.1, 0.7), (1.55, 0.1, 0.7), 0.35, 0.35, S(lod, 12))
        box(d, (1.4, -0.3, 0), (1.7, 0.3, 0.4))
    return m.out()


def p_crane_wood(spec, lod):
    """Grue de chantier en bois (n° 211), H 6,5 m : mât sur croix de base, bras incliné
    haubané, poulie, corde et crochet, contrepoids de pierres."""
    m = M()
    d = m.p("Wood_Dark")
    for a in (0, math.pi / 2):
        box(d, (-1.4, -0.12, 0), (1.4, 0.12, 0.25), xf=Matrix.Rotation(a, 4, "Z"))
    cyl(d, (0, 0, 0), (0, 0, 6.0), 0.16, 0.13, S(lod, 8))
    for k in range(4):
        a = math.pi / 2 * k + math.pi / 4
        cyl(d, (1.1 * math.cos(a), 1.1 * math.sin(a), 0.2), (0, 0, 2.2), 0.06, 0.06, S(lod, 6), False)
    tip = Vector((3.8, 0, 6.4))
    cyl(d, (0, 0, 4.2), tip, 0.1, 0.08, S(lod, 6))
    cyl(d, (0, 0, 6.0), (-1.4, 0, 5.4), 0.08, 0.08, S(lod, 6))
    box(m.p("Rock_Grey"), (-1.8, -0.35, 4.9), (-1.1, 0.35, 5.5))
    r = m.p("Rope")
    cyl(r, (0, 0, 6.0), tip, 0.015, 0.015, 4, False)
    cyl(r, tip, (3.8, 0, 2.6), 0.015, 0.015, 4, False)
    if lod < 2:
        cyl(m.p("Iron"), (3.8, -0.08, 6.3), (3.8, 0.08, 6.3), 0.14, 0.14, S(lod, 10))
        API["tube"](m.p("Iron"), [Vector((3.8, 0, 2.6)), Vector((3.8, 0, 2.35)), Vector((3.95, 0, 2.3)), Vector((4.0, 0, 2.42))], [0.025] * 4, 5, 0.5)
    return m.out()


# ====================================================================== Tome 10
def p_armillary_sphere(spec, lod):
    """Sphère armillaire d'astrologue sur pied (n° 212), H 2,2 m : trépied, colonne,
    anneaux de laiton (méridien, équateur, écliptique), globe central."""
    m = M()
    b, d = m.p("Brass"), m.p("Wood_Dark")
    for k in range(3):
        a = 2 * math.pi * k / 3
        cyl(d, (0.55 * math.cos(a), 0.55 * math.sin(a), 0), (0, 0, 0.6), 0.04, 0.035, S(lod, 6))
    cyl(d, (0, 0, 0.55), (0, 0, 1.2), 0.06, 0.05, S(lod, 8))
    zc, R = 1.65, 0.5
    n = {0: 24, 1: 14, 2: 6}[lod]
    for ax, tilt in (("X", math.pi / 2), ("Y", math.pi / 2), ("X", math.radians(23))):
        if lod == 2 and tilt != math.pi / 2:
            continue
        pts = [Vector((R * math.cos(2 * math.pi * k / n), R * math.sin(2 * math.pi * k / n), 0)) for k in range(n + 1)]
        xf = Matrix.Translation((0, 0, zc)) @ Matrix.Rotation(tilt, 4, ax)
        API["tube"](b, [xf @ p for p in pts], [0.02] * (n + 1), 4 if lod < 2 else 3, 0.5)
    pts = [Vector((R * math.cos(2 * math.pi * k / n), R * math.sin(2 * math.pi * k / n), zc)) for k in range(n + 1)]
    API["tube"](b, pts, [0.025] * (n + 1), 4 if lod < 2 else 3, 0.5)
    if lod < 2:
        lathe_at(m.p("Wood_Painted"), 0, 0, [(0.001, zc - 0.16), (0.12, zc - 0.11), (0.16, zc), (0.12, zc + 0.11), (0.001, zc + 0.16)], S(lod, 12))
        cyl(b, (0, 0, zc - R - 0.05), (0, 0, zc + R + 0.06), 0.012, 0.012, 4)
    cyl(b, (0, 0, 1.15), (0, 0, zc - R), 0.03, 0.03, 6)
    return m.out()


def p_battering_ram(spec, lod):
    """Bélier de siège couvert sur roues (n° 213), 6 x 2,6 x 3 m : châssis, quatre roues,
    toit de planches à deux pans tendu de peaux, tronc ferré suspendu à des chaînes."""
    m = M()
    d = m.p("Wood_Dark")
    for y in (-1.0, 1.0):
        box(d, (-2.8, y - 0.12, 0.6), (2.8, y + 0.12, 0.85))
        for x in (-2.7, -0.9, 0.9, 2.7):
            box(d, (x - 0.1, y - 0.1, 0.85), (x + 0.1, y + 0.1, 2.3))
        box(d, (-2.8, y - 0.1, 2.2), (2.8, y + 0.1, 2.4))
    for x in (-2.0, 2.0):
        for y in (-1.25, 1.25):
            wheel(m, (x, y, 0.55), 0.55, 0.18, lod, 6, axis="y")
    hide = m.p("Leather")
    for sg in (-1, 1):
        q = [(-3.0, sg * 1.3, 2.3), (3.0, sg * 1.3, 2.3), (3.0, 0, 3.0), (-3.0, 0, 3.0)]
        _quad(hide, *(q if sg < 0 else q[::-1]))
    cyl(m.p("Bark_Broad"), (-3.0, 0, 1.5), (3.3, 0, 1.5), 0.25, 0.22, S(lod, 10))
    cyl(m.p("Iron"), (3.3, 0, 1.5), (3.7, 0, 1.5), 0.26, 0.05, S(lod, 8))
    if lod < 2:
        for x in (-1.5, 1.5):
            cyl(m.p("Iron"), (x, 0, 1.75), (x, 0, 2.3), 0.025, 0.025, 4)
    return m.out()


# ================================================ Camp de l'Oracle (23/11/2026)
def p_tent_pilgrim(spec, lod):
    """Tente de pèlerin à deux pans (retour propriétaire du 23/11/2026 : « océan de
    tentes » du Camp de l'Oracle). Faîtage selon X, entrée à l'extrémité -X (rabat
    relevé), pignon arrière fermé, mâts aux deux bouts, haubans et piquets au LOD0.
    Variantes : _1 toile écrue, _2 toile rapiécée (pièces ocre), _3 peaux tannées,
    _4 toile rouge sombre, _5 toile bleu-gris (25/11/2026), Tent_Pilgrim_Long_1 tente
    longue de famille."""
    m = M()
    sid = spec["id"]
    long_ = "Long" in sid
    L, W, H = (5.0, 2.8, 2.3) if long_ else {"1": (3.0, 2.2, 1.8), "2": (3.2, 2.3, 1.85), "3": (2.6, 2.0, 1.6),
                                             "4": (3.0, 2.2, 1.8), "5": (3.4, 2.4, 1.9)}[sid[-1]]
    # 25/11/2026 : toiles de couleur (T2-P045-C1, T3-P005-C1) : _4 rouge sombre, _5 bleu-gris.
    mat = "Canvas"
    if not long_:
        mat = {"3": "Leather", "4": "Cloth_Red", "5": "Cloth_Blue"}.get(sid[-1], "Canvas")
    c = m.p(mat)
    hx, hw = L / 2, W / 2
    # deux pans (légèrement débordants)
    _quad(c, (-hx, -hw, 0.05), (hx, -hw, 0.05), (hx, 0, H), (-hx, 0, H))
    _quad(c, (hx, hw, 0.05), (-hx, hw, 0.05), (-hx, 0, H), (hx, 0, H))
    # pignon arrière fermé (+X)
    i = len(c.v)
    c.v += [Vector((hx, -hw, 0.05)), Vector((hx, hw, 0.05)), Vector((hx, 0, H))]
    c.f.append((i, i + 1, i + 2))
    c.uv.append([(0, 0), (1, 0), (0.5, 1)])
    c.cn.append(None)
    # entrée (-X) : moitié gauche fermée, moitié droite relevée sur le pan
    i = len(c.v)
    c.v += [Vector((-hx, 0, H)), Vector((-hx, -hw, 0.05)), Vector((-hx, -hw * 0.15, 0.05))]
    c.f.append((i, i + 1, i + 2))
    c.uv.append([(0.5, 1), (0, 0), (0.42, 0)])
    c.cn.append(None)
    if lod < 2:
        i = len(c.v)   # rabat roulé contre le pan +Y
        c.v += [Vector((-hx, 0, H)), Vector((-hx - 0.25, hw * 0.9, 0.35)), Vector((-hx - 0.05, hw * 0.55, 0.25))]
        c.f.append((i, i + 1, i + 2))
        c.uv.append([(0.5, 1), (1, 0), (0.7, 0)])
        c.cn.append(None)
    if sid.endswith("_2") or long_:
        pt = m.p("Cloth_Ochre")
        rng = random.Random(spec["seed"])
        for k in range(3 if lod == 0 else (1 if lod == 1 else 0)):
            x0 = rng.uniform(-hx + 0.3, hx - 0.9)
            t0 = rng.uniform(0.15, 0.6)
            for side in (-1, 1):
                if rng.random() < 0.5:
                    continue
                a = Vector((x0, side * hw * (1 - t0), 0.05 + H * t0))
                b = Vector((x0 + 0.6, side * hw * (1 - t0), 0.05 + H * t0))
                t1 = t0 + 0.2
                cc = Vector((x0 + 0.6, side * hw * (1 - t1), 0.05 + H * t1))
                d = Vector((x0, side * hw * (1 - t1), 0.05 + H * t1))
                off = Vector((0, side * 0.012, 0.012))
                q = [a + off, b + off, cc + off, d + off]
                _quad(pt, *(q if side < 0 else [q[1], q[0], q[3], q[2]]))
    w = m.p("Wood_Dark")
    for x in (-hx - 0.02, hx + 0.02):
        cyl(w, (x, 0, 0), (x, 0, H + 0.25), 0.035, 0.03, S(lod, 5))
    if long_:
        cyl(w, (0, 0, 0), (0, 0, H + 0.05), 0.035, 0.03, S(lod, 5))
    if lod == 0:
        r = m.p("Rope")
        for x in (-hx - 0.02, hx + 0.02):
            g = Vector((x + (0.9 if x > 0 else -0.9), 0, 0))
            cyl(r, (x, 0, H + 0.2), tuple(g), 0.01, 0.01, 4, False)
            cyl(w, tuple(g), tuple(g + Vector((0, 0, 0.25))), 0.025, 0.02, 4)
        for x in (-hx * 0.6, hx * 0.6):
            for side in (-1, 1):
                cyl(w, (x, side * (hw + 0.25), 0), (x, side * (hw + 0.25), 0.2), 0.02, 0.015, 4)
    # Retour du propriétaire du 25/11/2026 (« les tentes sont trop petites par rapport au
    # joueur », 1,78 m) : agrandissement uniforme ×1,5 (×1,4 pour la tente longue), comme
    # les tentes de T2-P045 où les pèlerins se tiennent debout à l'entrée.
    k = 1.4 if long_ else 1.5
    for part in m.parts.values():
        part.v = [v * k for v in part.v]
    return m.out()


# ================================================ Camp de l'Oracle, amélioration (25/11/2026)
# Lecture : T1-P003..005 et T3-P005..007 (salle de l'Oracle), T2-P044..046 (tumulus,
# escalier, grande porte). Décisions du propriétaire (25/11/2026) : rocher en cristal
# bleu, porte réinterprétée (emblème abstrait, pas de visage), brume figée lumineuse
# sans figure de l'Oracle.
def _prism(part, base, sides_xy, h, tip, lean, uv=0.15, tip_part=None):
    """Prisme de cristal : polygone de base (liste de (x, y) relatifs à base), pointe
    oblique au sommet (tip : décalage (x, y) de la pointe), inclinaison lean (x, y) par
    mètre de hauteur. Faces planes (rendu à facettes). tip_part (option) : matériau de la
    pyramide du sommet (pointe lumineuse des amas de l'Oracle), le fût restant dans part."""
    b = Vector(base)
    n = len(sides_xy)
    lo = [b + Vector((x, y, 0)) for x, y in sides_xy]
    mid = [b + Vector((x * 0.92 + lean[0] * h * 0.7, y * 0.92 + lean[1] * h * 0.7, h * 0.72)) for x, y in sides_xy]
    top = b + Vector((tip[0] + lean[0] * h, tip[1] + lean[1] * h, h))
    for k in range(n):
        k2 = (k + 1) % n
        e = (lo[k2] - lo[k]).length
        _quad(part, lo[k], lo[k2], mid[k2], mid[k], ((0, 0), (e * uv, 0), (e * uv, h * 0.72 * uv), (0, h * 0.72 * uv)))
        tp = tip_part if tip_part is not None else part
        i = len(tp.v)
        tp.v += [mid[k], mid[k2], top]
        tp.f.append((i, i + 1, i + 2))
        tp.uv.append([(0, 0), (e * uv, 0), (e * uv * 0.5, h * 0.28 * uv)])
        tp.cn.append(None)
    part.smooth = False
    if tip_part is not None:
        tip_part.smooth = False


def _poly(rng, r, n):
    """Polygone irrégulier convexe de n côtés, rayon moyen r."""
    a0 = rng.uniform(0, 2 * math.pi)
    return [(r * rng.uniform(0.75, 1.1) * math.cos(a0 + 2 * math.pi * k / n),
             r * rng.uniform(0.75, 1.1) * math.sin(a0 + 2 * math.pi * k / n)) for k in range(n)]


def p_oracle_crystal_slab(spec, lod):
    """Dalle de cristal géante du rocher de l'Oracle (T2-P044-C1, T3-P006-C1) : un grand
    prisme penché et deux à quatre prismes plus petits accolés ; quelques veines
    lumineuses (Crystal_Glow, émissif) sur le grand prisme au LOD0/LOD1. Mis à la cote
    par normalize_dims (hauteur et largeur du registre)."""
    m = M()
    rng = random.Random(spec["seed"])
    c = m.p("Crystal_Blue")
    sides = 6 if lod < 2 else 5
    _prism(c, (0, 0, 0), _poly(rng, 1.0, sides), 6.0, (rng.uniform(-0.3, 0.3), rng.uniform(-0.3, 0.3)),
           (rng.uniform(-0.05, 0.05), rng.uniform(-0.05, 0.05)), 0.4)
    extra = {0: 4, 1: 3, 2: 2}[lod]
    for k in range(extra):
        a = rng.uniform(0, 2 * math.pi)
        d = rng.uniform(0.8, 1.3)
        _prism(c, (d * math.cos(a), d * math.sin(a), 0), _poly(rng, rng.uniform(0.35, 0.6), 5),
               rng.uniform(2.0, 4.0), (0, 0), (math.cos(a) * rng.uniform(0.05, 0.15), math.sin(a) * rng.uniform(0.05, 0.15)), 0.4)
    if lod < 2:
        g = m.p("Crystal_Glow")
        for k in range(3 if lod == 0 else 1):
            z0, z1 = rng.uniform(0.5, 2.0), rng.uniform(3.5, 5.0)
            a = rng.uniform(0, 2 * math.pi)
            r0 = 1.02
            p0 = Vector((r0 * math.cos(a), r0 * math.sin(a), z0))
            p1 = Vector((r0 * 0.93 * math.cos(a + 0.2), r0 * 0.93 * math.sin(a + 0.2), z1))
            t = Vector((-math.sin(a), math.cos(a), 0)) * 0.06
            _quad(g, p0 - t, p0 + t, p1 + t, p1 - t)
    return m.out()


def p_oracle_crystal_cluster(spec, lod):
    """Amas de cristaux de la salle de l'Oracle (T3-P006-C1, T3-P007-C1) : 7 à 11
    prismes rayonnants depuis la base, pointes lumineuses (Crystal_Tip, émissif doux).
    04/12/2026 (retour du propriétaire, capture en jeu) : la pointe lumineuse EST la
    pyramide du sommet de chaque prisme. Avant, un bloc Crystal_Glow était posé sur la
    pointe (sa base sur le sommet) : cubes blancs qui semblaient flotter.
    05/12/2026 : chaque cristal entier (fût et pointe) dans un seul matériau bleu clair
    (Crystal_Tip) ; le fût en Crystal_Blue, plus sombre, tranchait avec la pointe."""
    m = M()
    rng = random.Random(spec["seed"])
    c = g = m.p("Crystal_Tip")
    n = {0: 11, 1: 7, 2: 4}[lod]
    for k in range(n):
        a = 2 * math.pi * k / n + rng.uniform(-0.2, 0.2)
        tilt = rng.uniform(0.05, 0.45) if k else 0.0
        h = rng.uniform(1.6, 3.0) if k else 3.4
        r = rng.uniform(0.22, 0.4) if k else 0.5
        base = (math.cos(a) * 0.35 * (k > 0), math.sin(a) * 0.35 * (k > 0), 0)
        pts = _poly(rng, r, 6 if lod == 0 else 5)
        _prism(c, base, pts, h * 0.85, (0, 0), (math.cos(a) * tilt, math.sin(a) * tilt), 0.6,
               tip_part=g)
    return m.out()


def p_oracle_door_grand(spec, lod):
    """Grande porte de l'Oracle (T2-P046-C1, réinterprétée) : encadrement de pierre
    sculptée, deux vantaux peints (Door_Oracle : phases de lune, rosace au cœur sombre,
    glyphes inventés). Face avant vers +Y. Cote : 10 x 14,5 x 1,2 m.
    12/12/2026 (décision du propriétaire, cycle lunaire des huit portes) : le croissant
    lumineux, identique partout, est retiré. Avec spec["phase"] (0..7), la porte porte sa
    phase de lune au cœur de la rosace (Oracle_Door_Grand_Phase_<p>) ; sans phase, porte
    neutre (Oracle_Door_Grand). Chaque phase existe aussi ouverte (Oracle_Gate_Grand_Open_
    Phase_<p>) : modèles réutilisables pour l'entrée des raids. Collision : catalogue de
    pièces (game/data/collision/building_pieces.json), une entrée par nom."""
    m = M()
    st, dr = m.p("Stone_Oracle"), m.p("Door_Oracle")
    W, H, D = 10.0, 14.5, 1.2
    # jambages et linteau (pierre)
    box(st, (-W / 2, -D / 2, 0), (-W / 2 + 1.0, D / 2, H - 1.4), 0.25)
    box(st, (W / 2 - 1.0, -D / 2, 0), (W / 2, D / 2, H - 1.4), 0.25)
    box(st, (-W / 2 - 0.3, -D / 2 - 0.1, H - 1.4), (W / 2 + 0.3, D / 2 + 0.1, H), 0.25)
    if lod < 2:
        box(st, (-W / 2 - 0.4, -D / 2 - 0.15, 0), (W / 2 + 0.4, D / 2 + 0.15, 0.5), 0.25)   # seuil
        box(st, (-1.2, D / 2, H - 1.2), (1.2, D / 2 + 0.25, H - 0.2), 0.25)                   # clé
    # vantaux (recul de 0,3 m), joint central
    x0, x1, z0, z1, y = -W / 2 + 1.0, W / 2 - 1.0, 0.5 if lod < 2 else 0.0, H - 1.4, D / 2 - 0.3
    gap = 0.03
    _quad(dr, (x0, y, z0), (-gap, y, z0), (-gap, y, z1), (x0, y, z1), ((0, 0), (0.5, 0), (0.5, 1), (0, 1)))
    _quad(dr, (gap, y, z0), (x1, y, z0), (x1, y, z1), (gap, y, z1), ((0.5, 0), (1, 0), (1, 1), (0.5, 1)))
    box(st, (x0, -D / 2, z0), (x1, y - 0.02, z1), 0.25)   # âme des vantaux (dos)
    if "phase" in spec:   # médaillon de phase au cœur de la rosace (v = 0,45 de la texture)
        _moon_medallion(m, int(spec["phase"]), (0.0, y, z0 + (z1 - z0) * ORACLE_ROSACE_V), (0.0, 1.0, 0.0), lod)
    return m.out()


# Cycle lunaire des huit portes de l'Oracle (décision du propriétaire du 12/12/2026).
# Phase p (0..7) : 0 nouvelle lune, 1 premier croissant, 2 premier quartier, 3 gibbeuse
# croissante, 4 pleine lune, 5 gibbeuse décroissante, 6 dernier quartier, 7 dernier
# croissant (les 8 phases astronomiques du cycle moteur, LunarCalendar.h). Répartition
# autour du rocher (Oracle.cpp, OracleMoonPhase) : N 0, NE 1, E 2, SE 3, S 4, SO 5, O 6, NO 7.
# Chaque phase existe en porte fermée (Oracle_Door_Grand_Phase_<p>) et ouverte
# (Oracle_Gate_Grand_Open_Phase_<p>), pour l'Oracle et l'entrée des raids.
ORACLE_MOON_R = 8.0 * 0.17          # rayon du médaillon (m) = rayon de l'ancien croissant
ORACLE_ROSACE_V = 0.45              # hauteur relative du cœur de la rosace sur les vantaux


def _quad_facing(part, pts, normal, uvs=((0, 0), (1, 0), (1, 1), (0, 1))):
    """Quadrilatère pts[0..3] orienté pour que sa face visible regarde \p normal (l'ordre
    des sommets est inversé au besoin, UV comprises)."""
    a, b, d = Vector(pts[0]), Vector(pts[1]), Vector(pts[3])
    if (b - a).cross(d - a).dot(normal) < 0:
        pts, uvs = list(reversed(pts)), list(reversed(uvs))
    _quad(part, pts[0], pts[1], pts[2], pts[3], uvs)


def _moon_lit_span(phase, wt):
    """Partie éclairée d'une corde du disque lunaire : (s0, s1) en abscisse « droite du
    spectateur », pour une demi-corde de longueur \p wt. Croissante (1-4) : éclairée à
    droite, du terminateur (wt·cos θ) au limbe ; décroissante (5-7) : symétrique, à gauche.
    Phase 0 : (0, 0) (rien d'éclairé : disque noir)."""
    if phase == 0:
        return 0.0, 0.0
    if phase <= 4:
        th = 2.0 * math.pi * phase / 8.0
        return wt * math.cos(th), wt
    th = 2.0 * math.pi * (8 - phase) / 8.0
    return -wt, -wt * math.cos(th)


def _moon_medallion(m, phase, center, normal, lod, R=ORACLE_MOON_R):
    """Médaillon de phase lunaire collé sur une face d'axe \p normal (vecteur unitaire
    horizontal), centré en \p center (Vector, m). Deux couches :
      - fond : disque sombre (texture Door_Oracle, cœur de la rosace) à 4 cm de la face :
        la partie non éclairée de la lune (« lune cendrée ») ;
      - relief lumineux (Crystal_Glow, émissif) à 7 cm : la partie éclairée de la phase,
        découpée en bandes horizontales serrées aux pôles ; nouvelle lune : aucun relief,
        disque entièrement noir (décision du propriétaire du 12/12/2026 : pas de halo).
    « Droite du spectateur » = haut × normale (vérifié en jeu sur l'ancien croissant :
    face +Y, droite = -X). Le disque complet donne au médaillon une boîte centrée."""
    up = Vector((0.0, 0.0, 1.0))
    nrm = Vector(normal).normalized()
    right = up.cross(nrm).normalized()
    c = Vector(center)

    def P(s, t, d):
        return c + right * s + up * t + nrm * d

    # fond sombre : éventail de triangles, UV au cœur de la rosace (rayon 0,17 en u)
    dark = m.p("Door_Oracle")
    seg = S(lod, 28)
    for k in range(seg):
        a0, a1 = 2 * math.pi * k / seg, 2 * math.pi * (k + 1) / seg
        pa = (R * math.cos(a0), R * math.sin(a0))
        pb = (R * math.cos(a1), R * math.sin(a1))
        uv = lambda q: (0.5 + 0.17 * q[0] / R, ORACLE_ROSACE_V + 0.17 * q[1] / R * (8.0 / 12.6))
        tri = [P(0, 0, 0.04), P(pa[0], pa[1], 0.04), P(pb[0], pb[1], 0.04)]
        uvs = [uv((0, 0)), uv(pa), uv(pb)]
        if (tri[1] - tri[0]).cross(tri[2] - tri[0]).dot(nrm) < 0:
            tri, uvs = [tri[0], tri[2], tri[1]], [uvs[0], uvs[2], uvs[1]]
        _tri(dark, tri[0], tri[1], tri[2], uvs)
    if phase == 0:
        return   # nouvelle lune : disque noir seul, sans halo lumineux
    g = m.p("Crystal_Glow")
    n = S(lod, 18)
    ts = [-R * math.cos(math.pi * i / n) for i in range(n + 1)]
    for i in range(n):
        t0, t1 = ts[i], ts[i + 1]
        w0 = math.sqrt(max(0.0, R * R - t0 * t0))
        w1 = math.sqrt(max(0.0, R * R - t1 * t1))
        a0, b0 = _moon_lit_span(phase, w0)
        a1, b1 = _moon_lit_span(phase, w1)
        if max(b0 - a0, b1 - a1) < 1e-4:
            continue
        q = [P(a0, t0, 0.07), P(b0, t0, 0.07), P(b1, t1, 0.07), P(a1, t1, 0.07)]
        _quad_facing(g, q, nrm)


def p_oracle_gate_grand_open(spec, lod):
    """Grande porte de l'Oracle OUVERTE (décision du propriétaire du 09/12/2026 : la
    porte sud-ouest mène à la salle de l'Oracle, qui n'est ni une quête ni un raid —
    on la franchit à pied). Même encadrement que Oracle_Door_Grand (jambages, linteau,
    clé), seuil bas franchissable, deux vantaux peints rabattus à 90° vers l'intérieur
    (-Y), face peinte tournée vers le passage. Baie libre : 8 x 12,6 m.
    Le nom ne contient pas « door » : le client n'en fait pas un passage par son nom,
    la collision vient du catalogue de pièces (jambages et vantaux seuls).
    12/12/2026 : avec spec["phase"] (Oracle_Gate_Grand_Open_Phase_<p>), la phase de lune
    est sur la face peinte de chaque vantail rabattu ; sans phase, porte ouverte neutre.
    Cote : 10,6 x 14,5 m, 4,6 m de profondeur vantaux compris. Face avant vers +Y."""
    m = M()
    st, dr = m.p("Stone_Oracle"), m.p("Door_Oracle")
    W, H, D = 10.0, 14.5, 1.2
    # jambages et linteau (pierre) : mêmes cotes que la porte fermée
    box(st, (-W / 2, -D / 2, 0), (-W / 2 + 1.0, D / 2, H - 1.4), 0.25)
    box(st, (W / 2 - 1.0, -D / 2, 0), (W / 2, D / 2, H - 1.4), 0.25)
    box(st, (-W / 2 - 0.3, -D / 2 - 0.1, H - 1.4), (W / 2 + 0.3, D / 2 + 0.1, H), 0.25)
    if lod < 2:
        box(st, (-W / 2 - 0.4, -D / 2 - 0.15, 0), (W / 2 + 0.4, D / 2 + 0.15, 0.12), 0.25)  # seuil bas
        box(st, (-1.2, D / 2, H - 1.2), (1.2, D / 2 + 0.25, H - 0.2), 0.25)                   # clé
    # vantaux rabattus : charnière au nu intérieur des jambages, 4 m vers -Y
    x1, z0, z1 = W / 2 - 1.0, 0.12 if lod < 2 else 0.0, H - 1.4
    y0, y1, t = -D / 2, -D / 2 - 4.0, 0.3
    for side in (-1.0, 1.0):
        xf = side * (x1 - 0.02)          # face peinte, vers le passage
        xb = side * (x1 + t)             # dos du vantail, contre la paroi
        hinge0, free0, free1, hinge1 = (xf, y0, z0), (xf, y1, z0), (xf, y1, z1), (xf, y0, z1)
        if side < 0:   # normale +X : moitié gauche de la texture, charnière en u = 0
            _quad(dr, free0, hinge0, hinge1, free1, ((0.5, 0), (0, 0), (0, 1), (0.5, 1)))
        else:          # normale -X : moitié droite de la texture, charnière en u = 1
            _quad(dr, hinge0, free0, free1, hinge1, ((1, 0), (0.5, 0), (0.5, 1), (1, 1)))
        box(st, (min(side * x1, xb), y1, z0), (max(side * x1, xb), y0, z1), 0.25)   # âme du vantail (dos et chants)
        # 12/12/2026 (Q2 b) : phase de lune sur la face peinte de chaque vantail rabattu, à
        # mi-largeur et à la hauteur du cœur de la rosace des portes fermées (6,17 m).
        if "phase" in spec:
            cz = 0.5 + (H - 1.4 - 0.5) * ORACLE_ROSACE_V
            _moon_medallion(m, int(spec["phase"]), (xf, (y0 + y1) / 2, cz), (-side, 0.0, 0.0), lod)
    return m.out()


def p_oracle_door_podium(spec, lod):
    """Socle de brique rouge sombre de la grande porte (T2-P046-C1) : plateau de
    18 x 12 m, 1,2 m de haut, dalle de pierre sculptée, trois marches à l'avant (+Y)."""
    m = M()
    br, st = m.p("Brick_Oracle"), m.p("Stone_Oracle")
    W, Dp, H = 18.0, 12.0, 1.2
    box(br, (-W / 2, -Dp / 2, 0), (W / 2, Dp / 2 - 1.5, H - 0.15), 0.3)
    box(st, (-W / 2 - 0.1, -Dp / 2 - 0.1, H - 0.15), (W / 2 + 0.1, Dp / 2 - 1.4, H), 0.2)
    steps = 3 if lod < 2 else 1
    for k in range(steps):
        z = H * (steps - k) / (steps + 1) if steps > 1 else H * 0.5
        y0 = Dp / 2 - 1.5 + k * 0.5 if steps > 1 else Dp / 2 - 1.5
        box(br, (-W / 2 + 2.0, y0, 0), (W / 2 - 2.0, y0 + 0.5 if steps > 1 else Dp / 2, z), 0.3)
    return m.out()


def p_oracle_hall_column(spec, lod):
    """Colonne sculptée de la salle de l'Oracle (T1-P003-C1, T3-P007-C1) : base
    carrée, fût annelé (bagues tous les 5 m), chapiteau évasé. Cote : 3,6 x 40 m."""
    m = M()
    st = m.p("Stone_Oracle")
    H = 40.0
    sides = S(lod, 16)
    box(st, (-1.8, -1.8, 0), (1.8, 1.8, 1.2), 0.3)
    cyl(st, (0, 0, 1.2), (0, 0, H - 3.0), 1.3, 1.15, sides, True, 0.08)
    cyl(st, (0, 0, H - 3.0), (0, 0, H - 0.8), 1.15, 1.75, sides, False, 0.08)
    box(st, (-1.8, -1.8, H - 0.8), (1.8, 1.8, H), 0.3)
    if lod < 2:
        for k in range(1, 8):
            z = 1.2 + k * 5.0
            if z > H - 3.5:
                break
            cyl(st, (0, 0, z - 0.25), (0, 0, z + 0.25), 1.42, 1.42, sides, False, 0.1)
    return m.out()


def p_oracle_hall_wall(spec, lod):
    """Panneau de paroi sculpté de la salle (T1-P003-C1) : arc de 18 m (rayon 44,5 m,
    face concave vers +Y = vers le centre), 40 m de haut, trois rangs de niches en
    plein cintre au LOD0/LOD1. Dos rocheux (Crystal_Blue)."""
    m = M()
    st, back = m.p("Stone_Oracle"), m.p("Crystal_Blue")
    W, H, R, T = 18.0, 40.0, 44.5, 2.5
    n = {0: 8, 1: 5, 2: 3}[lod]
    half = math.asin(W / 2 / R)
    def at(a, r, z):
        # centre de l'arc en (0, R) : le panneau est concave vers +Y
        return Vector((r * math.sin(a), R - r * math.cos(a), z))
    for k in range(n):
        a0 = -half + 2 * half * k / n
        a1 = -half + 2 * half * (k + 1) / n
        u0, u1 = k / n * W * 0.1, (k + 1) / n * W * 0.1
        _quad(st, at(a0, R, 0), at(a1, R, 0), at(a1, R, H), at(a0, R, H), ((u0, 0), (u1, 0), (u1, H * 0.1), (u0, H * 0.1)))
        _quad(back, at(a1, R + T, 0), at(a0, R + T, 0), at(a0, R + T, H), at(a1, R + T, H))
        _quad(st, at(a0, R, H), at(a1, R, H), at(a1, R + T, H), at(a0, R + T, H))
    for a in (-half, half):
        sgn = 1 if a > 0 else -1
        q = [at(a, R, 0), at(a, R + T, 0), at(a, R + T, H), at(a, R, H)]
        _quad(st, *(q if sgn > 0 else [q[1], q[0], q[3], q[2]]))
    if lod < 2:
        # niches : cadres en saillie (montants, arc) sur la face avant
        for row in range(3):
            zb = 4.0 + row * 12.0
            for col in (-1, 0, 1):
                a = col * half * 0.62
                c = at(a, R - 0.3, 0)
                tang = Vector((math.cos(a), math.sin(a), 0))
                for side in (-1, 1):
                    p0 = c + tang * (side * 1.8)
                    box(st, (p0.x - 0.3, p0.y - 0.3, zb), (p0.x + 0.3, p0.y + 0.3, zb + 7.0), 0.3)
                segs = S(lod, 8)
                for s in range(segs):
                    t0 = math.pi * s / segs
                    t1 = math.pi * (s + 1) / segs
                    pa = c + tang * (-1.8 * math.cos(t0)) + Vector((0, 0, zb + 7.0 + 1.8 * math.sin(t0)))
                    pb = c + tang * (-1.8 * math.cos(t1)) + Vector((0, 0, zb + 7.0 + 1.8 * math.sin(t1)))
                    cyl(st, tuple(pa), tuple(pb), 0.3, 0.3, 4, False)
    return m.out()


# Dais de la salle de l'Oracle (playtest ORA-17, 13/12/2026, BD-T1 p.3 cases 1-2) : disque de
# 100 m quasiment au ras du dallage, percé d'un grand trou central d'où monte une fumée.
# Construit en 24 SECTEURS identiques de 15° (une instance par secteur, tournée par le
# générateur) : la collision marchable du catalogue (building_pieces.json) est faite de
# boîtes du repère de la pièce, sans rotation propre ; un secteur en porte quatre.
DAIS_R_HOLE = 10.0      # trou central (rayon, m)
DAIS_R_RIM = 11.2       # margelle sombre autour du trou
DAIS_R_GLOW = 42.0      # disque lumineux gravé (jusqu'à ce rayon)
DAIS_R_BAND = 46.0      # limite des deux rangs de dalles de la couronne
DAIS_R_OUT = 50.0       # bord du dais (le bassin de la salle a le même rayon)
DAIS_PIT = 60.25        # puits : du dessus du dais au fond (0,25 + 60 m ; ORA-32 : chute mortelle)
DAIS_SIDE = 0.6         # chant extérieur, sous le dessus (descend sous le dallage)
DAIS_HALF = math.radians(7.5)


def p_oracle_hall_dais_sector(spec, lod):
    """Secteur de 15° du dais de la salle de l'Oracle (BD-T1 p.3 cases 1-2 ; ORA-17) :
    margelle sombre (10 à 11,2 m), disque clair lumineux gravé (11,2 à 42 m, Floor_Oracle_Dais,
    UV d'un secteur), couronne de deux rangs de grandes dalles sombres séparées par des joints
    (42 à 50 m), chant extérieur, paroi du puits central et fond du puits.

    Repère : origine au DESSUS du dais, au centre du disque (pas au centre du secteur) ; le
    secteur est centré sur +X. Le dessus est à z = 0, le fond du puits à z = -6,25 (point le
    plus bas). Spec `keep_origin` : ni recentrage ni mise à la cote à l'export."""
    m = M()
    st, gl = m.p("Stone_Oracle"), m.p("Floor_Oracle_Dais")
    seg = S(lod, 6)
    h = DAIS_HALF
    up = Vector((0, 0, 1))

    def at(a, r, z):
        return (r * math.cos(a), r * math.sin(a), z)

    def angles(a0, a1, n):
        return [a0 + (a1 - a0) * k / n for k in range(n + 1)]

    def annulus(part, r0, r1, a0, a1, z, n, uvf, normal=up):
        # Couronne plate entre r0 et r1, de l'angle a0 à a1 (n pas), UV par uvf(a, r).
        aa = angles(a0, a1, n)
        for k in range(n):
            pts = [at(aa[k], r0, z), at(aa[k + 1], r0, z), at(aa[k + 1], r1, z), at(aa[k], r1, z)]
            uvs = [uvf(aa[k], r0), uvf(aa[k + 1], r0), uvf(aa[k + 1], r1), uvf(aa[k], r1)]
            _quad_facing(part, pts, normal, uvs)

    def wall(part, r, a0, a1, z0, z1, n, normal_out):
        # Paroi cylindrique de rayon r entre z0 et z1, tournée vers l'extérieur (normal_out)
        # ou vers le centre ; UV en mètres (u le long de l'arc, v en hauteur).
        aa = angles(a0, a1, n)
        for k in range(n):
            mid = (aa[k] + aa[k + 1]) / 2
            nrm = Vector((math.cos(mid), math.sin(mid), 0)) * (1 if normal_out else -1)
            u0, u1 = r * aa[k] / 2.0, r * aa[k + 1] / 2.0
            _quad_facing(part, [at(aa[k], r, z0), at(aa[k + 1], r, z0), at(aa[k + 1], r, z1), at(aa[k], r, z1)],
                         nrm, [(u0, z0 / 2.0), (u1, z0 / 2.0), (u1, z1 / 2.0), (u0, z1 / 2.0)])

    def stone_uv(a, r):  # pierre : projection plane en mètres (un motif tous les 2 m)
        return (r * math.cos(a) / 2.0, r * math.sin(a) / 2.0)

    def glow_uv(a, r):   # disque gravé : u = angle dans le secteur, v = rayon
        return ((a + h) / (2 * h), (r - DAIS_R_RIM) / (DAIS_R_GLOW - DAIS_R_RIM))

    # margelle et disque lumineux (pas radiaux pour garder des faces pas trop longues)
    annulus(st, DAIS_R_HOLE, DAIS_R_RIM, -h, h, 0.0, seg, stone_uv)
    radial = {0: 4, 1: 2, 2: 1}[lod]
    for k in range(radial):
        r0 = DAIS_R_RIM + (DAIS_R_GLOW - DAIS_R_RIM) * k / radial
        r1 = DAIS_R_RIM + (DAIS_R_GLOW - DAIS_R_RIM) * (k + 1) / radial
        annulus(gl, r0, r1, -h, h, 0.0, seg, glow_uv)
    # couronne : deux rangs de dalles (3 puis 4 par secteur) ; joints de 0,15 m au LOD0
    if lod == 0:
        jz, jw = -0.06, 0.15
        annulus(st, DAIS_R_GLOW, DAIS_R_OUT, -h, h, jz, seg, stone_uv)  # fond des joints
        for (r0, r1, count) in ((DAIS_R_GLOW, DAIS_R_BAND, 3), (DAIS_R_BAND, DAIS_R_OUT, 4)):
            ra, rb = r0 + jw / 2, r1 - (jw / 2 if r1 < DAIS_R_OUT else 0.0)
            for c in range(count):
                a0 = -h + 2 * h * c / count
                a1 = -h + 2 * h * (c + 1) / count
                da = (jw / 2) / ra
                b0, b1 = a0 + da, a1 - da
                n = max(1, seg // count + 1)
                annulus(st, ra, rb, b0, b1, 0.0, n, stone_uv)
                wall(st, ra, b0, b1, jz, 0.0, n, False)
                if rb < DAIS_R_OUT:
                    wall(st, rb, b0, b1, jz, 0.0, n, True)
                for a in (b0, b1):  # chants latéraux de la dalle
                    sgn = 1 if a == b1 else -1
                    nrm = Vector((-math.sin(a), math.cos(a), 0)) * sgn
                    _quad_facing(st, [at(a, ra, jz), at(a, rb, jz), at(a, rb, 0.0), at(a, ra, 0.0)], nrm,
                                 [(ra / 2, jz / 2), (rb / 2, jz / 2), (rb / 2, 0), (ra / 2, 0)])
    else:
        annulus(st, DAIS_R_GLOW, DAIS_R_OUT, -h, h, 0.0, seg, stone_uv)
    # chant extérieur (descend sous le dallage de la salle), paroi et fond du puits
    wall(st, DAIS_R_OUT, -h, h, -DAIS_SIDE, 0.0, seg, True)
    wall(st, DAIS_R_HOLE, -h, h, -DAIS_PIT, 0.0, seg, False)
    aa = angles(-h, h, seg)
    for k in range(seg):
        i = len(st.v)
        st.v += [Vector((0, 0, -DAIS_PIT)), Vector(at(aa[k], DAIS_R_HOLE, -DAIS_PIT)),
                 Vector(at(aa[k + 1], DAIS_R_HOLE, -DAIS_PIT))]
        st.f.append((i, i + 1, i + 2))
        st.uv.append([(0, 0), stone_uv(aa[k], DAIS_R_HOLE), stone_uv(aa[k + 1], DAIS_R_HOLE)])
        st.cn.append(None)
    st.smooth = False
    gl.smooth = False
    return m.out()


def p_oracle_vault(spec, lod):
    """Voûte de la salle de l'Oracle (T1-P005-C1, T3-P006-C1) : calotte de 104 m de
    diamètre et 22 m de flèche, intrados en pierre sculptée nervurée (vers le bas),
    extrados en cristal bleu. Posée par le générateur avec un décalage vertical (base
    de la calotte = naissance de la voûte)."""
    m = M()
    st, cr = m.p("Stone_Oracle"), m.p("Crystal_Blue")
    R, Hc = 52.0, 22.0
    seg = S(lod, 32)
    rings = {0: 8, 1: 5, 2: 3}[lod]
    def pt(i, j, off):
        t = j / rings
        r = R * math.cos(t * math.pi / 2)
        z = Hc * math.sin(t * math.pi / 2) + off
        a = 2 * math.pi * i / seg
        return Vector((r * math.cos(a), r * math.sin(a), z))
    for j in range(rings):
        for i in range(seg):
            # intrados (normale vers le bas/l'intérieur)
            _quad(st, pt(i, j, 0), pt(i, j + 1, 0), pt(i + 1, j + 1, 0), pt(i + 1, j, 0),
                  ((i * 0.5, j * 0.5), (i * 0.5, (j + 1) * 0.5), ((i + 1) * 0.5, (j + 1) * 0.5), ((i + 1) * 0.5, j * 0.5)))
            # extrados
            _quad(cr, pt(i, j, 1.5), pt(i + 1, j, 1.5), pt(i + 1, j + 1, 1.5), pt(i, j + 1, 1.5),
                  ((i * 0.6, j * 0.6), ((i + 1) * 0.6, j * 0.6), ((i + 1) * 0.6, (j + 1) * 0.6), (i * 0.6, (j + 1) * 0.6)))
    if lod == 0:
        for i in range(0, seg, 2):
            prev = None
            for j in range(1, rings + 1):  # nervures au-dessus de la naissance (base au sol)
                p = pt(i, j, -0.6)
                if prev is not None:
                    cyl(st, tuple(prev), tuple(p), 0.6, 0.6, 4, False, 0.2)
                prev = p
    return m.out()


def p_oracle_hole_smoke(spec, lod):
    """Petite fumée qui monte du puits du dais (BD-T1 p.3 case 1, demande du propriétaire du
    13/12/2026 : « juste une petite fumée » — la grande colonne de la BD est l'Oracle lui-même
    qui sort, pas un décor permanent). Playtest ORA-18 (13/12/2026, « on ne voit pas la fumée
    sortir du trou ») : la fumée part du FOND du puits (z = 0, 60,25 m sous le dessus du dais),
    trois filets fins torsadés qui s'élargissent en montant, sortent du trou et se défont en
    volutes une dizaine de mètres au-dessus du dais (z ≈ 70 m). Matériau Mist_Frozen,
    translucide (TRANSMISSION) et faiblement émissif.
    Remplace la « colonne de brume et de lumière » (Oracle_Light_Pillar).
    Playtest 17/12/2026 (« toujours pas de fumée au centre du dais ») : le client choisit le
    niveau de détail d'après la distance à l'ORIGINE du mesh, au fond du puits (60 m sous le
    dais) : depuis la salle on ne voyait que le LOD2 (un filet à 8 pas, quelques faces), deux
    plaques blanches. Asset unique, peu de triangles : les trois niveaux sont identiques au LOD0."""
    lod = 0
    m = M()
    rng = random.Random(spec["seed"])
    mi = m.p("Mist_Frozen")
    H = 70.0
    steps = {0: 28, 1: 16, 2: 8}[lod]
    strands = {0: 3, 1: 2, 2: 1}[lod]
    for strand in range(strands):
        ph = 2.0 * math.pi * strand / 3.0
        pts, radii = [], []
        for k in range(steps + 1):
            t = k / steps
            # Filet serré dans le puits (rayon 10 m), qui s'ouvre une fois sorti (t > 0,86).
            spread = 0.6 + 2.2 * t + 3.0 * max(0.0, t - 0.86) / 0.14
            off = spread * (0.5 + 0.25 * math.sin(t * 11.0 + ph))
            a = ph + t * 9.0
            pts.append(Vector((off * math.cos(a), off * math.sin(a), H * t)))
            radii.append((0.25 + 0.9 * t ** 1.3 + 1.6 * max(0.0, t - 0.86)) * (1.0 - 0.15 * strand))
        API["tube"](mi, pts, radii, S(lod, 8), 0.1)
    # volutes du haut, petites et défaites, au-dessus du dais
    for k in range({0: 6, 1: 4, 2: 2}[lod]):
        a = 2 * math.pi * k / 6 + rng.uniform(-0.4, 0.4)
        c = Vector((2.4 * math.cos(a), 2.4 * math.sin(a), H * rng.uniform(0.9, 0.98)))
        cyl(mi, tuple(c - Vector((0, 0, 0.8))), tuple(c + Vector((0, 0, 0.8))), 1.3, 0.5, S(lod, 7), True, 0.1)
    return m.out()


def p_oracle_chain(spec, lod):
    """Chaîne suspendue de la voûte (T1-P005-C1) : maillons alternés de 0,6 m, 20 m de
    long, crochet en haut. Base de l'objet = bout bas de la chaîne (posé en hauteur par
    le générateur)."""
    m = M()
    fe = m.p("Iron")
    L, link = 20.0, 0.6
    n = int(L / (link * 0.8))
    for k in range(n):
        z = k * link * 0.8
        if lod == 2 and k % 2:
            continue
        if k % 2 == 0:
            box(fe, (-0.2, -0.04, z), (0.2, 0.04, z + link), 2.0)
        else:
            box(fe, (-0.04, -0.2, z), (0.04, 0.2, z + link), 2.0)
    if lod < 2:
        cyl(fe, (0, 0, n * link * 0.8), (0, 0, L), 0.12, 0.08, 6)
    return m.out()


def p_oracle_menhir(spec, lod):
    """Menhir bleu du grand cercle de l'Oracle (T2-P044-C1) : pierre dressée à pans,
    sommet arrondi biais. Mise à la cote par normalize_dims.

    Variante géante (spec « giant », menhirs de 40 m mêlés aux tentes, décision du
    propriétaire du 02/12/2026) : profil à sept anneaux légèrement bosselés et texture
    répétée sur la hauteur (« uv_tiles ») pour ne pas étirer la pierre dix fois.
    Playtest ORA-03 (12/12/2026, « bandes verticales, texture étirée ») : la texture était
    répétée 8 fois en hauteur mais une seule fois sur tout le tour (≈ 30 m), soit un
    étirement horizontal d'environ ×6, et les 8 pans plats ombrés à plat formaient des
    bandes. Désormais : tour de 18 / 11 / 6 pans (LOD 0 / 1 / 2) au contour irrégulier
    mais doux, U proportionnel à la longueur du tour (même taille de motif en largeur
    qu'en hauteur) et normales lissées entre les pans (le relief reste porté par la
    texture et les bosses des anneaux).
    Le tirage aléatoire de la variante normale est inchangé (mêmes appels, même ordre)."""
    m = M()
    rng = random.Random(spec["seed"])
    s = m.p("Stone_Menhir")
    n = S(lod, 8)
    base = _poly(rng, 0.7, n)
    giant = spec.get("giant", False)
    if not giant:
        rings = [(0.0, 1.0), (0.45, 0.92), (0.8, 0.75), (0.95, 0.45)]
        lvl = [[Vector((x * k * (1.0 + 0.4 * (z > 0) * rng.uniform(-0.05, 0.05)), y * k * 0.55, z * 4.0))
                for x, y in base] for z, k in rings]
        for (za, _), (zb, _), a, b in zip(rings[:-1], rings[1:], lvl[:-1], lvl[1:]):
            for k in range(n):
                k2 = (k + 1) % n
                _quad(s, a[k], a[k2], b[k2], b[k], ((k / n, 0), ((k + 1) / n, 0), ((k + 1) / n, 0.5), (k / n, 0.5)))
        _menhir_top(s, lvl[-1], n)
        s.smooth = False
        return m.out()

    # --- Variante géante (ORA-03).
    n = {0: 18, 1: 11, 2: 6}[lod]
    a0 = rng.uniform(0, 2 * math.pi)
    ph = [rng.uniform(0, 2 * math.pi) for _ in range(3)]
    base = []
    for k in range(n):
        a = a0 + 2 * math.pi * k / n
        r = 0.7 * (1.0 + 0.10 * math.sin(2 * a + ph[0]) + 0.06 * math.sin(3 * a + ph[1]) + 0.04 * math.sin(5 * a + ph[2]))
        base.append((r * math.cos(a), r * math.sin(a)))
    rings = [(0.0, 1.0), (0.15, 0.97), (0.32, 0.95), (0.5, 0.9), (0.68, 0.82), (0.84, 0.68), (0.95, 0.42)]
    tiles = float(spec.get("uv_tiles", 1.0))
    lvl = []
    for z, k in rings:
        bump = rng.uniform(-0.06, 0.06)
        lean = 1.0 + 0.4 * (z > 0) * rng.uniform(-0.05, 0.05)
        lvl.append([Vector((x * (k + bump) * lean, y * (k + bump) * 0.55, z * 4.0)) for x, y in base])
    # U : longueur cumulée du tour (anneau de base), à la même échelle que V (1 répétition de
    # texture = 4 / uv_tiles unités locales dans les deux sens).
    unit = 4.0 / max(tiles, 1e-3)
    cum = [0.0]
    for k in range(n):
        cum.append(cum[-1] + (lvl[0][(k + 1) % n] - lvl[0][k]).length)
    us = [c / unit for c in cum]
    # Normales lissées : moyenne des normales des faces voisines (tour fermé).
    rows = len(lvl)
    fn = [[(lvl[j][(k + 1) % n] - lvl[j][k]).cross(lvl[j + 1][k] - lvl[j][k]).normalized()
           for k in range(n)] for j in range(rows - 1)]

    def vn(j, k):
        acc = Vector((0.0, 0.0, 0.0))
        for jj in (j - 1, j):
            if 0 <= jj < rows - 1:
                acc += fn[jj][k % n] + fn[jj][(k - 1) % n]
        return acc.normalized()

    for j in range(rows - 1):
        za, zb = rings[j][0], rings[j + 1][0]
        va, vb = za * tiles, zb * tiles
        a, b = lvl[j], lvl[j + 1]
        for k in range(n):
            k2 = (k + 1) % n
            _quad(s, a[k], a[k2], b[k2], b[k], ((us[k], va), (us[k + 1], va), (us[k + 1], vb), (us[k], vb)))
            s.cn[-1] = [vn(j, k), vn(j, k + 1), vn(j + 1, k + 1), vn(j + 1, k)]
    _menhir_top(s, lvl[-1], n)
    s.smooth = True
    return m.out()


def _menhir_top(s, ring, n):
    """Chapeau du menhir : éventail de triangles vers un sommet décalé (biais)."""
    top = Vector((0.1, 0, 4.0 * 1.03))
    for k in range(n):
        k2 = (k + 1) % n
        i = len(s.v)
        s.v += [ring[k], ring[k2], top]
        s.f.append((i, i + 1, i + 2))
        s.uv.append([(k / n, 0.5), ((k + 1) / n, 0.5), ((k + 0.5) / n, 0.6)])
        s.cn.append(None)


def p_pennant_pole(spec, lod):
    """Mât à long fanion des pèlerins (T2-P045-C1, fanions jaunes au-dessus des tentes) :
    mât de 7 m, fanion triangulaire de 2,6 m (Cloth_Yellow) légèrement ondulé, pied
    calé de pierres au LOD0."""
    m = M()
    w, c = m.p("Wood_Dark"), m.p("Cloth_Yellow")
    H = 7.0
    cyl(w, (0, 0, 0), (0, 0, H), 0.06, 0.045, S(lod, 6))
    n = {0: 6, 1: 3, 2: 1}[lod]
    top, bot = H - 0.15, H - 1.0
    for k in range(n):
        x0, x1 = 2.6 * k / n, 2.6 * (k + 1) / n
        t0, t1 = 1 - k / n, 1 - (k + 1) / n
        y0 = 0.12 * math.sin(k * 1.3)
        y1 = 0.12 * math.sin((k + 1) * 1.3)
        mid0, mid1 = (top + bot) / 2, (top + bot) / 2 - 0.05 * (k + 1)
        _quad(c, (x0 + 0.05, y0, mid0 - (mid0 - bot) * t0), (x1 + 0.05, y1, mid1 - (mid1 - bot) * t1),
              (x1 + 0.05, y1, mid1 + (top - mid1) * t1), (x0 + 0.05, y0, mid0 + (top - mid0) * t0),
              ((x0 / 2.6, 0), (x1 / 2.6, 0), (x1 / 2.6, 1), (x0 / 2.6, 1)))
    if lod == 0:
        for k in range(4):
            a = k * math.pi / 2
            box(m.p("Stone_Wall"), (0.18 * math.cos(a) - 0.1, 0.18 * math.sin(a) - 0.1, 0),
                (0.18 * math.cos(a) + 0.1, 0.18 * math.sin(a) + 0.1, 0.16))
    return m.out()


# ======================================================= palais impérial (Lhynn)
# Demande du propriétaire du 25/11/2026 (lore v1.0.140) : palais impérial de Lhynn au
# sommet de la ville en gradins. Monument « signature » : RÉINTERPRÉTATION (pas de
# reproduction fidèle) — façade gothique à porte centrale très haute, portails latéraux,
# statues colossales encapuchonnées à sujet neutre (sans visage ni attribut identifiable),
# soubassement peint à chevrons, flèches à toit d'ardoise. Aucune héraldique de faction.
def _gothic_arch(part, x0, x1, z_spring, y0, y1, lod, top=None):
    """Arc brisé (ogive) de x0 à x1 naissant à z_spring, profondeur Y [y0, y1] ;
    extrados prolongé jusqu'au rectangle [x0-0.8, x1+0.8] x z <= top (écoinçons)."""
    n = {0: 8, 1: 5, 2: 3}[lod]
    w = (x1 - x0) / 2
    R = 2 * w * 0.86   # ogive tiers-point
    zt = top if top is not None else z_spring + R * math.sin(math.acos((R - w) / R)) + 0.8
    for side in (-1, 1):
        cx = (x0 + x1) / 2 - side * (R - w)
        a_end = math.acos((R - w) / R)
        for k in range(n):
            a0, a1 = a_end * k / n, a_end * (k + 1) / n
            pts = []
            for a in (a0, a1):
                xi = cx + side * R * math.cos(a)
                zi = z_spring + R * math.sin(a)
                xo, zo = _ray_rect(cx, z_spring, side * math.cos(a), math.sin(a), x0 - 0.8, x1 + 0.8, zt)
                pts.append((xi, zi, xo, zo))
            (xi0, zi0, xo0, zo0), (xi1, zi1, xo1, zo1) = pts
            if side < 0:   # garde l'ordre des sommets cohérent (normales sortantes)
                xi0, zi0, xo0, zo0, xi1, zi1, xo1, zo1 = xi1, zi1, xo1, zo1, xi0, zi0, xo0, zo0
            for qq in ([(xi0, y0, zi0), (xi1, y0, zi1), (xo1, y0, zo1), (xo0, y0, zo0)],
                       [(xo0, y1, zo0), (xo1, y1, zo1), (xi1, y1, zi1), (xi0, y1, zi0)],
                       [(xi1, y0, zi1), (xi0, y0, zi0), (xi0, y1, zi0), (xi1, y1, zi1)]):
                i = len(part.v)
                part.v += [Vector(v) for v in qq]
                part.f.append((i, i + 1, i + 2, i + 3))
                part.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
                part.cn.append(None)
    return zt


def _pinnacle(part, x, y, z, r, h, lod):
    """Pinacle : dé carré puis aiguille pyramidale (4 pans)."""
    box(part, (x - r, y - r, z), (x + r, y + r, z + h * 0.3))
    lathe_at(part, x, y, [(r * 1.15, z + h * 0.3), (0.02, z + h)], 4)


def _colossus(m, x, y, H, lod):
    """Statue colossale encapuchonnée (sujet neutre) : socle à chevrons, robe en
    révolution, capuche sans visage, mains jointes sur le pommeau d'une épée pointe en
    bas. \p H : hauteur totale (socle compris), pied du socle en z = 0."""
    s = m.p("Stone_Carved")
    ped = H * 0.16
    box(m.p("Stone_Lozenge"), (x - 2.0, y - 2.0, 0.0), (x + 2.0, y + 2.0, ped), uv=0.28)
    box(s, (x - 2.2, y - 2.2, ped), (x + 2.2, y + 2.2, ped + 0.4))
    z0 = ped + 0.4
    hb = H - z0   # hauteur de la figure
    sides = S(lod, 14)
    prof = [(1.75, 0.0), (1.55, 0.18), (1.2, 0.45), (1.15, 0.6), (1.4, 0.76), (1.3, 0.82), (0.75, 0.86)]
    if lod == 2:
        prof = [(1.7, 0.0), (1.2, 0.5), (1.35, 0.78), (0.7, 0.86)]
    lathe_at(s, x, y, [(r, z0 + hb * t) for r, t in prof], sides)
    # Capuche (sans visage) : cône arrondi légèrement avancé.
    hood = [(0.78, 0.84), (0.86, 0.9), (0.74, 0.96), (0.35, 0.995), (0.02, 1.0)]
    if lod == 2:
        hood = [(0.8, 0.84), (0.6, 0.96), (0.02, 1.0)]
    lathe_at(s, x, y - 0.12, [(r, z0 + hb * t) for r, t in hood], sides)
    if lod < 2:
        # Avant-bras vers les mains jointes, devant la poitrine (côté -Y = face).
        hz = z0 + hb * 0.58
        for sx in (-1, 1):
            cyl(s, (x + sx * 1.1, y - 0.6, z0 + hb * 0.66), (x + sx * 0.25, y - 1.45, hz), 0.34, 0.28, S(lod, 6))
        cyl(s, (x, y - 1.5, hz - 0.25), (x, y - 1.5, hz + 0.35), 0.42, 0.42, S(lod, 8))
    # Épée pointe en bas, posée devant la robe.
    blade_top = z0 + hb * 0.55
    box(m.p("Iron"), (x - 0.22, y - 1.62, z0 + 0.2), (x + 0.22, y - 1.48, blade_top))
    box(s, (x - 1.1, y - 1.7, blade_top), (x + 1.1, y - 1.4, blade_top + 0.3))


def p_palace_facade(spec, lod):
    """Façade du palais impérial (Lhynn) : 48 m de large, mur de 24 m. v1.0.145 (arbitrage
    Q5 b du propriétaire, BD-T3 p.24 case 7 « les portes du palais s'ouvrirent ») : la porte
    centrale est une HAUTE BAIE RECTANGULAIRE de 6,8 x 19 m (8,8 x 24,7 m à l'échelle 1,3 du
    générateur), à linteau droit et ébrasement profond à deux ressauts, vantaux ouverts
    plaqués dans le passage (traversante, passable) — elle remplace l'ogive de 8 x 15,5 m.
    Deux portails latéraux gothiques à vantaux rouges clos, quatre statues colossales de 15 m
    devant les contreforts (sujet neutre, sans héraldique), tours d'angle à flèches, rosace
    et pignon au-dessus de la porte, soubassement peint à chevrons, bannières rouges unies.
    Face (côté parvis) vers -Y ; origine au pied, au centre de la porte."""
    m = M()
    s = m.p("Stone_Carved")
    wall = m.p("Stone_Wall")
    loz = m.p("Stone_Lozenge")
    W, HW, T = 24.0, 24.0, 2.0          # demi-largeur, hauteur du mur, demi-épaisseur
    GW, GS = 3.4, 19.0                   # demi-largeur et hauteur de la baie centrale
    J = 1.8                              # largeur des jambages (deux ressauts)
    # Soubassement peint et murs pleins de part et d'autre de la porte.
    for sx in (-1, 1):
        a, b = sorted((sx * (GW + J), sx * W))
        box(loz, (a, -T - 0.4, 0.0), (b, T, 3.2), uv=0.28)
        box(wall, (a, -T, 3.2), (b, T, HW), uv=0.3)
    # Jambages à ressauts (traversent toute l'épaisseur) : ressaut extérieur avancé de
    # 0,6 m, ressaut intérieur en retrait ; soubassement à chevrons jusqu'à 3,2 m.
    for sx in (-1, 1):
        a, b = sorted((sx * (GW + 0.8), sx * (GW + J)))
        box(loz, (a, -T - 0.6, 0.0), (b, T, 3.2), uv=0.28)
        box(s, (a, -T - 0.6, 3.2), (b, T, GS + 1.4))
        a, b = sorted((sx * GW, sx * (GW + 0.8)))
        box(loz, (a, -T + 0.2, 0.0), (b, T, 3.2), uv=0.28)
        box(s, (a, -T + 0.2, 3.2), (b, T, GS))
        if lod == 0:
            # Colonnettes engagées dans l'angle des ressauts.
            cyl(s, (sx * (GW + 0.8), -T - 0.1, 0.0), (sx * (GW + 0.8), -T - 0.1, GS + 1.0), 0.28, 0.28, 8)
    # Linteau droit (deux ressauts) et massif au-dessus de la baie : rosace et pignon.
    box(s, (-GW - 0.8, -T + 0.2, GS), (GW + 0.8, T, GS + 1.4))
    box(s, (-GW - J, -T - 0.6, GS + 1.4), (GW + J, T, GS + 2.2))
    box(wall, (-GW - J, -T, GS + 2.2), (GW + J, T, HW + 1.0), uv=0.3)
    if lod < 2:
        g = m.p("Glass_Rose")
        n = S(lod, 24)
        R, zc, yv = 1.7, 23.2, -T - 0.02
        i = len(g.v)
        g.v.append(Vector((0, yv, zc)))
        for k in range(n):
            a = 2 * math.pi * k / n
            g.v.append(Vector((R * math.cos(a), yv, zc + R * math.sin(a))))
        for k in range(n):
            a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            g.f.append((i, i + 1 + k, i + 1 + (k + 1) % n))
            g.uv.append([(0.5, 0.5), (0.5 + 0.48 * math.cos(a0), 0.5 + 0.48 * math.sin(a0)),
                         (0.5 + 0.48 * math.cos(a1), 0.5 + 0.48 * math.sin(a1))])
            g.cn.append(None)
        cyl(s, (0, -T - 0.3, zc), (0, -T + 0.05, zc), R + 0.35, R + 0.35, n, cap=False)
    # Pignon triangulaire (au-dessus du mur) sur la travée centrale.
    gz0, gz1, gw = HW + 1.0, 31.0, GW + J
    for y in (-T, T):
        i = len(wall.v)
        wall.v += [Vector((-gw, y, gz0)), Vector((gw, y, gz0)), Vector((0, y, gz1))]
        wall.f.append((i, i + 1, i + 2) if y < 0 else (i, i + 2, i + 1))
        wall.uv.append([(0, 0), (1, 0), (0.5, 1)])
        wall.cn.append(None)
    for sx in (-1, 1):
        i = len(wall.v)
        wall.v += [Vector((sx * gw, -T, gz0)), Vector((0, -T, gz1)), Vector((0, T, gz1)), Vector((sx * gw, T, gz0))]
        wall.f.append((i, i + 1, i + 2, i + 3) if sx > 0 else (i, i + 3, i + 2, i + 1))
        wall.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
        wall.cn.append(None)
    _pinnacle(s, 0, 0, gz1 - 0.6, 0.5, 4.0, lod)
    # Passage de la porte : plafond du passage et vantaux ouverts, plaqués contre les
    # jambages (la baie reste sombre et profonde, comme dans la BD).
    d = m.p("Wood_Dark")
    box(s, (-GW, -T + 0.2, GS - 0.3), (GW, T, GS))
    for sx in (-1, 1):
        a, b = sorted((sx * (GW - 0.25), sx * (GW - 0.05)))
        box(d, (a, -T + 0.3, 0.0), (b, T - 0.2, GS - 0.5))
    # Portails latéraux (vantaux clos) à x = ±14.
    for sx in (-1, 1):
        cx = sx * 14.0
        for jx in (-1, 1):
            a, b = sorted((cx + jx * 2.0, cx + jx * 2.9))
            box(s, (a, -T - 0.8, 3.2), (b, -T + 0.2, 8.5))
        _gothic_arch(s, cx - 2.0, cx + 2.0, 8.5, -T - 0.8, -T + 0.2, lod, top=12.2)
        # v1.0.145 : vantaux rouges (BD-T3 p.24 case 7).
        box(m.p("Wood_Red"), (cx - 2.0, -T - 0.12, 3.2), (cx + 2.0, -T + 0.05, 8.5))
        if lod == 0:
            for z in (4.4, 6.0, 7.6):
                box(m.p("Iron"), (cx - 1.9, -T - 0.16, z), (cx + 1.9, -T - 0.12, z + 0.1))
        # Bannière rouge unie (sans emblème) sous la corniche.
        if lod < 2:
            c = m.p("Cloth_Red")
            for yy, flip in ((-T - 0.25, False), (-T - 0.22, True)):
                i = len(c.v)
                c.v += [Vector((cx - 2.2, yy, 22.6)), Vector((cx + 2.2, yy, 22.6)), Vector((cx + 2.2, yy, 15.2)), Vector((cx - 2.2, yy, 15.2))]
                c.f.append((i, i + 3, i + 2, i + 1) if not flip else (i, i + 1, i + 2, i + 3))
                c.uv.append([(0, 1), (0, 0), (1, 0), (1, 1)] if not flip else [(0, 1), (1, 1), (1, 0), (0, 0)])
                c.cn.append(None)
    # Contreforts (à x = ±8,5 et ±19,5) coiffés de pinacles ; statues devant.
    for x in (-19.5, -8.5, 8.5, 19.5):
        box(s, (x - 1.1, -T - 1.2, 3.2), (x + 1.1, -T, HW))
        if lod < 2:
            _pinnacle(s, x, -T - 0.6, HW, 0.9, 6.0, lod)
        _colossus(m, x, -T - 4.4, 15.0, lod)
    # Tours d'angle et leurs flèches.
    for sx in (-1, 1):
        a, b = sorted((sx * (W - 2.6), sx * (W + 0.6)))
        box(wall, (a, -T - 0.6, 0.0), (b, T + 0.6, HW + 5.0), uv=0.3)
        cxa = (a + b) / 2
        lathe_at(m.p("Shingle_Slate"), cxa, 0, [(2.2, HW + 5.0), (0.05, HW + 13.0)], S(lod, 8))
        if lod < 2:
            cyl(m.p("Brass"), (cxa, 0, HW + 13.0), (cxa, 0, HW + 14.2), 0.08, 0.03, 4)
    # Parapet crénelé (LOD0) sur les deux murs.
    if lod == 0:
        for sx in (-1, 1):
            x = GW + J + 0.4
            while x < W - 3.0:
                box(s, (sx * x - 0.45, -T - 0.1, HW), (sx * x + 0.45, -T + 0.5, HW + 1.2))
                x += 1.8
    return m.out()


def p_palace_spire(spec, lod):
    """Tour à flèche du palais impérial (réinterprétation) : fût carré de 7 m jusqu'à
    28 m, contreforts d'angle à pinacles, deux étages de lancettes, galerie crénelée,
    flèche octogonale d'ardoise et épi de laiton ; H ≈ 48 m, origine au pied, au centre."""
    m = M()
    s = m.p("Stone_Carved")
    wall = m.p("Stone_Wall")
    box(m.p("Stone_Lozenge"), (-3.6, -3.6, 0.0), (3.6, 3.6, 2.6), uv=0.28)
    box(wall, (-3.5, -3.5, 2.6), (3.5, 3.5, 28.0), uv=0.3)
    for cx in (-3.5, 3.5):
        for cy in (-3.5, 3.5):
            box(s, (cx - 0.7, cy - 0.7, 0.0), (cx + 0.7, cy + 0.7, 29.0))
            if lod < 2:
                _pinnacle(s, cx, cy, 29.0, 0.6, 4.0, lod)
    if lod < 2:
        gl = m.p("Glass_Clear")
        for z0, z1 in ((9.0, 14.5), (18.0, 24.0)):
            for k in range(4):
                a = k * math.pi / 2
                ux, uy = math.cos(a), math.sin(a)
                # verre en retrait sur chaque face (plan à 3,52 m du centre)
                c = Vector((ux * 3.52, uy * 3.52, 0))
                t = Vector((-uy, ux, 0))
                i = len(gl.v)
                gl.v += [c - t * 0.9 + Vector((0, 0, z0)), c + t * 0.9 + Vector((0, 0, z0)),
                         c + t * 0.9 + Vector((0, 0, z1)), c - t * 0.9 + Vector((0, 0, z1))]
                gl.f.append((i, i + 1, i + 2, i + 3))
                gl.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
                gl.cn.append(None)
    # Galerie : corniche et merlons.
    box(s, (-4.0, -4.0, 28.0), (4.0, 4.0, 28.6))
    if lod == 0:
        for k in range(-3, 4):
            for y0 in (-4.0, 3.5):
                box(s, (k * 1.05 - 0.35, y0, 28.6), (k * 1.05 + 0.35, y0 + 0.5, 29.6))
                box(s, (y0, k * 1.05 - 0.35, 28.6), (y0 + 0.5, k * 1.05 + 0.35, 29.6))
    lathe(m.p("Shingle_Slate"), [(3.1, 28.6), (2.4, 33.0), (0.05, 46.5)], S(lod, 8))
    cyl(m.p("Brass"), (0, 0, 46.3), (0, 0, 48.0), 0.12, 0.03, S(lod, 6))
    return m.out()


def _quad(part, a, b, c, d, uvs=((0, 0), (1, 0), (1, 1), (0, 1))):
    """Quadrilatère a-b-c-d (ordre CCW vu de l'extérieur), UV fournies."""
    i = len(part.v)
    part.v += [Vector(a), Vector(b), Vector(c), Vector(d)]
    part.f.append((i, i + 1, i + 2, i + 3))
    part.uv.append(list(uvs))
    part.cn.append(None)


def _tri(part, a, b, c, uvs=((0, 0), (1, 0), (0.5, 1))):
    i = len(part.v)
    part.v += [Vector(a), Vector(b), Vector(c)]
    part.f.append((i, i + 1, i + 2))
    part.uv.append(list(uvs))
    part.cn.append(None)


def p_door_throne_imperial(spec, lod):
    """Porte de la salle du trône du palais impérial (Lhynn) — v1.0.145, arbitrage Q5 b du
    propriétaire (reproduction plus fidèle, soumise à Mediatoon) d'après BD-T1 p.28 case 1
    (planche 20) : porte de bois monumentale à DEUX VANTAUX couverts de panneaux sculptés en
    caissons, chaque caisson orné d'un médaillon doré, cloutée d'or, dans un encadrement de
    pierre sculptée à piédroits ouvragés et linteau. Baie de 8 x 16 m ; vantaux de 4 x 16 m
    OUVERTS à 90° vers l'intérieur (+Y), plaqués le long des piédroits : la porte reste
    franchissable (collision : piédroits et vantaux, building_pieces.json). Face (côté
    arrivée) vers -Y ; origine au pied, au centre de la baie. Signature : aucune héraldique."""
    m = M()
    st = m.p("Stone_Carved")
    wd = m.p("Wood_Dark")
    au = m.p("Gold")
    GW, GH, F, T = 4.0, 16.0, 1.3, 0.9   # demi-baie, hauteur, piédroit, demi-épaisseur du cadre
    # Encadrement : piédroits, linteau, tympan à corniche.
    for sx in (-1, 1):
        a, b = sorted((sx * GW, sx * (GW + F)))
        box(st, (a, -T, 0.0), (b, T, GH))
        if lod < 2:
            # Ressaut sculpté (bandes verticales) et base moulurée.
            a2, b2 = sorted((sx * (GW + 0.15), sx * (GW + 0.55)))
            box(st, (a2, -T - 0.25, 0.0), (b2, -T, GH - 0.2))
            box(st, (a, -T - 0.35, 0.0), (b, -T, 1.2))
    box(st, (-GW - F, -T, GH), (GW + F, T, GH + 1.6))
    box(st, (-GW - F - 0.3, -T - 0.4, GH + 1.6), (GW + F + 0.3, T, GH + 2.2))
    if lod == 0:
        # Frise de rosettes dorées sur le linteau.
        for k in range(9):
            x = -GW + k * (2 * GW) / 8
            cyl(au, (x, -T - 0.12, GH + 0.8), (x, -T + 0.02, GH + 0.8), 0.28, 0.28, 10)
    # Vantaux ouverts : plans verticaux du bord de la baie vers +Y (gonds à x = ±GW).
    th = 0.32
    cols, rows = 2, 6
    for sx in (-1, 1):
        x_in, x_out = sorted((sx * (GW - th), sx * GW))
        y0, y1 = T, T + 2 * GW / 2 * 1.0 + 0.0   # vantail de 4 m de large, ouvert à 90°
        y1 = T + GW
        box(wd, (x_in, y0, 0.02), (x_out, y1, GH - 0.05))
        if lod < 2:
            # Caissons en relief et médaillons dorés, face intérieure du vantail (vers le centre).
            face_x = x_in if sx > 0 else x_out
            off = -1 if sx > 0 else 1   # relief vers le centre de la baie
            for r in range(rows):
                for c in range(cols):
                    py0 = y0 + 0.3 + c * (GW - 0.6) / cols
                    py1 = py0 + (GW - 0.6) / cols - 0.25
                    pz0 = 0.6 + r * (GH - 1.2) / rows
                    pz1 = pz0 + (GH - 1.2) / rows - 0.35
                    xa, xb = sorted((face_x, face_x + off * 0.12))
                    box(wd, (xa, py0, pz0), (xb, py1, pz1))
                    if lod == 0:
                        cy, cz = (py0 + py1) / 2, (pz0 + pz1) / 2
                        xc = face_x + off * 0.12
                        cyl(au, (xc, cy, cz), (xc + off * 0.1, cy, cz), 0.42, 0.34, 12)
                        for dy in (-0.7, 0.7):
                            for dz in (-0.9, 0.9):
                                cyl(au, (xc, cy + dy, cz + dz), (xc + off * 0.06, cy + dy, cz + dz), 0.07, 0.05, 6)
            # Pentures de fer.
            if lod == 0:
                for z in (2.0, GH / 2, GH - 2.0):
                    xa, xb = sorted((face_x, face_x + off * 0.05))
                    box(m.p("Iron"), (xa, y0, z - 0.12), (xb, y1 - 0.4, z + 0.12))
    return m.out()


def p_throne_dais_imperial(spec, lod):
    """Estrade pyramidale du trône impérial (Lhynn) — v1.0.145 d'après BD-T1 p.28 cases 2,
    6 et 8 : pyramide à degrés de pierre (14 marches de 0,28 m sur les quatre faces, 3,92 m
    de haut), base 16 x 14 m, palier de 6,2 x 4,2 m ; le tapis rouge à bordure dorée monte
    par la face avant jusqu'au palier. Marches de 0,28 m (franchissables par le contrôleur,
    maxStep 0,3) ; collision : pavés concentriques marchables (building_pieces.json). Face
    (escalier) vers -Y ; origine au pied, au centre de la base."""
    m = M()
    st = m.p("Stone_Carved")
    red = m.p("Cloth_Red")
    au = m.p("Gold")
    n, rise, inset = 14, 0.28, 0.35
    HX, HY = 8.0, 7.0
    for k in range(n):
        x, y = HX - k * inset, HY - k * inset
        box(st, (-x, -y, k * rise), (x, y, (k + 1) * rise), uv=0.5)
    # Tapis : marche par marche sur la face avant (contremarche + giron), 3,2 m de large.
    cw = 1.6
    for k in range(n):
        yf = -(HY - k * inset)           # nez de la marche k (face avant)
        z0, z1 = k * rise, (k + 1) * rise
        box(red, (-cw, yf - 0.02, z0 + 0.01), (cw, yf + inset + 0.002, z1 + 0.012))
        if lod < 2:
            for sx in (-1, 1):
                a, b = sorted((sx * cw, sx * (cw + 0.12)))
                box(au, (a, yf - 0.025, z0 + 0.01), (b, yf + inset + 0.002, z1 + 0.014))
    top = HY - (n - 1) * inset
    box(red, (-cw, -top - 0.02, n * rise), (cw, top * 0.4, n * rise + 0.012))
    # Dés d'angle du palier (vasques de bronze au LOD0).
    if lod < 2:
        tx = HX - (n - 1) * inset
        for sx in (-1, 1):
            box(st, (sx * tx - 0.35 * sx - 0.35, -top, n * rise), (sx * tx - 0.35 * sx + 0.35, -top + 0.7, n * rise + 1.0))
    return m.out()


def p_statue_hall_hooded(spec, lod):
    """Statue colossale de la nef du palais impérial (Lhynn) — v1.0.145 d'après BD-T1 p.28
    cases 2, 7 et 8 (rangées de grandes figures encapuchonnées le long des murs de la salle
    du trône) : figure debout encapuchonnée, sans visage (sujet neutre), mains sur le pommeau
    d'une épée pointe en bas, sur socle à chevrons ; 12 m. Face vers -Y ; origine au pied."""
    m = M()
    _colossus(m, 0.0, 0.0, 12.0, lod)
    return m.out()


def p_palace_hall_roof(spec, lod):
    """Toiture de la nef de la salle du trône (Lhynn) — v1.0.145 : toit à deux pans d'ardoise
    de 28 x 72 m (faîtage à +12 m de la sablière, le long de Y), voûte intérieure en
    berceau brisé de pierre sculptée vue d'en bas, pignons de pierre aux deux bouts, crête
    de faîtage de laiton. Posé sur le haut des murs de la nef (origine à la sablière, au
    centre). Aucune collision (hors de portée)."""
    m = M()
    sl = m.p("Shingle_Slate")
    st = m.p("Stone_Carved")
    wl = m.p("Stone_Wall")
    HX, HY, H = 14.0, 36.0, 12.0
    # Pans extérieurs (débord de 0,8 m).
    ox = HX + 0.8
    _quad(sl, (0, -HY, H), (0, HY, H), (-ox, HY, -0.3), (-ox, -HY, -0.3), ((0, 4), (HY / 2, 4), (HY / 2, 0), (0, 0)))
    _quad(sl, (0, HY, H), (0, -HY, H), (ox, -HY, -0.3), (ox, HY, -0.3), ((0, 4), (HY / 2, 4), (HY / 2, 0), (0, 0)))
    # Voûte intérieure : berceau brisé (segments), faces tournées vers le bas.
    n = {0: 10, 1: 6, 2: 3}[lod]
    Hv = H - 1.2
    prof = []
    for k in range(n + 1):
        t = k / n
        a = t * math.pi / 2
        prof.append((HX - 0.6 - (HX - 0.6) * math.sin(a), Hv * (1 - math.cos(a)) ** 0.8))
    for sx in (-1, 1):
        for k in range(n):
            (x0, z0), (x1, z1) = prof[k], prof[k + 1]
            a, b = (sx * x0, z0), (sx * x1, z1)
            # Faces tournées vers l'intérieur de la nef (vers le bas et l'axe).
            if sx > 0:
                _quad(st, (a[0], HY, a[1]), (a[0], -HY, a[1]), (b[0], -HY, b[1]), (b[0], HY, b[1]))
            else:
                _quad(st, (a[0], -HY, a[1]), (a[0], HY, a[1]), (b[0], HY, b[1]), (b[0], -HY, b[1]))
        if lod == 0:
            # Arcs doubleaux tous les 6 m (nervures).
            for y in range(-33, 34, 6):
                for k in range(n):
                    (x0, z0), (x1, z1) = prof[k], prof[k + 1]
                    box(st, (min(sx * x0, sx * x1) - 0.25, y - 0.3, min(z0, z1) - 0.35),
                        (max(sx * x0, sx * x1) + 0.25, y + 0.3, max(z0, z1) - 0.05))
    # Pignons (deux faces : extérieure et intérieure).
    for y, s_ in ((-HY, -1), (HY, 1)):
        if s_ < 0:
            _tri(wl, (-HX, y, 0), (HX, y, 0), (0, y, H))
            _tri(wl, (HX, y + 0.4, 0), (-HX, y + 0.4, 0), (0, y + 0.4, H))
        else:
            _tri(wl, (HX, y, 0), (-HX, y, 0), (0, y, H))
            _tri(wl, (-HX, y - 0.4, 0), (HX, y - 0.4, 0), (0, y - 0.4, H))
    # Crête de faîtage.
    box(m.p("Brass"), (-0.2, -HY - 0.4, H - 0.1), (0.2, HY + 0.4, H + 0.35))
    if lod < 2:
        for y in (-HY - 0.2, HY + 0.2):
            cyl(m.p("Brass"), (0, y, H + 0.3), (0, y, H + 2.6), 0.14, 0.03, S(lod, 6))
    return m.out()


def p_stairs_monumental(spec, lod):
    """Volée d'escalier monumental (palais impérial, réinterprétation) : 8 m de
    passage, 10 marches de 0,18 x 0,30 m (pente 0,6 : une volée = 3 m de long et 1,8 m
    de haut), parapets pleins de 0,5 m à dés et vasques ; départ en y = 0, montée vers
    +Y. Posée bout à bout sur la rampe du générateur (Settlements.cpp)."""
    m = M()
    s = m.p("Stone_Wall")
    c = m.p("Stone_Carved")
    for k in range(10):
        box(s, (-4.0, k * 0.3, -0.35), (4.0, (k + 1) * 0.3 + 0.02, (k + 1) * 0.18))
        if lod == 0:   # nez de marche mouluré
            box(c, (-4.0, k * 0.3 - 0.03, (k + 1) * 0.18 - 0.05), (4.0, k * 0.3 + 0.02, (k + 1) * 0.18))
    for x in (-4.5, 4.0):
        steps = 10 if lod == 0 else (5 if lod == 1 else 2)
        for k in range(steps):
            y0, y1 = 3.0 * k / steps, 3.0 * (k + 1) / steps
            box(c, (x, y0, -0.35), (x + 0.5, y1, 1.8 * (k + 1) / steps + 1.0))
        if lod < 2:
            box(c, (x - 0.1, 2.4, 1.8), (x + 0.6, 3.0, 3.1))
            lathe_at(m.p("Stone_Carved"), x + 0.25, 2.7, [(0.22, 3.1), (0.38, 3.35), (0.3, 3.6)], S(lod, 8))
    return m.out()


def p_ship_cog(spec, lod):
    """Navire marchand à quai (cogue ; port de Lhynn, T7 pl.4 ; objet générique) : coque
    bordée de 24 m sur 7 m, tonture relevée aux extrémités, quille à z = 0 (flottaison vers
    1,6 m), pont, châteaux avant et arrière, mât de 20 m, vergue et voile ferlée, haubans.
    Étrave vers +Y ; origine sous la quille, au milieu."""
    m = M()
    hull = m.p("Wood_Dark")
    strake = m.p("Wood_Painted")
    L, B, H = 24.0, 7.0, 4.2
    ns = {0: 14, 1: 9, 2: 6}[lod]
    npt = {0: 9, 1: 7, 2: 5}[lod]

    def section(t):
        hw = max(0.25, B / 2 * (1.0 - abs(t) ** 2.4) ** 0.5)
        bottom = 1.4 * abs(t) ** 3
        gun = H + 1.3 * t * t
        pts = []
        for k in range(npt):
            u = -1.0 + 2.0 * k / (npt - 1)
            pts.append(Vector((hw * u, t * L / 2, bottom + (gun - bottom) * abs(u) ** 1.7)))
        return pts, gun, hw

    secs = [section(-1.0 + 2.0 * j / (ns - 1)) for j in range(ns)]
    for j in range(ns - 1):
        a, b = secs[j][0], secs[j + 1][0]
        for k in range(npt - 1):
            part = strake if k in (0, npt - 2) else hull
            i = len(part.v)
            part.v += [a[k], a[k + 1], b[k + 1], b[k]]
            part.f.append((i, i + 1, i + 2, i + 3))
            part.uv.append([(0, 0), (0.25, 0), (0.25, 1), (0, 1)])
            part.cn.append(None)
    # Étrave et étambot : éventails fermant les extrémités.
    for j in (0, ns - 1):
        pts = secs[j][0]
        c = sum(pts, Vector()) / len(pts)
        for k in range(npt - 1):
            i = len(hull.v)
            hull.v += [c, pts[k], pts[k + 1]]
            hull.f.append((i, i + 1, i + 2) if j else (i, i + 2, i + 1))
            hull.uv.append([(0.5, 0.5), (0, 0), (1, 0)])
            hull.cn.append(None)
    # Pont (bordé), châteaux.
    deck = m.p("Wood_Plank")
    for j in range(ns - 1):
        g0, w0 = secs[j][1], secs[j][2]
        g1, w1 = secs[j + 1][1], secs[j + 1][2]
        y0, y1 = (-1.0 + 2.0 * j / (ns - 1)) * L / 2, (-1.0 + 2.0 * (j + 1) / (ns - 1)) * L / 2
        z0, z1 = g0 - 0.45, g1 - 0.45
        i = len(deck.v)
        deck.v += [Vector((-w0 * 0.93, y0, z0)), Vector((w0 * 0.93, y0, z0)), Vector((w1 * 0.93, y1, z1)), Vector((-w1 * 0.93, y1, z1))]
        deck.f.append((i, i + 1, i + 2, i + 3))
        deck.uv.append([(0, 0), (1, 0), (1, 1), (0, 1)])
        deck.cn.append(None)
    box(deck, (-2.6, -11.6, H + 0.9), (2.6, -6.5, H + 3.0))      # château arrière
    box(strake, (-2.7, -11.7, H + 3.0), (2.7, -6.4, H + 3.4))
    if lod < 2:
        box(deck, (-1.9, 7.2, H + 1.0), (1.9, 10.8, H + 2.6))     # château avant
    # Mât, hune, vergue, voile ferlée, haubans.
    wood = m.p("Wood_Weathered")
    cyl(wood, (0, 0.5, H - 0.4), (0, 0.5, H + 16.0), 0.32, 0.2, S(lod, 8))
    if lod < 2:
        cyl(wood, (0, 0.5, H + 12.8), (0, 0.5, H + 13.6), 0.9, 0.9, S(lod, 8))
    cyl(wood, (-6.5, 0.5, H + 12.0), (6.5, 0.5, H + 12.0), 0.16, 0.16, S(lod, 6), False)
    cyl(m.p("Canvas"), (-6.0, 0.62, H + 11.75), (6.0, 0.62, H + 11.75), 0.42, 0.42, S(lod, 8))
    if lod < 2:
        rope = m.p("Rope")
        top = Vector((0, 0.5, H + 15.6))
        for end in ((0, 11.8, H + 1.5), (0, -11.5, H + 3.2), (3.2, 0.5, H + 0.2), (-3.2, 0.5, H + 0.2)):
            API["tube"](rope, [top, Vector(end)], [0.04, 0.04], 4, 0.5)
        cyl(wood, (0, 11.0, H + 1.0), (0, 14.0, H + 3.4), 0.18, 0.1, S(lod, 6))   # beaupré
    return m.out()


# ================================================================ Feyhin Lokcthat (T2)
# v1.0.144 — arène des gladiateurs (T2 p.9-10), cathédrale du sommet (T2 p.7), pile de long
# pont (T2 p.7), gargouille (T2 p.10). Éléments génériques réinterprétés, sans blason.
# Modules d'anneau de l'arène : secteur de 15° autour de −Y (blender ; +Z glTF = vers
# l'extérieur), pivot au milieu du secteur (rayon ARENA_PIV du centre de l'arène, qui est
# en +Y) ; le générateur (Landmarks.cpp BuildArena) les pose à ARENA_PIV du centre.
ARENA_PISTE = 22.0      # rayon de la piste (palissade)
ARENA_OUT = 37.5        # rayon extérieur (mur à arcades)
ARENA_PIV = 29.75       # pivot des modules d'anneau (milieu de 22..37,5)
ARENA_HALF = math.radians(7.5)
ARENA_ROWS = 9          # rangs de gradins (1,5 m de profondeur, 0,95 m de haut)


def _polar(r, a, z):
    """Point du repère de module d'anneau : rayon r depuis le centre de l'arène, angle a
    (rad) autour de −Y, hauteur z."""
    return Vector((r * math.sin(a), ARENA_PIV - r * math.cos(a), z))


def _ring_quad(part, r0, r1, a0, a1, z0, z1, kind, uv=0.5):
    """Face d'un anneau : 'top' (horizontale à z1 entre r0 et r1), 'in' (verticale à r0),
    'out' (verticale à r1), 'bot' (dessous à z0), 'side0' / 'side1' (bords d'angle a0 / a1)."""
    if kind == "top":
        q = [_polar(r0, a0, z1), _polar(r0, a1, z1), _polar(r1, a1, z1), _polar(r1, a0, z1)]
    elif kind == "bot":
        q = [_polar(r0, a1, z0), _polar(r0, a0, z0), _polar(r1, a0, z0), _polar(r1, a1, z0)]
    elif kind == "in":
        q = [_polar(r0, a1, z0), _polar(r0, a1, z1), _polar(r0, a0, z1), _polar(r0, a0, z0)]
    elif kind == "out":
        q = [_polar(r1, a0, z0), _polar(r1, a0, z1), _polar(r1, a1, z1), _polar(r1, a1, z0)]
    elif kind == "side0":
        q = [_polar(r0, a0, z0), _polar(r0, a0, z1), _polar(r1, a0, z1), _polar(r1, a0, z0)]
    else:
        q = [_polar(r1, a1, z0), _polar(r1, a1, z1), _polar(r0, a1, z1), _polar(r0, a1, z0)]
    L = (q[1] - q[0]).length
    W = (q[3] - q[0]).length
    part.quad(q[0], q[1], q[2], q[3], [(0, 0), (0, L * uv), (W * uv, L * uv), (W * uv, 0)])
    part.smooth = False


def _ring_block(part, r0, r1, a0, a1, z0, z1, n, faces=("top", "in", "out", "bot")):
    """Bloc d'anneau (r0..r1, a0..a1, z0..z1) en n tranches d'angle ; flancs d'angle ajoutés
    avec 'side' dans faces."""
    for k in range(n):
        b0 = a0 + (a1 - a0) * k / n
        b1 = a0 + (a1 - a0) * (k + 1) / n
        for f in faces:
            if f in ("top", "in", "out", "bot"):
                _ring_quad(part, r0, r1, b0, b1, z0, z1, f)
    if "side" in faces:
        _ring_quad(part, r0, r1, a0, a1, z0, z1, "side0")
        _ring_quad(part, r0, r1, a0, a1, z0, z1, "side1")


def _arena_rows(m, a0, a1, lod, n):
    """Gradins de l'anneau entre a0 et a1 : palissade de planches (piste), neuf rangs de
    pierre à assise de bois, dessous fermé à z = 0 (plafond des geôles)."""
    s = m.p("Stone_Wall")
    wood = m.p("Wood_Plank")
    # Palissade : planches de 2,6 m au bord de la piste, chaperon.
    _ring_block(wood, ARENA_PISTE, ARENA_PISTE + 0.3, a0, a1, 0.0, 2.6, n, ("in", "top", "side"))
    _ring_block(m.p("Wood_Dark"), ARENA_PISTE - 0.05, ARENA_PISTE + 0.35, a0, a1, 2.6, 2.75, n, ("in", "top", "out"))
    r = ARENA_PISTE + 0.3
    for k in range(ARENA_ROWS):
        r1 = 23.0 + 1.5 * (k + 1)
        z1 = 2.75 + 0.95 * k
        _ring_block(s, r, r1, a0, a1, 0.0, z1, n, ("top", "in", "bot", "side"))
        if lod == 0:   # assise de planches au bord du rang
            _ring_block(wood, r1 - 0.55, r1 - 0.05, a0, a1, z1, z1 + 0.06, n, ("top", "in"))
        r = r1
    # Dernier rang jusqu'au mur.
    zlast = 2.75 + 0.95 * (ARENA_ROWS - 1)
    _ring_block(s, r, ARENA_OUT - 1.0, a0, a1, 0.0, zlast, n, ("top", "bot", "side"))
    return zlast


def _arena_outer_wall(m, a0, a1, lod, n, z0=0.0):
    """Mur extérieur à arcades aveugles (1 m d'épaisseur, 12,5 m) et parapet."""
    s = m.p("Stone_Wall")
    c = m.p("Stone_Carved")
    _ring_block(s, ARENA_OUT - 1.0, ARENA_OUT, a0, a1, z0, 11.8, n, ("in", "out", "top", "bot", "side"))
    _ring_block(c, ARENA_OUT - 1.1, ARENA_OUT + 0.15, a0, a1, 11.8, 12.5, n, ("in", "out", "top", "bot"))
    if lod < 2:
        # Bandeau et pilastres en saillie sur la face extérieure (rythme des arcades).
        _ring_block(c, ARENA_OUT, ARENA_OUT + 0.18, a0, a1, 6.0, 6.45, n, ("out", "top", "bot"))
        for a in (a0 + 0.02, (a0 + a1) / 2, a1 - 0.02):
            h = 0.012
            _ring_block(c, ARENA_OUT, ARENA_OUT + 0.3, a - h, a + h, 0.0, 11.8, 1, ("out", "side"))
        if lod == 0:   # arcs aveugles : renfoncements sombres en plein cintre (2 par secteur)
            d = m.p("Wood_Dark")
            for k in range(2):
                am = a0 + (a1 - a0) * (k + 0.5) / 2
                hw = (a1 - a0) * 0.32
                _ring_block(d, ARENA_OUT + 0.01, ARENA_OUT + 0.02, am - hw, am + hw, 0.6, 4.4, 2, ("out",))
                for j in range(6):
                    t0, t1 = math.pi * j / 6, math.pi * (j + 1) / 6
                    rr = hw
                    b0, b1 = am - rr * math.cos(t0), am - rr * math.cos(t1)
                    lo, hi = sorted((b0, b1))
                    zt = 4.4 + 1.3 * min(math.sin(t0), math.sin(t1))
                    _ring_block(d, ARENA_OUT + 0.01, ARENA_OUT + 0.02, lo, hi, 4.4, zt + 0.15, 1, ("out",))


def p_arena_stands(spec, lod):
    """Module de gradins de l'arène (15°) : palissade de 2,6 m, neuf rangs, mur extérieur à
    arcades de 12,5 m ; dessous fermé à z = 0 (plafond des geôles creusées dessous)."""
    m = M()
    n = {0: 4, 1: 2, 2: 1}[lod]
    _arena_rows(m, -ARENA_HALF, ARENA_HALF, lod, n)
    _arena_outer_wall(m, -ARENA_HALF, ARENA_HALF, lod, n)
    return m.out()


def p_arena_gate(spec, lod):
    """Module d'entrée de l'arène (15°) : passage couvert de 5 m de large et 6 m de haut à
    travers les gradins ; gradins conservés de part et d'autre (rang par rang, au-delà des
    parois) ; piliers de gros blocs de part et d'autre à chaque bout (8 m côté piste, posés
    sur la piste ; 14 m dehors), linteaux."""
    m = M()
    n = {0: 2, 1: 1, 2: 1}[lod]
    hw = 2.5
    s = m.p("Stone_Wall")
    wood = m.p("Wood_Plank")
    r = ARENA_PISTE + 0.3
    for k in range(ARENA_ROWS):
        r1 = 23.0 + 1.5 * (k + 1)
        z1 = 2.75 + 0.95 * k
        a = math.asin(min(0.99, (hw + 0.6) / r))
        if a < ARENA_HALF - 0.005:
            for lo, hi in ((-ARENA_HALF, -a), (a, ARENA_HALF)):
                _ring_block(s, r, r1, lo, hi, 0.0, z1, n, ("top", "in", "bot", "side"))
                if lod == 0:
                    _ring_block(wood, r1 - 0.55, r1 - 0.05, lo, hi, z1, z1 + 0.06, n, ("top", "in"))
        r = r1
    eo = math.asin((hw + 0.6) / ARENA_OUT)
    _arena_outer_wall(m, -ARENA_HALF, -eo, lod, n)
    _arena_outer_wall(m, eo, ARENA_HALF, lod, n)
    blk = m.p("Rock_Ochre")
    y_in, y_out = ARENA_PIV - ARENA_PISTE, ARENA_PIV - ARENA_OUT
    # Parois et couvrement du passage (de la piste au dehors), mur au-dessus de l'entrée.
    for x in (-hw - 0.6, hw):
        box(s, (x, y_out, 0.0), (x + 0.6, y_in, 6.6))
    box(s, (-hw - 0.6, y_out, 6.0), (hw + 0.6, y_in, 6.8))
    box(s, (-hw - 0.6, y_out, 6.8), (hw + 0.6, y_out + 1.0, 11.8))
    box(m.p("Stone_Carved"), (-hw - 0.8, y_out - 0.2, 11.8), (hw + 0.8, y_out + 1.0, 12.5))
    # Piliers de gros blocs (T2 p.10) : assises irrégulières, linteau.
    rng = random.Random(spec.get("seed", 1))
    for (y0, H) in ((y_in, 8.0), (y_out - 1.6, 14.0)):
        for sx in (-1, 1):
            x0 = hw if sx > 0 else -hw - 1.7
            z = 0.0
            while z < H - 0.01:
                h = min(H - z, rng.uniform(1.1, 1.7))
                j = rng.uniform(-0.08, 0.08) if lod == 0 else 0.0
                box(blk, (x0 + j, y0 + j, z), (x0 + 1.7 - j, y0 + 1.6 - j, z + h - (0.04 if lod == 0 else 0.0)), uv=0.4)
                z += h
        box(blk, (-hw - 2.0, y0 - 0.1, H), (hw + 2.0, y0 + 1.7, H + 1.4), uv=0.4)
    return m.out()


def p_arena_foundation(spec, lod):
    """Fondations d'un module de gradins (15°), origine à leur pied : jupes de pierre de
    5,25 m sous la palissade et sous le mur extérieur ; posées par le générateur à −5,2 m
    au-dessus de la fosse des geôles (le sol creusé ne laisse aucun jour)."""
    m = M()
    n = {0: 3, 1: 2, 2: 1}[lod]
    s = m.p("Stone_Wall")
    _ring_block(s, ARENA_PISTE - 0.05, ARENA_PISTE + 0.6, -ARENA_HALF, ARENA_HALF, 0.0, 5.25, n, ("in", "out", "side"))
    _ring_block(s, ARENA_OUT - 1.0, ARENA_OUT + 0.05, -ARENA_HALF, ARENA_HALF, 0.0, 5.25, n, ("in", "out", "side"))
    return m.out()


def p_arena_post_brazier(spec, lod):
    """Poteau de bois de la palissade surmonté d'une corbeille à feu de fer (T2 p.10),
    H 4,9 m, braises."""
    m = M()
    w = m.p("Wood_Dark")
    box(w, (-0.16, -0.16, 0.0), (0.16, 0.16, 4.3))
    i = m.p("Iron")
    lathe(i, [(0.08, 4.25), (0.45, 4.6), (0.5, 4.9)], S(lod, 10))
    box(i, (-0.2, -0.2, 4.1), (0.2, 0.2, 4.3))
    if lod < 2:
        lathe(m.p("Brick_Red"), [(0.0, 4.82), (0.42, 4.85), (0.2, 5.0), (0.0, 5.05)], S(lod, 8))
    return m.out()


def p_bridge_stone_pier(spec, lod):
    """Pile de long pont (T2 p.7) : 1,6 m le long du pont (X), 6,4 m en travers, 6 m de haut
    (origine au pied) ; avant-becs triangulaires des deux côtés jusqu'à 4 m, chaperon."""
    m = M()
    s = m.p("Stone_Wall")
    c = m.p("Stone_Carved")
    box(s, (-0.8, -3.2, 0.0), (0.8, 3.2, 6.0))
    for sy in (-1, 1):
        y0 = sy * 3.2
        y1 = sy * 4.6
        pts = [Vector((-0.8, y0, 0.0)), Vector((0.8, y0, 0.0)), Vector((0.0, y1, 0.0))]
        top = [p + Vector((0, 0, 4.0)) for p in pts]
        part = s
        i = len(part.v)
        # Trois flancs du prisme et chaperon en pointe.
        for a, b in ((0, 2), (2, 1)):
            part.quad(pts[a], pts[b], top[b], top[a], [(0, 0), (1.6, 0), (1.6, 4.0), (0, 4.0)])
        apex = Vector((0.0, y0 + (y1 - y0) * 0.3, 5.2))
        for a, b in ((0, 2), (2, 1)):
            i = len(c.v)
            c.v += [top[a], top[b], apex]
            c.f.append((i, i + 1, i + 2) if sy > 0 else (i, i + 2, i + 1))
            c.uv.append([(0, 0), (1, 0), (0.5, 1)])
            c.cn.append(None)
    box(c, (-0.95, -3.35, 5.7), (0.95, 3.35, 6.0))
    return m.out()


def p_church_nave(spec, lod):
    """Nef de cathédrale gothique (T2 p.7, réinterprétation générique) : 30 m (Y) x 14 m (X),
    murs de 15 m à contreforts et lancettes, toit d'ardoise très pentu (faîte à 27 m),
    pignon de façade (−Y) à rosace, chevet à trois pans (+Y). Origine au pied, au centre."""
    m = M()
    s = m.p("Stone_Wall")
    c = m.p("Stone_Carved")
    sl = m.p("Shingle_Slate")
    W, L, H, R = 7.0, 15.0, 15.0, 27.0
    box(s, (-W, -L, 0.0), (W, L - 4.0, H), uv=0.3)
    # Chevet à trois pans (+Y).
    ch = [Vector((-W, L - 4.0, 0)), Vector((-W * 0.55, L, 0)), Vector((W * 0.55, L, 0)), Vector((W, L - 4.0, 0))]
    for a, b in zip(ch, ch[1:]):
        s.quad(a, b, b + Vector((0, 0, H)), a + Vector((0, 0, H)), [(0, 0), (1, 0), (1, 1), (0, 1)])
    # Toit : deux pans d'ardoise et croupe du chevet, pignon de façade plein.
    e = 0.6
    A0, A1 = Vector((-W - e, -L - 0.4, H - 0.3)), Vector((W + e, -L - 0.4, H - 0.3))
    B0, B1 = Vector((-W - e, L - 4.0, H - 0.3)), Vector((W + e, L - 4.0, H - 0.3))
    T0, T1 = Vector((0, -L - 0.4, R)), Vector((0, L - 4.0, R))
    sl.quad(A0, B0, T1, T0, [(0, 0), (4, 0), (4, 3), (0, 3)])
    sl.quad(B1, A1, T0, T1, [(0, 0), (4, 0), (4, 3), (0, 3)])
    apexB = Vector((0, L + 0.4, H - 0.3))
    for a, b in ((B0, T1), (T1, B1)):
        i = len(sl.v)
        sl.v += [a, apexB, b]
        sl.f.append((i, i + 1, i + 2))
        sl.uv.append([(0, 0), (1, 0), (0.5, 1)])
        sl.cn.append(None)
    i = len(s.v)
    s.v += [Vector((-W, -L, H)), Vector((W, -L, H)), Vector((0, -L, R - 0.4))]
    s.f.append((i, i + 1, i + 2))
    s.uv.append([(0, 0), (1, 0), (0.5, 1)])
    s.cn.append(None)
    # Contreforts (6 par côté) à ressauts et pinacles.
    for k in range(6):
        y = -L + 2.0 + k * 4.6
        for sx in (-1, 1):
            x0 = sx * W
            box(c, (min(x0, x0 + sx * 1.6), y - 0.5, 0.0), (max(x0, x0 + sx * 1.6), y + 0.5, H * 0.6))
            box(c, (min(x0, x0 + sx * 0.9), y - 0.45, H * 0.6), (max(x0, x0 + sx * 0.9), y + 0.45, H + 0.6))
            if lod < 2:
                _pinnacle(c, x0 + sx * 0.45, y, H + 0.6, 0.35, 2.6, lod)
    # Lancettes (verre) entre les contreforts, rosace de façade.
    if lod < 2:
        gl = m.p("Glass_Amber")
        for k in range(5):
            y = -L + 4.3 + k * 4.6
            for sx in (-1, 1):
                x = sx * (W + 0.02)
                q = [Vector((x, y - 0.9, 3.5)), Vector((x, y + 0.9, 3.5)), Vector((x, y + 0.9, 11.0)), Vector((x, y - 0.9, 11.0))]
                if sx < 0:
                    q = [q[1], q[0], q[3], q[2]]
                gl.quad(q[0], q[1], q[2], q[3], [(0, 0), (1, 0), (1, 1), (0, 1)])
        rose = [Vector((3.2 * math.cos(a), -L - 0.03, 18.5 + 3.2 * math.sin(a))) for a in [k * 2 * math.pi / S(lod, 16) for k in range(S(lod, 16))]]
        i = len(gl.v)
        gl.v += rose
        gl.f.append(tuple(range(i, i + len(rose)))[::-1])
        gl.uv.append([(0.5 + 0.5 * math.cos(k * 2 * math.pi / len(rose)), 0.5 + 0.5 * math.sin(k * 2 * math.pi / len(rose))) for k in range(len(rose))])
        gl.cn.append(None)
    # Faîtage et crête.
    box(c, (-0.15, -L - 0.4, R - 0.2), (0.15, L - 4.0, R + 0.25))
    return m.out()


def p_spire_church(spec, lod):
    """Clocher-porche à haute flèche de pierre (T2 p.7, flèche dominant le piton) : tour
    carrée de 6,4 m jusqu'à 24 m (abat-sons), galerie, flèche octogonale à crochets jusqu'à
    52 m, portail en ogive au pied (−Y). Origine au pied, au centre."""
    m = M()
    s = m.p("Stone_Wall")
    c = m.p("Stone_Carved")
    box(s, (-3.2, -3.2, 0.0), (3.2, 3.2, 24.0), uv=0.3)
    for cx in (-3.2, 3.2):
        for cy in (-3.2, 3.2):
            box(c, (cx - 0.6, cy - 0.6, 0.0), (cx + 0.6, cy + 0.6, 24.6))
            if lod < 2:
                _pinnacle(c, cx, cy, 24.6, 0.5, 3.4, lod)
    # Portail en ogive (renfoncement sombre) et abat-sons.
    d = m.p("Wood_Dark")
    box(d, (-1.4, -3.25, 0.0), (1.4, -3.21, 4.6))
    if lod < 2:
        i = len(d.v)
        d.v += [Vector((-1.4, -3.25, 4.6)), Vector((1.4, -3.25, 4.6)), Vector((0, -3.25, 6.6))]
        d.f.append((i, i + 1, i + 2))
        d.uv.append([(0, 0), (1, 0), (0.5, 1)])
        d.cn.append(None)
        for k in range(4):
            a = k * math.pi / 2
            ux, uy = math.cos(a), math.sin(a)
            ctr = Vector((ux * 3.22, uy * 3.22, 0))
            t = Vector((-uy, ux, 0))
            q = [ctr - t * 1.0 + Vector((0, 0, 16.5)), ctr + t * 1.0 + Vector((0, 0, 16.5)),
                 ctr + t * 1.0 + Vector((0, 0, 21.5)), ctr - t * 1.0 + Vector((0, 0, 21.5))]
            d.quad(q[0], q[1], q[2], q[3], [(0, 0), (1, 0), (1, 1), (0, 1)])
    box(c, (-3.7, -3.7, 24.0), (3.7, 3.7, 24.6))
    lathe(c, [(3.0, 24.6), (2.6, 27.0), (0.06, 51.0)], 8)
    if lod == 0:   # crochets sur les arêtes de la flèche
        for k in range(8):
            a = (k + 0.5) * math.pi / 4
            for j in range(5):
                z = 28.0 + j * 4.4
                r = 2.6 * (51.0 - z) / 24.0 + 0.1
                box(c, (r * math.cos(a) - 0.12, r * math.sin(a) - 0.12, z), (r * math.cos(a) + 0.12, r * math.sin(a) + 0.12, z + 0.5))
    cyl(m.p("Brass"), (0, 0, 50.6), (0, 0, 52.0), 0.1, 0.03, S(lod, 6))
    return m.out()


def p_gargoyle(spec, lod):
    """Gargouille de pierre (T2 p.10 : bête accroupie sur un toit, générique) : corps
    trapu en saillie vers −Y, gueule ouverte (gargouille d'écoulement), ailerons repliés,
    socle ; 1,5 m de long, origine au pied du socle."""
    m = M()
    s = m.p("Stone_Carved")
    box(s, (-0.3, -0.2, 0.0), (0.3, 0.4, 0.25))
    body = [Vector((0, 0.3, 0.45)), Vector((0, 0.0, 0.55)), Vector((0, -0.45, 0.6)), Vector((0, -0.95, 0.62))]
    API["tube"](s, body, [0.26, 0.3, 0.24, 0.16], S(lod, 8), 0.5, True)
    if lod < 2:
        for sx in (-1, 1):   # pattes avant et ailerons
            cyl(s, (sx * 0.18, -0.35, 0.25), (sx * 0.2, -0.45, 0.55), 0.07, 0.06, S(lod, 6))
            API["tube"](s, [Vector((sx * 0.15, 0.15, 0.7)), Vector((sx * 0.4, 0.25, 0.95)), Vector((sx * 0.35, 0.45, 1.05))],
                        [0.08, 0.05, 0.02], S(lod, 5), 0.5)
        cyl(s, (0, -0.95, 0.66), (0, -1.25, 0.6), 0.12, 0.08, S(lod, 6))   # mâchoire supérieure
        cyl(s, (0, -0.95, 0.56), (0, -1.2, 0.5), 0.08, 0.05, S(lod, 6))    # mâchoire inférieure
        API["tube"](s, [Vector((0, 0.35, 0.4)), Vector((0, 0.6, 0.3)), Vector((0, 0.75, 0.42))], [0.08, 0.05, 0.02], S(lod, 5), 0.5)
    return m.out()


def p_column_twisted_giant(spec, lod):
    """Colonne torsadée colossale (n° 238, salle du trône du palais du Magister, T2-P023-C1,
    C2) : socle mouluré carré, fût de quatre brins enroulés (une torsade et demie) autour
    d'un noyau, renflé au milieu comme sur la planche, chapiteau massif ; pierre serpentine
    verte veinée, socle et chapiteau de pierre taillée. Générique (aucun emblème) ; H 16 m."""
    m = M()
    c = m.p("Stone_Carved")
    g = m.p("Stone_Serpentine")
    box(c, (-1.8, -1.8, 0.0), (1.8, 1.8, 0.7))
    box(c, (-1.55, -1.55, 0.7), (1.55, 1.55, 1.3))
    z0, z1 = 1.3, 14.0
    lathe(g, [(0.9, z0), (0.9, z1)], S(lod, 10))
    seg = {0: 30, 1: 16, 2: 8}[lod]
    sides = {0: 6, 1: 5, 2: 3}[lod]
    for k in range(4):
        pts, radii = [], []
        for j in range(seg + 1):
            t = j / seg
            bulge = math.sin(math.pi * t)
            a = k * math.pi / 2 + t * 3.0 * math.pi
            rr = 0.8 + 0.42 * bulge
            pts.append(Vector((rr * math.cos(a), rr * math.sin(a), z0 + (z1 - z0) * t)))
            radii.append(0.5 + 0.22 * bulge)
        API["tube"](g, pts, radii, sides, 0.5, False)
    box(c, (-1.45, -1.45, z1), (1.45, 1.45, z1 + 0.8))
    box(c, (-1.8, -1.8, z1 + 0.8), (1.8, 1.8, z1 + 1.8))
    return m.out()


# ============================================================== Kendrhir (BD T1)
# n° 231-237 : enceinte de rondins de 20 m de Kendrhir (lore : « remparts en bois 20 m »),
# tours, porte, contreforts obliques, donjon à flèche (réinterprétation générique, sans
# reproduction de la citadelle des planches) et restes du siège. Références : pages du PDF
# du tome 1 (p.23, 26, 37, 39, 42). Repère des pièces d'enceinte : X le long du mur (module
# de 4 m), ligne des rondins en y = 0, +Y = EXTÉRIEUR de la ville, -Y = intérieur (chemin
# de ronde) ; étendue Y symétrique pour que le centrage de build_decor (center_xy) laisse
# la ligne des rondins à l'origine (le générateur pose la pièce sur le cercle du rempart).
_RAMPART_H = 19.2   # hauteur des fûts (pointe en plus, ~0,8 m)
_WALK_Z = 17.2      # plancher du chemin de ronde


def _tri(part, a, b, c, uv=((0, 0), (1, 0), (0.5, 1))):
    i = len(part.v)
    part.v += [Vector(a), Vector(b), Vector(c)]
    part.f.append((i, i + 1, i + 2))
    part.uv.append(list(uv))
    part.cn.append(None)


def _pyramid(part, half, z0, apex_z, uv_w=3.0):
    """Toit pyramidal carré (4 pans) de demi-côté `half`, égout à z0, faîte à apex_z."""
    cs = [Vector((-half, -half, z0)), Vector((half, -half, z0)), Vector((half, half, z0)), Vector((-half, half, z0))]
    apex = Vector((0, 0, apex_z))
    for k in range(4):
        _tri(part, cs[k], cs[(k + 1) % 4], apex, ((0, 0), (uv_w, 0), (uv_w / 2, (apex_z - z0) / 1.5)))


def _stone_footing(m, lod, rng):
    """Semelle de moellons au pied extérieur du rempart (y 0,2 à 1,6, H 0,6) : cache la base
    des fûts sur terrain irrégulier."""
    s = m.p("Stone_Wall")
    box(s, (-2.0, 0.18, 0.0), (2.0, 1.6, 0.35))
    if lod < 2:
        for k in range({0: 5, 1: 3}[lod]):
            x = -1.6 + 3.2 * k / max(1, {0: 4, 1: 2}[lod])
            box(s, (x - 0.35, 0.25, 0.3), (x + 0.35, 1.0 + rng.uniform(0, 0.4), 0.55 + rng.uniform(0, 0.15)))


def _rampart_logs(m, lod, rng, tex, broken=False):
    """Fûts jointifs du module de 4 m (pointes taillées ; `broken` : têtes rompues, 9 à 16 m)."""
    d = m.p(tex)
    n = {0: 12, 1: 7, 2: 4}[lod]
    r = 4.0 / n / 2 * 0.97
    tops = []
    for k in range(n):
        x = -2.0 + 4.0 * (k + 0.5) / n
        if broken:
            h = rng.uniform(9.0, 16.0)
            cyl(d, (x, 0, -0.3), (x, 0, h), r, r * 0.9, S(lod, 8), False)
            # tête rompue en biseau : cône court décentré
            cyl(d, (x, 0, h), (x + rng.uniform(-0.1, 0.1), rng.uniform(-0.1, 0.1), h + rng.uniform(0.3, 0.9)), r * 0.9, 0.03, S(lod, 8), False)
        else:
            h = _RAMPART_H + rng.uniform(-0.2, 0.25)
            cyl(d, (x, 0, -0.3), (x, 0, h), r, r * 0.93, S(lod, 8), False)
            cyl(d, (x, 0, h), (x, 0, h + 0.8), r * 0.93, 0.02, S(lod, 8), False)
        tops.append(h)
    return r, tops


def _rampart(spec, lod, tex):
    m = M()
    rng = random.Random(spec["seed"])
    r, _ = _rampart_logs(m, lod, rng, tex)
    dk = m.p("Wood_Dark")
    # Lisses extérieures (côté +Y) et intérieures (côté -Y) qui lient les fûts.
    for z in ((2.5, 9.0, 15.5) if lod < 2 else (9.0,)):
        box(dk, (-2.0, r, z), (2.0, r + 0.16, z + 0.3))
        box(dk, (-2.0, -r - 0.16, z), (2.0, -r, z + 0.3))
    # Chemin de ronde côté intérieur, sur poteaux, et contre-fiches.
    w = m.p("Wood_Plank")
    plank_row(w, -2.0, 2.0, -1.6, -r - 0.02, _WALK_Z - 0.1, _WALK_Z, {0: 8, 1: 4, 2: 1}[lod])
    for x in (-1.5, 1.5):
        box(dk, (x - 0.12, -1.6, 0.0), (x + 0.12, -1.36, _WALK_Z - 0.1))
        if lod < 2:
            API["tube"](dk, [Vector((x, -1.5, 0.3)), Vector((x, -r - 0.05, 8.5))], [0.08, 0.08], 4)
    _stone_footing(m, lod, rng)
    return m.out()


def p_rampart_wood(spec, lod):
    """Rempart de rondins de 20 m, bois grisé d'origine (module 4 m, n° 231)."""
    return _rampart(spec, lod, "Wood_Weathered")


def p_rampart_wood_new(spec, lod):
    """Rempart de rondins de 20 m reconstruit, bois neuf (module 4 m, n° 231)."""
    return _rampart(spec, lod, "Wood_Fresh")


def p_rampart_wood_burnt(spec, lod):
    """Pan de rempart incendié (n° 232) : fûts calcinés aux têtes rompues (9 à 16 m), sans
    chemin de ronde ; une poutre effondrée appuyée côté intérieur."""
    m = M()
    rng = random.Random(spec["seed"])
    r, tops = _rampart_logs(m, lod, rng, "Wood_Charred", broken=True)
    c = m.p("Wood_Charred")
    for z in ((2.5, 7.5) if lod < 2 else (5.0,)):
        box(c, (-2.0, r, z), (2.0, r + 0.16, z + 0.3))
        box(c, (-2.0, -r - 0.16, z), (2.0, -r, z + 0.3))
    if lod < 2:
        # Poteau du chemin de ronde tombé contre le mur (intérieur).
        API["tube"](c, [Vector((-0.8, -1.6, 0.1)), Vector((0.6, -r - 0.1, min(tops) - 0.5))], [0.12, 0.1], 5)
    _stone_footing(m, lod, rng)
    if lod == 0:
        box(m.p("Wood_Charred"), (-1.2, -1.55, 0.0), (1.2, -1.15, 0.22))  # planches tombées au pied
    return m.out()


def p_rampart_wood_breach(spec, lod):
    """Brèche du rempart (n° 232) : souches calcinées (0,3 à 2,2 m) et deux fûts abattus en
    travers (franchissable : posé sans collision par le générateur)."""
    m = M()
    rng = random.Random(spec["seed"])
    c = m.p("Wood_Charred")
    n = {0: 12, 1: 7, 2: 4}[lod]
    r = 4.0 / n / 2 * 0.97
    for k in range(n):
        x = -2.0 + 4.0 * (k + 0.5) / n
        h = rng.uniform(0.3, 2.2) if k not in (0, n - 1) else 2.1
        cyl(c, (x, 0, -0.3), (x, 0, h), r, r * 0.9, S(lod, 7), False)
        cyl(c, (x, 0, h), (x, 0, h + 0.2), r * 0.9, 0.04, S(lod, 7), False)
    for (x0, x1, a) in ((-1.2, 0.9, 0.2), (1.1, -0.6, -0.25)):
        cyl(c, (x0, -3.0, 0.2), (x1, 3.0, 0.2 + a), 0.18, 0.16, S(lod, 8))
    if lod < 2:
        s = m.p("Stone_Wall")
        for k in range({0: 6, 1: 3}[lod]):
            x, y = rng.uniform(-1.8, 1.8), rng.uniform(-1.4, 1.4)
            box(s, (x - 0.3, y - 0.25, 0.0), (x + 0.3, y + 0.25, rng.uniform(0.2, 0.4)))
    return m.out()


def _tower_shaft(m, lod, tex, half, z_top, rng, broken=False):
    """Fût de tour carré en planches verticales et poteaux d'angle ; `broken` : têtes de
    planches arrachées à des hauteurs variables autour de z_top."""
    w = m.p(tex)
    n = {0: 10, 1: 5, 2: 2}[lod]
    for side in range(4):
        xf = Matrix.Rotation(side * math.pi / 2, 4, "Z")
        for k in range(n):
            x0 = -half + 2 * half * k / n + 0.01
            x1 = -half + 2 * half * (k + 1) / n - 0.01
            top = z_top + (rng.uniform(-3.5, 0.5) if broken else 0.0)
            box(w, (x0, -half - 0.08, 0.0), (x1, -half, top), 1.0, xf)
    d = m.p("Wood_Charred" if broken else "Wood_Dark")
    for (x, y) in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
        box(d, (x * half - 0.22, y * half - 0.22, 0.0), (x * half + 0.22, y * half + 0.22, z_top - (1.5 if broken else 0.0)))
    return w, d


def p_tower_rampart_wood(spec, lod):
    """Tour carrée de rempart en bois (n° 233) : 6 x 6 m, fût de planches à poteaux d'angle,
    hourd en encorbellement (21-23,5 m) percé d'archères, toit pyramidal de bardeaux (28 m)."""
    m = M()
    rng = random.Random(spec["seed"])
    half = 3.0
    w, d = _tower_shaft(m, lod, "Wood_Weathered", half, 21.0, rng)
    # Hourd : plancher débordant, parois de planches, corbeaux.
    hh = 3.5
    box(d, (-hh, -hh, 21.0), (hh, hh, 21.25))
    for side in range(4):
        xf = Matrix.Rotation(side * math.pi / 2, 4, "Z")
        box(w, (-hh, -hh - 0.08, 21.25), (hh, -hh + 0.02, 23.5), 1.0, xf)
        if lod < 2:
            for x in (-2.2, 0.0, 2.2):   # corbeaux sous le hourd
                box(d, (x - 0.12, -hh, 20.4), (x + 0.12, -half, 21.0), 1.0, xf)
        if lod == 0:
            for x in (-1.6, 0.0, 1.6):   # archères (fentes sombres)
                box(m.p("Wood_Charred"), (x - 0.08, -hh - 0.1, 22.0), (x + 0.08, -hh - 0.09, 23.0), 1.0, xf)
            for z in (8.0, 14.0):
                box(m.p("Wood_Charred"), (-0.08, -half - 0.1, z), (0.08, -half - 0.09, z + 1.1), 1.0, xf)
    _pyramid(m.p("Shingle"), hh + 0.25, 23.5, 28.0)
    if lod < 2:
        cyl(m.p("Iron"), (0, 0, 27.9), (0, 0, 28.6), 0.035, 0.02, 5)
    return m.out()


def p_tower_rampart_wood_ruined(spec, lod):
    """Tour de rempart étêtée par l'incendie (n° 233) : fût calciné rompu vers 13-16 m, sans
    toit, échafaudage de bois neuf côté intérieur (-Y), éboulis de planches côté extérieur."""
    m = M()
    rng = random.Random(spec["seed"])
    half = 3.0
    _tower_shaft(m, lod, "Wood_Charred", half, 15.5, rng, broken=True)
    f = m.p("Wood_Fresh")
    # Échafaudage : 3 perches, 3 lisses, 2 platelages (côté intérieur).
    ys = -half - 0.4
    for x in (-2.6, 0.0, 2.6):
        cyl(f, (x, ys, 0.0), (x, ys, 15.0), 0.07, 0.06, S(lod, 6))
    for z in ((4.0, 8.5, 13.0) if lod < 2 else (8.5,)):
        cyl(f, (-2.8, ys, z), (2.8, ys, z), 0.05, 0.05, S(lod, 5))
        if lod < 2:
            plank_row(f, -2.6, 2.6, ys - 0.5, ys + 0.3, z - 0.06, z, 3 if lod == 0 else 1)
    # Éboulis de planches calcinées au pied extérieur (+Y), symétrique de l'échafaudage.
    c = m.p("Wood_Charred")
    for k in range({0: 5, 1: 3, 2: 1}[lod]):
        x = rng.uniform(-2.2, 2.2)
        box(c, (-1.4, -0.1, 0), (1.4, 0.1, 0.12), 1.0,
            Matrix.Translation((x, half + 0.4 + rng.uniform(0, 0.4), 0.06 * k)) @ Matrix.Rotation(rng.uniform(-0.6, 0.6), 4, "Z"))
    return m.out()


def p_gate_rampart_wood(spec, lod):
    """Porte du rempart de bois (n° 234), entre deux tours : passage de 8 m (sous linteau à
    6,6 m, praticable par un nain comme par un démon ailé), mur de planches et chemin de
    ronde au-dessus, vantaux ouverts vers l'intérieur (-Y), seuil de planches à l'extérieur
    (+Y). Posée sans collision : le passage reste libre."""
    m = M()
    rng = random.Random(spec["seed"])
    hw = 4.2
    w = m.p("Wood_Weathered")
    d = m.p("Wood_Dark")
    # Linteau (poutre double) et mur de fûts au-dessus.
    box(d, (-hw, -0.35, 6.6), (hw, 0.35, 7.2))
    n = {0: 14, 1: 8, 2: 4}[lod]
    r = 2 * hw / n / 2 * 0.97
    for k in range(n):
        x = -hw + 2 * hw * (k + 0.5) / n
        h = _RAMPART_H + rng.uniform(-0.2, 0.25)
        cyl(w, (x, 0, 7.2), (x, 0, h), r, r * 0.93, S(lod, 8), False)
        cyl(w, (x, 0, h), (x, 0, h + 0.8), r * 0.93, 0.02, S(lod, 8), False)
    plank_row(m.p("Wood_Plank"), -hw, hw, -1.6, -r - 0.02, _WALK_Z - 0.1, _WALK_Z, {0: 8, 1: 4, 2: 1}[lod])
    # Bretèche (avancée) au-dessus du passage, côté extérieur.
    box(w, (-1.6, r, 9.0), (1.6, 1.5, 9.2))
    box(w, (-1.6, 1.4, 9.2), (1.6, 1.5, 11.2))
    for x in (-1.6, 1.6):
        box(w, (x - 0.06, r, 9.2), (x + 0.06, 1.5, 11.2))
    # Vantaux ouverts à 78° vers l'intérieur, pivots en x = ±(hw - 0,2).
    a = math.radians(78)
    for s in (-1, 1):
        hinge = Vector((s * (hw - 0.2), -0.4, 0.0))
        xf = Matrix.Translation(hinge) @ Matrix.Rotation(s * a, 4, "Z")
        nl = {0: 6, 1: 3, 2: 1}[lod]
        for k in range(nl):
            x0 = -s * 4.0 * k / nl
            x1 = -s * 4.0 * (k + 1) / nl
            box(w, (min(x0, x1) + 0.01, -0.1, 0.0), (max(x0, x1) - 0.01, 0.0, 6.3), 1.0, xf)
        for z in (0.6, 3.1, 5.6):
            box(d, (min(0, -s * 4.0), -0.16, z), (max(0, -s * 4.0), -0.1, z + 0.22), 1.0, xf)
    # Seuil de planches à l'extérieur (symétrie de l'emprise ; non bloquant).
    plank_row(m.p("Wood_Plank"), -2.6, 2.6, 0.4, 4.1, 0.0, 0.06, {0: 6, 1: 3, 2: 1}[lod])
    return m.out()


def p_rampart_buttress_wood(spec, lod):
    """Contrefort oblique massif (n° 235) : caisson de rondins incliné contre la face
    extérieure du rempart (BD T1 p.37). Emprise 3,6 x 6 m, appui au mur en y = -3 (13 m de
    haut), pied en y = +3 ; le générateur le pose devant chaque pan sain."""
    m = M()
    w = m.p("Wood_Weathered")
    d = m.p("Wood_Dark")
    hx, y0, y1, z0, z1 = 1.8, -3.0, 3.0, 13.0, 0.8
    # Rondins posés dans la pente (dessus), de bas en haut.
    n = {0: 9, 1: 5, 2: 3}[lod]
    rr = 2 * hx / n / 2 * 0.95
    for k in range(n):
        x = -hx + 2 * hx * (k + 0.5) / n
        cyl(w, (x, y1, z1), (x, y0, z0), rr, rr * 0.92, S(lod, 7), False)
    # Flancs de planches et face avant.
    for x in (-hx, hx):
        _quad(w, (x, y0, 0.0), (x, y1, 0.0), (x, y1, z1), (x, y0, z0), ((0, 0), (6, 0), (6, 0.8), (0, 13)))
    _quad(w, (-hx, y1, 0.0), (hx, y1, 0.0), (hx, y1, z1), (-hx, y1, z1), ((0, 0), (3.6, 0), (3.6, 0.8), (0, 0.8)))
    # Moises horizontales et tirants.
    if lod < 2:
        for t in (0.25, 0.55, 0.85):
            y = y1 + (y0 - y1) * t
            z = z1 + (z0 - z1) * t
            box(d, (-hx - 0.1, y - 0.15, z + rr - 0.05), (hx + 0.1, y + 0.15, z + rr + 0.25))
    return m.out()


def _keep(spec, lod, site):
    """Donjon à flèche (n° 236), réinterprétation générique du point haut de la ville :
    socle de moellons 14 x 14 m (9 m), deux niveaux de pans de bois, galerie en
    encorbellement (15-19 m), toit pyramidal de bardeaux, flèche octogonale (38 m).
    `site` : flèche en reconstruction (charpente nue, bas seulement couvert, échafaudage)."""
    m = M()
    s = m.p("Stone_Wall")
    box(s, (-7.0, -7.0, 0.0), (7.0, 7.0, 9.0))
    box(m.p("Stone_Carved"), (-7.25, -7.25, 0.0), (7.25, 7.25, 0.8))
    box(m.p("Stone_Carved"), (-7.2, -7.2, 8.8), (7.2, 7.2, 9.1))
    d = m.p("Wood_Dark")
    p = m.p("Plaster")
    # Étage de pans de bois (9-15 m) : enduit entre poteaux.
    box(p, (-6.8, -6.8, 9.1), (6.8, 6.8, 15.0))
    if lod < 2:
        for side in range(4):
            xf = Matrix.Rotation(side * math.pi / 2, 4, "Z")
            for x in (-6.8, -4.0, -1.4, 1.4, 4.0, 6.8):
                box(d, (x - 0.15, -6.95, 9.1), (x + 0.15, -6.8, 15.0), 1.0, xf)
            box(d, (-6.8, -6.95, 11.9), (6.8, -6.8, 12.15), 1.0, xf)
            if lod == 0:   # fenêtres à petits carreaux (sans motif)
                for x in (-2.7, 2.7):
                    box(m.p("Glass_Clear"), (x - 0.6, -6.97, 12.6), (x + 0.6, -6.95, 14.2), 1.0, xf)
    # Galerie en encorbellement (15-19 m) : plancher débordant sur corbeaux, planches.
    g = 7.8
    box(d, (-g, -g, 15.0), (g, g, 15.3))
    w = m.p("Wood_Plank")
    for side in range(4):
        xf = Matrix.Rotation(side * math.pi / 2, 4, "Z")
        box(w, (-g, -g - 0.08, 15.3), (g, -g + 0.02, 19.0), 1.0, xf)
        if lod < 2:
            for x in (-5.5, -2.0, 2.0, 5.5):
                box(d, (x - 0.15, -g, 14.2), (x + 0.15, -6.8, 15.0), 1.0, xf)
        if lod == 0:
            for x in (-4.5, 0.0, 4.5):
                box(m.p("Glass_Clear"), (x - 0.7, -g - 0.1, 16.6), (x + 0.7, -g - 0.09, 18.2), 1.0, xf)
    # Toit pyramidal de bardeaux.
    _pyramid(m.p("Shingle"), g + 0.5, 19.0, 27.0, 4.0)
    # Flèche octogonale.
    n = S(lod, 8)
    if not site:
        cyl(m.p("Shingle_Slate"), (0, 0, 24.5), (0, 0, 37.6), 2.2, 0.05, n, False)
        cyl(m.p("Iron"), (0, 0, 37.4), (0, 0, 38.4), 0.05, 0.02, 5)
    else:
        # Bas de la flèche recouvert (bardeaux neufs), haut en charpente nue + échafaudage.
        cyl(m.p("Shingle_Slate"), (0, 0, 24.5), (0, 0, 29.0), 2.2, 1.45, n, False)
        f = m.p("Wood_Fresh")
        for k in range(n):
            a = 2 * math.pi * k / n
            cyl(f, (1.45 * math.cos(a), 1.45 * math.sin(a), 29.0), (0.05 * math.cos(a), 0.05 * math.sin(a), 37.6), 0.07, 0.05, 4, False)
        if lod < 2:
            for z, rad in ((31.5, 1.05), (34.0, 0.62)):
                cyl(f, (0, 0, z), (0, 0, z + 0.12), rad, rad, n, False)
        for k in range(4 if lod < 2 else 2):
            a = math.pi / 4 + k * math.pi / 2 * (1 if lod < 2 else 2)
            x, y = 3.0 * math.cos(a), 3.0 * math.sin(a)
            cyl(f, (x, y, 22.0), (x, y, 36.0), 0.08, 0.07, 5, False)
        if lod < 2:
            for z in (26.0, 30.0, 34.0):
                for k in range(4):
                    a0, a1 = math.pi / 4 + k * math.pi / 2, math.pi / 4 + (k + 1) * math.pi / 2
                    cyl(f, (3.0 * math.cos(a0), 3.0 * math.sin(a0), z), (3.0 * math.cos(a1), 3.0 * math.sin(a1), z), 0.05, 0.05, 4, False)
    # Porte (décor) sur la face +Y.
    box(d, (-1.3, 7.0, 0.8), (1.3, 7.12, 4.2))
    return m.out()


def p_keep_timber_spire(spec, lod):
    return _keep(spec, lod, False)


def p_keep_timber_spire_site(spec, lod):
    return _keep(spec, lod, True)


def _recolor(src_parts, m, xf, mapping):
    """Fusionne des parties dans m en remplaçant leurs matériaux (mapping tex -> tex)."""
    for p in src_parts:
        tex = p.mat.name.replace("MI_Decor_", "")
        pm = m.p(mapping.get(tex, tex))
        off = len(pm.v)
        pm.v += [xf @ Vector(v) for v in p.v]
        pm.f += [tuple(i + off for i in f) for f in p.f]
        pm.uv += p.uv
        pm.cn += p.cn


def p_siege_tower_wreck(spec, lod):
    """Tour de siège effondrée et calcinée (n° 237), couchée au sol (~16 x 5,5 m)."""
    m = M()
    burnt = {"Wood_Plank": "Wood_Charred", "Wood_Dark": "Wood_Charred", "Iron": "Iron"}
    tower = p_siege_tower(spec, lod)
    xf = Matrix.Translation((0, -8.0, 2.55)) @ Matrix.Rotation(math.radians(-88), 4, "X")
    _recolor(tower, m, xf, burnt)
    if lod < 2:
        rng = random.Random(spec["seed"])
        c = m.p("Wood_Charred")
        for k in range({0: 6, 1: 3}[lod]):
            box(c, (-1.5, -0.12, 0), (1.5, 0.12, 0.1), 1.0,
                Matrix.Translation((rng.uniform(-3.5, 3.5), rng.uniform(-6.0, 6.0), 0.0)) @ Matrix.Rotation(rng.uniform(0, 3), 4, "Z"))
    return m.out()


def p_catapult_burnt(spec, lod):
    """Mangonneau brûlé et affaissé sur un flanc (n° 237)."""
    m = M()
    burnt = {"Wood_Dark": "Wood_Charred", "Wood_Plank": "Wood_Charred", "Wood_Weathered": "Wood_Charred"}
    cat = p_catapult(spec, lod)
    xf = Matrix.Translation((0, 0, -0.12)) @ Matrix.Rotation(math.radians(9), 4, "X")
    _recolor(cat, m, xf, burnt)
    return m.out()


# ============================================================ boîte à outils, lot C1
# Objets porteurs de jeu des donjons (demande du propriétaire du 07/12/2026 : inventaire
# de décors de donjon). Familles génériques, sans référence à une planche : `ref` du
# registre = « GD boîte à outils C1 ». Face avant vers +Y, origine au sol, au centre.
def _tb_extrude(part, poly, z0, z1, uv=1.0):
    """Prisme droit d'un polygone CONVEXE `poly` [(x, y)…] donné en sens trigonométrique
    vu du dessus, de z0 à z1 : flancs, dessus et dessous."""
    n = len(poly)
    for i in range(n):
        (ax, ay), (bx, by) = poly[i], poly[(i + 1) % n]
        e = math.hypot(bx - ax, by - ay)
        _quad(part, (ax, ay, z0), (bx, by, z0), (bx, by, z1), (ax, ay, z1),
              ((0, z0 * uv), (e * uv, z0 * uv), (e * uv, z1 * uv), (0, z1 * uv)))
    for z, order in ((z1, range(n)), (z0, range(n - 1, -1, -1))):
        i = len(part.v)
        part.v += [Vector((poly[k][0], poly[k][1], z)) for k in order]
        part.f.append(tuple(range(i, i + n)))
        part.uv.append([(poly[k][0] * uv, poly[k][1] * uv) for k in order])
        part.cn.append(None)
    part.smooth = False


def _tb_ring(part, c, r, t, sides, axis="y"):
    """Anneau (tore approché par un tube fermé) de rayon r, section t, d'axe X ou Y."""
    pts = []
    for k in range(sides + 1):
        a = 2 * math.pi * k / sides
        pts.append(Vector(c) + (Vector((math.cos(a) * r, 0, math.sin(a) * r)) if axis == "y"
                                else Vector((0, math.cos(a) * r, math.sin(a) * r))))
    API["tube"](part, pts, [t] * len(pts), 4)


def _tb_lathe(part, profile, sides, uv=1.0, at=(0.0, 0.0)):
    """Révolution autour de Z d'un profil [(r, z), ...] centré en `at`, SÛRE pour les profils
    qui reviennent sur eux-mêmes (bord puis intérieur d'une vasque, anneau plat, disque) :
    `lathe` (un tube suivi le long de Z) croise ses faces dès que le profil redescend. La
    face regarde à gauche du sens de parcours : monter dehors puis redescendre dedans donne
    l'extérieur ET l'intérieur visibles. Un rayon nul ferme le profil en éventail."""
    ax, ay = at
    run = 0.0
    for (r0, z0), (r1, z1) in zip(profile[:-1], profile[1:]):
        seg = math.hypot(r1 - r0, z1 - z0)
        if seg < 1e-9:
            continue
        for k in range(sides):
            a0, a1 = 2 * math.pi * k / sides, 2 * math.pi * (k + 1) / sides
            c0, s0, c1, s1 = math.cos(a0), math.sin(a0), math.cos(a1), math.sin(a1)
            u0, u1 = k / sides * 2 * uv, (k + 1) / sides * 2 * uv
            p00 = Vector((ax + c0 * r0, ay + s0 * r0, z0))
            p01 = Vector((ax + c1 * r0, ay + s1 * r0, z0))
            p10 = Vector((ax + c0 * r1, ay + s0 * r1, z1))
            p11 = Vector((ax + c1 * r1, ay + s1 * r1, z1))
            i = len(part.v)
            if r0 < 1e-6:
                part.v += [p00, p11, p10]
                part.uv.append([(u0, run * uv), (u1, (run + seg) * uv), (u0, (run + seg) * uv)])
            elif r1 < 1e-6:
                part.v += [p00, p01, p10]
                part.uv.append([(u0, run * uv), (u1, run * uv), (u0, (run + seg) * uv)])
            else:
                part.v += [p00, p01, p11, p10]
                part.uv.append([(u0, run * uv), (u1, run * uv), (u1, (run + seg) * uv), (u0, (run + seg) * uv)])
            part.f.append(tuple(range(i, len(part.v))))
            part.cn.append(None)
        run += seg


def _tb_part(spec):
    """Pièce demandée par le registre : (fixe, mobile). Objet entier si `part` est absent.
    Les objets à deux états (levier, trappe, coffre) existent en trois meshes : l'objet
    entier (décor fixe), sa partie fixe (`part: base`) et sa partie mobile (`part: mobile`),
    toutes dans le MÊME repère, pour que le jeu fasse pivoter la partie mobile sur sa
    charnière (docs/world/BOITE_A_OUTILS.md, « Objets à deux états »)."""
    part = spec.get("part")
    return part != "mobile", part != "base"


def p_tb_lever_floor(spec, lod):
    """Levier au sol : socle de pierre, joues de fer, bras incliné, poignée de bois.
    Cote : 0,6 x 0,45 x 1,1 m. Le bras penche de 24° vers +Y (repos) ; activé, il
    bascule de 48° autour de l'axe X passant par (0, 0, 0,33) et penche vers -Y."""
    m = M()
    st, fe, wd = m.p("Stone_Carved"), m.p("Iron"), m.p("Wood_Dark")
    fixed, mobile = _tb_part(spec)
    if fixed:
        box(st, (-0.30, -0.22, 0.0), (0.30, 0.22, 0.10), 0.6)
        box(st, (-0.25, -0.18, 0.10), (0.25, 0.18, 0.22), 0.6)
        for x in (-0.09, 0.07):
            box(fe, (x, -0.13, 0.22), (x + 0.02, 0.13, 0.40))
        cyl(fe, (-0.12, 0, 0.33), (0.12, 0, 0.33), 0.03, 0.03, S(lod, 8))
        if lod < 2:
            for x in (-0.24, 0.24):
                for y in (-0.16, 0.16):
                    box(fe, (x - 0.015, y - 0.015, 0.10), (x + 0.015, y + 0.015, 0.115))
    if not mobile:
        return m.out()
    tilt = Matrix.Translation((0, 0, 0.33)) @ Matrix.Rotation(math.radians(-24), 4, "X")
    box(fe, (-0.022, -0.022, 0.0), (0.022, 0.022, 0.58), 1.0, tilt)
    top = tilt @ Vector((0, 0, 0.58))
    end = tilt @ Vector((0, 0, 0.78))
    cyl(wd, top, end, 0.036, 0.032, S(lod, 8))
    if lod < 2:
        cyl(fe, end, end + (end - top).normalized() * 0.03, 0.04, 0.03, S(lod, 8))
    return m.out()


def p_tb_pressure_plate(spec, lod):
    """Dalle de pression : meule de pierre ronde sertie dans une couronne de pavés, moyeu
    en léger relief, huit rayons de fer incrustés. Forme ronde voulue (retour du
    propriétaire, 07/12/2026 : la première version, carrée à quartiers et clous, rappelait
    trop un autre jeu). Cote : 1,5 x 1,5 x 0,1 m."""
    m = M()
    st, pl, fe = m.p("Stone_Wall"), m.p("Rock_Grey"), m.p("Iron")
    sides = S(lod, 16)
    lathe(st, [(0.75, 0.0), (0.75, 0.05), (0.72, 0.06), (0.6, 0.06)], sides, 0.8)
    lathe(pl, [(0.6, 0.06), (0.6, 0.075), (0.575, 0.085), (0.001, 0.085)], sides, 0.8)
    if lod < 2:
        lathe(pl, [(0.2, 0.085), (0.18, 0.1), (0.001, 0.1)], S(lod, 10), 0.8)
        for k in range(8):
            xf = Matrix.Rotation(k * math.pi / 4, 4, "Z")
            box(fe, (0.23, -0.014, 0.08), (0.53, 0.014, 0.09), 1.0, xf)
    return m.out()


def p_tb_stake_trap(spec, lod):
    """Pieux de défense (trou de loup comblé) : butte de pierraille hérissée de pieux de
    bois épointés et durcis au feu, plantés en désordre et penchés vers l'extérieur.
    Remplace le piège à pointes de fer sur plaque (retour du propriétaire, 07/12/2026).
    Cote : 2,4 x 2,4 x 1,3 m environ (désordre tiré de la graine)."""
    m = M()
    rk, wd, ch = m.p("Rock_Grey"), m.p("Wood_Weathered"), m.p("Wood_Charred")
    rng = random.Random(spec["seed"])
    lathe(rk, [(1.0, 0.0), (0.85, 0.12), (0.45, 0.22), (0.001, 0.25)], S(lod, 12), 0.6)
    n = {0: 13, 1: 9, 2: 6}[lod]
    sd = {0: 6, 1: 5, 2: 3}[lod]
    for k in range(n):
        a = 2 * math.pi * k / n + rng.uniform(-0.25, 0.25)
        d = 0.0 if k == 0 else rng.uniform(0.3, 0.8)
        lean = rng.uniform(0.0, 0.12) if k == 0 else rng.uniform(0.25, 0.7)
        ln = rng.uniform(0.9, 1.25)
        r = rng.uniform(0.045, 0.065)
        b = Vector((math.cos(a) * d, math.sin(a) * d, 0.05))
        u = Vector((math.cos(a) * math.sin(lean), math.sin(a) * math.sin(lean), math.cos(lean)))
        API["tube"](wd, [b, b + u * ln * 0.78], [r, r * 0.9], sd)
        API["tube"](ch, [b + u * ln * 0.78, b + u * ln], [r * 0.9, 0.006], sd)
    if lod < 2:
        for k in range(7):
            a = rng.uniform(0, 2 * math.pi)
            sz = rng.uniform(0.1, 0.2)
            xf = Matrix.Translation((math.cos(a) * 0.95, math.sin(a) * 0.95, sz * 0.3)) @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z")
            box(rk, (-sz, -sz * 0.7, -sz * 0.3), (sz, sz * 0.7, sz * 0.5), 0.8, xf)
    return m.out()


def p_tb_cheval_de_frise(spec, lod):
    """Cheval de frise : fût de bois porté par des pieux croisés qui le traversent, pointes
    en l'air de part et d'autre, deux frettes de fer. Barre un couloir ou une brèche.
    Remplace le panneau mural à pointes (retour du propriétaire, 07/12/2026).
    Cote : 2,8 x 2,1 x 1,45 m."""
    m = M()
    wd, st, fe = m.p("Wood_Dark"), m.p("Wood_Weathered"), m.p("Iron")
    zc = 0.72
    cyl(wd, (-1.4, 0, zc), (1.4, 0, zc), 0.115, 0.115, S(lod, 10))
    n = {0: 8, 1: 6, 2: 4}[lod]
    sd = {0: 6, 1: 5, 2: 3}[lod]
    c, sn = math.cos(math.radians(42)), math.sin(math.radians(42))
    for k in range(n):
        x = -1.2 + 2.4 * k / (n - 1)
        sy = 1 if k % 2 == 0 else -1
        u = Vector((0, sy * sn, c))
        o = Vector((x, 0, zc))
        lo, hi = o - u * (zc / c), o + u * 0.98
        API["tube"](st, [lo, o + u * 0.74], [0.05, 0.045], sd)
        API["tube"](st, [o + u * 0.74, hi], [0.045, 0.006], sd)
    if lod < 2:
        for x in (-1.32, 1.32):
            cyl(fe, (x - 0.04, 0, zc), (x + 0.04, 0, zc), 0.125, 0.125, S(lod, 10), False)
    return m.out()


def p_tb_trapdoor(spec, lod):
    """Trappe au sol : cadre de pierre, vantail de planches ferré, anneau de levage.
    Cote : 1,6 x 1,6 x 0,19 m. Charnières le long de X = -0,72 : ouvert, le vantail pivote de
    105° autour de l'axe Y passant par (-0,72, 0, 0,075) et se rabat vers -X."""
    m = M()
    fixed, mobile = _tb_part(spec)
    if fixed:
        st = m.p("Stone_Wall")
        for (x0, x1, y0, y1) in ((-0.8, 0.8, -0.8, -0.65), (-0.8, 0.8, 0.65, 0.8),
                                 (-0.8, -0.65, -0.65, 0.65), (0.65, 0.8, -0.65, 0.65)):
            box(st, (x0, y0, 0.0), (x1, y1, 0.07), 0.8)
        if spec.get("part") == "base":   # fond sombre du puits, visible trappe ouverte
            box(m.p("Wood_Charred"), (-0.65, -0.65, 0.0), (0.65, 0.65, 0.01), 0.8)
    if not mobile:
        return m.out()
    wd, fe = m.p("Wood_Plank"), m.p("Iron")
    plank_row(wd, -0.65, 0.65, -0.65, 0.65, 0.0, 0.06, {0: 6, 1: 3, 2: 1}[lod], "x", 0.008)
    if lod < 2:
        for y in (-0.42, 0.42):
            box(fe, (-0.67, y - 0.05, 0.06), (0.67, y + 0.05, 0.075))
            if lod == 0:
                for x in (-0.55, -0.2, 0.2, 0.55):
                    cyl(fe, (x, y, 0.075), (x, y, 0.09), 0.018, 0.012, 5)
        for y in (-0.42, 0.42):
            cyl(fe, (-0.72, y - 0.1, 0.075), (-0.72, y + 0.1, 0.075), 0.03, 0.03, S(lod, 6))
        box(fe, (0.40, -0.05, 0.06), (0.52, 0.05, 0.08))
        _tb_ring(fe, (0.46, 0.0, 0.115), 0.07, 0.012, S(lod, 10), "x")
    return m.out()


def p_tb_floor_grate(spec, lod):
    """Grille au sol : cadre de pierre, barreaux de fer plats et deux traverses.
    Cote : 1,5 x 1,5 x 0,09 m."""
    m = M()
    st, fe = m.p("Stone_Wall"), m.p("Iron")
    for (x0, x1, y0, y1) in ((-0.75, 0.75, -0.75, -0.62), (-0.75, 0.75, 0.62, 0.75),
                             (-0.75, -0.62, -0.62, 0.62), (0.62, 0.75, -0.62, 0.62)):
        box(st, (x0, y0, 0.0), (x1, y1, 0.07), 0.8)
    box(st, (-0.62, -0.62, 0.0), (0.62, 0.62, 0.012), 0.8)   # fond sombre du puits
    n = {0: 9, 1: 6, 2: 4}[lod]
    for k in range(n):
        x = -0.55 + 1.1 * k / (n - 1)
        box(fe, (x - 0.022, -0.64, 0.045), (x + 0.022, 0.64, 0.085))
    for y in (-0.3, 0.3):
        box(fe, (-0.64, y - 0.025, 0.035), (0.64, y + 0.025, 0.075))
    return m.out()


def p_tb_winch(spec, lod):
    """Treuil : deux chevalets de bois, tambour, corde enroulée, manivelle de fer.
    Cote : 1,8 x 1,0 x 1,25 m."""
    m = M()
    wd, rp, fe = m.p("Wood_Weathered"), m.p("Rope"), m.p("Iron")
    for x in (-0.7, 0.7):
        box(wd, (x - 0.06, -0.5, 0.0), (x + 0.06, 0.5, 0.1))
        for sy in (-1, 1):
            xf = Matrix.Translation((x, sy * 0.42, 0.08)) @ Matrix.Rotation(math.radians(sy * 22), 4, "X")
            box(wd, (-0.05, -0.05, 0.0), (0.05, 0.05, 1.05), 1.0, xf)
        box(wd, (x - 0.07, -0.09, 0.86), (x + 0.07, 0.09, 1.02))
    box(wd, (-0.7, -0.04, 0.2), (0.7, 0.04, 0.28))
    cyl(wd, (-0.62, 0, 0.94), (0.62, 0, 0.94), 0.14, 0.14, S(lod, 12))
    cyl(rp, (-0.38, 0, 0.94), (0.38, 0, 0.94), 0.175, 0.175, S(lod, 12), False)
    if lod < 2:
        for x in (-0.4, 0.4):
            cyl(wd, (x - 0.02, 0, 0.94), (x + 0.02, 0, 0.94), 0.22, 0.22, S(lod, 12))
        cyl(rp, (0.1, 0.17, 0.94), (0.1, 0.19, 0.05), 0.018, 0.018, 4, False)
    cyl(fe, (0.62, 0, 0.94), (0.88, 0, 0.94), 0.022, 0.022, S(lod, 6))
    box(fe, (0.88, -0.02, 0.9), (0.91, 0.02, 1.26))                       # bras de manivelle
    cyl(wd, (0.91, 0, 1.22), (1.1, 0, 1.22), 0.028, 0.028, S(lod, 6))
    return m.out()


def p_tb_pendulum_axe(spec, lod):
    """Hache oscillante sur portique : deux montants, traverse, tige de fer et lame en
    croissant, figée en bout de course. Cote : 3,2 x 0,5 x 4,3 m."""
    m = M()
    wd, fe = m.p("Wood_Dark"), m.p("Iron")
    for x in (-1.45, 1.45):
        box(wd, (x - 0.12, -0.12, 0.0), (x + 0.12, 0.12, 4.1))
        box(wd, (x - 0.2, -0.25, 0.0), (x + 0.2, 0.25, 0.18))
        if lod < 2:
            sx = 1 if x < 0 else -1
            xf = Matrix.Translation((x + sx * 0.12, 0, 3.3)) @ Matrix.Rotation(math.radians(sx * 45), 4, "Y")
            box(wd, (-0.05, -0.06, 0.0), (0.05, 0.06, 0.85), 1.0, xf)
    box(wd, (-1.6, -0.14, 4.06), (1.6, 0.14, 4.3))
    cyl(fe, (0, -0.2, 4.0), (0, 0.2, 4.0), 0.05, 0.05, S(lod, 8))
    swing = Matrix.Translation((0, 0, 4.0)) @ Matrix.Rotation(math.radians(24), 4, "Y")
    box(fe, (-0.03, -0.03, -2.75), (0.03, 0.03, 0.0), 1.0, swing)
    n = {0: 8, 1: 5, 2: 3}[lod]
    R0, R1, zc = 0.42, 0.78, -2.75
    for k in range(n):
        a0 = math.radians(205 + 130 * k / n)
        a1 = math.radians(205 + 130 * (k + 1) / n)
        for y, flip in ((-0.012, False), (0.012, True)):
            p = [swing @ Vector((math.cos(a) * r, y, zc + math.sin(a) * r)) for a, r in ((a0, R0), (a1, R0), (a1, R1), (a0, R1))]
            if flip:
                p.reverse()
            _quad(fe, p[0], p[1], p[2], p[3])
        e = [swing @ Vector((math.cos(a) * R1, y, zc + math.sin(a) * R1)) for a in (a0, a1) for y in (-0.012, 0.012)]
        _quad(fe, e[0], e[2], e[3], e[1])
    box(fe, (-0.12, -0.05, -2.86), (0.12, 0.05, -2.62), 1.0, swing)
    return m.out()


def p_tb_chest_locked(spec, lod):
    """Coffre verrouillé : caisse de chêne à couvercle bombé, trois ferrures, cornières,
    moraillon et cadenas de laiton. Cote : 1,2 x 0,75 x 0,77 m. Charnière au dos : ouvert,
    le couvercle pivote de 100° autour de l'axe X passant par (0, -0,34, 0,5) et bascule
    vers -Y. Partie fixe : caisse, pieds, cadenas. Partie mobile : couvercle, moraillon."""
    m = M()
    wd, fe = m.p("Wood_Dark"), m.p("Iron")
    fixed, mobile = _tb_part(spec)
    W, D, H, R = 0.56, 0.34, 0.5, 0.26
    n = S(lod, 10)
    arc = [(-D * math.cos(math.pi * k / n), H + R * math.sin(math.pi * k / n)) for k in range(n + 1)]
    if fixed:
        br = m.p("Brass")
        for sx in (-1, 1):
            for sy in (-1, 1):
                box(wd, (sx * (W - 0.02) - 0.06, sy * (D - 0.02) - 0.06, 0.0), (sx * (W - 0.02) + 0.06, sy * (D - 0.02) + 0.06, 0.07))
        if spec.get("part") == "base":   # caisse creuse : visible couvercle ouvert
            t = 0.04
            box(wd, (-W, -D, 0.05), (W, -D + t, H))
            box(wd, (-W, D - t, 0.05), (W, D, H))
            box(wd, (-W, -D + t, 0.05), (-W + t, D - t, H))
            box(wd, (W - t, -D + t, 0.05), (W, D - t, H))
            box(m.p("Wood_Charred"), (-W + t, -D + t, 0.05), (W - t, D - t, 0.16))
        else:
            box(wd, (-W, -D, 0.05), (W, D, H))
        if lod < 2:
            for x in (-0.4, 0.0, 0.4):
                box(fe, (x - 0.035, -D - 0.012, 0.05), (x + 0.035, D + 0.012, H - 0.03))
            box(fe, (-W - 0.012, -D - 0.012, H - 0.03), (W + 0.012, D + 0.012, H))
        box(br, (-0.055, D + 0.02, H - 0.3), (0.055, D + 0.07, H - 0.17))
        if lod < 2:
            _tb_ring(br, (0.0, D + 0.045, H - 0.15), 0.04, 0.01, S(lod, 8), "y")
    if not mobile:
        return m.out()
    for k in range(n):
        (y0, z0), (y1, z1) = arc[k], arc[k + 1]
        _quad(wd, (-W, y1, z1), (W, y1, z1), (W, y0, z0), (-W, y0, z0),
              ((0, (k + 1) / n), (1.2, (k + 1) / n), (1.2, k / n), (0, k / n)))
        for x, rev in ((-W, False), (W, True)):
            t = [Vector((x, 0, H)), Vector((x, y1, z1)), Vector((x, y0, z0))]
            if rev:
                t.reverse()
            i = len(wd.v)
            wd.v += t
            wd.f.append((i, i + 1, i + 2))
            wd.uv.append([(0, 0), (0.3, 0.3), (0.3, 0)])
            wd.cn.append(None)
    if spec.get("part") == "mobile":     # dessous du couvercle, visible ouvert
        _quad(wd, (-W, D, H), (W, D, H), (W, -D, H), (-W, -D, H), ((0, 0), (1.2, 0), (1.2, 0.7), (0, 0.7)))
    if lod < 2:
        for x in (-0.4, 0.0, 0.4):
            for k in range(n):
                (y0, z0), (y1, z1) = arc[k], arc[k + 1]
                s = 1.03
                _quad(fe, (x - 0.035, y1 * s, H + (z1 - H) * s), (x + 0.035, y1 * s, H + (z1 - H) * s),
                      (x + 0.035, y0 * s, H + (z0 - H) * s), (x - 0.035, y0 * s, H + (z0 - H) * s))
        box(fe, (-W - 0.012, -D - 0.012, H), (W + 0.012, D + 0.012, H + 0.02))
    box(fe, (-0.06, D, H - 0.14), (0.06, D + 0.025, H + 0.06))
    return m.out()


def p_tb_door_secret(spec, lod):
    """Porte secrète : pan de mur en gros appareil, assises décalées, monté sur un pivot
    caché. Rien ne la distingue du mur voisin, sauf un joint. Cote : 1,7 x 0,4 x 2,5 m."""
    m = M()
    st = m.p("Stone_Wall")
    rng = random.Random(spec["seed"])
    if lod == 2:
        box(st, (-0.85, -0.2, 0.0), (0.85, 0.2, 2.5), 0.6)
        return m.out()
    rows = 6 if lod == 0 else 4
    hrow = 2.5 / rows
    for r in range(rows):
        cuts = [-0.85] + ([-0.3, 0.25] if r % 2 == 0 else [-0.55, 0.0, 0.5]) + [0.85]
        for k in range(len(cuts) - 1):
            d = rng.uniform(-0.02, 0.02)
            box(st, (cuts[k] + 0.008, -0.2, r * hrow + 0.008), (cuts[k + 1] - 0.008, 0.18 + d, (r + 1) * hrow - 0.008), 0.6)
    box(st, (-0.84, -0.19, 0.0), (0.84, 0.15, 2.5), 0.6)   # âme (fond des joints)
    return m.out()


def p_tb_altar_stone(spec, lod):
    """Autel de pierre : deux degrés, corps à pilastres d'angle, table débordante, chemin
    d'autel et deux cierges. Cote : 2,4 x 1,3 x 1,45 m."""
    m = M()
    st, cv = m.p("Stone_Wall"), m.p("Stone_Carved")
    box(st, (-1.2, -0.65, 0.0), (1.2, 0.65, 0.12), 0.6)
    box(st, (-1.05, -0.52, 0.12), (1.05, 0.52, 0.24), 0.6)
    box(cv, (-0.9, -0.4, 0.24), (0.9, 0.4, 0.98), 0.6)
    if lod < 2:
        for sx in (-1, 1):
            for sy in (-1, 1):
                box(cv, (sx * 0.9 - 0.07, sy * 0.4 - 0.07, 0.24), (sx * 0.9 + 0.07, sy * 0.4 + 0.07, 0.98), 0.6)
        box(cv, (-0.55, 0.4, 0.42), (0.55, 0.43, 0.82), 0.6)
    box(cv, (-1.0, -0.5, 0.98), (1.0, 0.5, 1.04), 0.6)
    box(cv, (-1.08, -0.56, 1.04), (1.08, 0.56, 1.14), 0.6)
    if lod < 2:
        cl = m.p("Cloth_Red")
        box(cl, (-0.35, -0.57, 1.14), (0.35, 0.57, 1.15))
        box(cl, (-0.35, 0.56, 0.78), (0.35, 0.575, 1.15))
        box(cl, (-0.35, -0.575, 0.86), (0.35, -0.56, 1.15))
        for x in (-0.8, 0.8):
            lathe_at(m.p("Brass"), x, 0.0, [(0.07, 1.14), (0.03, 1.17), (0.03, 1.22), (0.06, 1.24)], S(lod, 8))
            candle(m, Vector((x, 0, 1.24)), 0.2, 0.022, lod)
    return m.out()


def p_tb_altar_sacrifice(spec, lod):
    """Autel sacrificiel : dalle brute sur deux blocs, rebords, rigole menant à une vasque,
    anneaux de fer aux angles. Cote : 2,6 x 1,3 x 1,0 m."""
    m = M()
    rk, st, fe = m.p("Rock_Grey"), m.p("Stone_Carved"), m.p("Iron")
    for x in (-0.75, 0.75):
        box(rk, (x - 0.3, -0.5, 0.0), (x + 0.3, 0.5, 0.72), 0.5)
    box(rk, (-1.2, -0.62, 0.72), (1.2, 0.62, 0.9), 0.5)
    for (x0, x1, y0, y1) in ((-1.2, 1.2, -0.62, -0.52), (-1.2, 1.2, 0.52, 0.62), (-1.2, -1.1, -0.52, 0.52)):
        box(rk, (x0, y0, 0.9), (x1, y1, 0.96), 0.5)
    box(rk, (1.1, -0.52, 0.9), (1.2, -0.08, 0.96), 0.5)
    box(rk, (1.1, 0.08, 0.9), (1.2, 0.52, 0.96), 0.5)
    box(st, (1.2, -0.1, 0.78), (1.3, 0.1, 0.9), 0.6)       # bec de la rigole
    cyl(st, (1.42, 0, 0.0), (1.42, 0, 0.22), 0.17, 0.25, S(lod, 10))            # vasque sous le bec
    cyl(m.p("Iron"), (1.42, 0, 0.22), (1.42, 0, 0.225), 0.2, 0.2, S(lod, 10))    # fond sombre
    if lod < 2:
        for sx in (-1, 1):
            for sy in (-1, 1):
                box(fe, (sx * 1.0 - 0.03, sy * 0.62, 0.74), (sx * 1.0 + 0.03, sy * 0.66, 0.86))
                _tb_ring(fe, (sx * 1.0, sy * 0.67, 0.72), 0.06, 0.012, S(lod, 8), "y")
    return m.out()


def p_tb_sarcophagus(spec, lod):
    """Sarcophage de pierre : socle, cuve à pilastres entre deux bandeaux, couvercle en bâtière.
    Cote : 2,5 x 1,15 x 1,25 m."""
    m = M()
    st, cv, lz = m.p("Stone_Wall"), m.p("Stone_Carved"), m.p("Stone_Carved")
    box(st, (-1.25, -0.57, 0.0), (1.25, 0.57, 0.14), 0.6)
    box(cv, (-1.12, -0.46, 0.14), (1.12, 0.46, 0.8), 0.6)
    if lod < 2:
        for sy in (-1, 1):
            for k in range(7 if lod == 0 else 4):
                x = -0.9 + 1.8 * k / (6 if lod == 0 else 3)
                box(lz, (x - 0.05, min(sy * 0.46, sy * 0.49), 0.24), (x + 0.05, max(sy * 0.46, sy * 0.49), 0.72), 0.6)
            box(lz, (-1.0, min(sy * 0.46, sy * 0.5), 0.68), (1.0, max(sy * 0.46, sy * 0.5), 0.74), 0.6)
            box(lz, (-1.0, min(sy * 0.46, sy * 0.5), 0.14), (1.0, max(sy * 0.46, sy * 0.5), 0.24), 0.6)
        for sx in (-1, 1):
            for sy in (-1, 1):
                box(cv, (sx * 1.12 - 0.06, sy * 0.46 - 0.06, 0.14), (sx * 1.12 + 0.06, sy * 0.46 + 0.06, 0.8), 0.6)
    box(cv, (-1.2, -0.53, 0.8), (1.2, 0.53, 0.9), 0.6)
    y0, zr = 0.5, 1.25
    for sy in (-1, 1):
        a, b = (-1.17, sy * y0, 0.9), (1.17, sy * y0, 0.9)
        c, d = (1.17, 0, zr), (-1.17, 0, zr)
        if sy > 0:
            _quad(cv, b, a, d, c, ((0, 0), (1.4, 0), (1.4, 0.4), (0, 0.4)))
        else:
            _quad(cv, a, b, c, d, ((0, 0), (1.4, 0), (1.4, 0.4), (0, 0.4)))
    for x, rev in ((-1.17, True), (1.17, False)):
        t = [Vector((x, -y0, 0.9)), Vector((x, y0, 0.9)), Vector((x, 0, zr))]
        if rev:
            t.reverse()
        i = len(cv.v)
        cv.v += t
        cv.f.append((i, i + 1, i + 2))
        cv.uv.append([(0, 0), (0.6, 0), (0.3, 0.25)])
        cv.cn.append(None)
    if lod == 0:
        box(cv, (-1.19, -0.03, 1.2), (1.19, 0.03, 1.28), 0.6)
    return m.out()


def p_tb_coffin_wood(spec, lod):
    """Cercueil de bois à épaules, couvercle débordant, quatre poignées de fer.
    Tête vers -Y. Cote : 0,8 x 2,05 x 0,55 m."""
    m = M()
    wd, lid, fe = m.p("Wood_Weathered"), m.p("Wood_Dark"), m.p("Iron")

    def shape(k):
        return [(-0.2 * k, -1.0 * k), (0.2 * k, -1.0 * k), (0.38 * k, -0.45 * k), (0.24 * k, 1.0 * k),
                (-0.24 * k, 1.0 * k), (-0.38 * k, -0.45 * k)]
    _tb_extrude(wd, shape(1.0), 0.0, 0.46)
    lidp = [(x * 1.04, y * 1.02) for x, y in shape(1.0)]
    _tb_extrude(lid, lidp, 0.46, 0.52)
    if lod < 2:
        _tb_extrude(lid, [(x * 0.8, y * 0.9) for x, y in shape(1.0)], 0.52, 0.55)
        for sx in (-1, 1):
            for y in (-0.1, 0.6):
                x = sx * (0.36 if y < 0 else 0.29)
                box(fe, (min(x, x + sx * 0.03), y - 0.09, 0.24), (max(x, x + sx * 0.03), y + 0.09, 0.28))
    return m.out()


def p_tb_well(spec, lod):
    """Puits : margelle ronde maçonnée, eau, deux montants, treuil, corde, seau et petit
    toit de planches. Cote : 2,3 x 2,0 x 3,0 m."""
    m = M()
    st, wd, rp = m.p("Stone_Wall"), m.p("Wood_Weathered"), m.p("Rope")
    sides = S(lod, 16)
    _tb_lathe(st, [(1.0, 0.0), (1.0, 0.78), (0.96, 0.86), (0.72, 0.86), (0.72, 0.1)], sides, 0.6)
    _tb_lathe(m.p("Water_Still"), [(0.72, 0.6), (0.0, 0.6)], sides)
    for x in (-0.95, 0.95):
        box(wd, (x - 0.07, -0.07, 0.0), (x + 0.07, 0.07, 2.35))
    box(wd, (-1.05, -0.06, 2.3), (1.05, 0.06, 2.42))
    cyl(wd, (-0.9, 0, 1.75), (0.9, 0, 1.75), 0.09, 0.09, S(lod, 10))
    cyl(rp, (-0.3, 0, 1.75), (0.3, 0, 1.75), 0.11, 0.11, S(lod, 10), False)
    for sy in (-1, 1):
        xf = Matrix.Translation((0, 0, 2.86)) @ Matrix.Rotation(math.radians(sy * 38), 4, "X")
        box(wd, (-1.15, min(0, -sy * 1.05), -0.03), (1.15, max(0, -sy * 1.05), 0.03), 1.0, xf)
    if lod < 2:
        cyl(m.p("Iron"), (0.9, 0, 1.75), (1.12, 0, 1.75), 0.02, 0.02, 5)
        cyl(m.p("Iron"), (1.1, 0, 1.75), (1.1, 0, 1.5), 0.02, 0.02, 5)
        cyl(rp, (0.0, 0.1, 1.75), (0.0, 0.1, 1.2), 0.015, 0.015, 4, False)
        _tb_lathe(m.p("Wood_Plank"), [(0.0, 0.92), (0.13, 0.92), (0.16, 1.2), (0.14, 1.2), (0.12, 0.95), (0.0, 0.95)], S(lod, 10), 1.0, (0.0, 0.1))
    return m.out()


def p_tb_tally_stele(spec, lod):
    """Stèle de décompte : dalle dressée à sommet cintré sur un socle, rangées de clous de
    laiton plantés comme des bâtons de compte, vasque d'offrande au pied.
    Marque dans un donjon la présence d'objectifs (suivi affiché à l'écran).
    Cote : 1,2 x 0,7 x 2,4 m."""
    m = M()
    st, cv, br = m.p("Stone_Wall"), m.p("Rock_Grey"), m.p("Brass")
    box(st, (-0.6, -0.35, 0.0), (0.6, 0.35, 0.16), 0.6)
    box(st, (-0.5, -0.27, 0.16), (0.5, 0.27, 0.3), 0.6)
    box(cv, (-0.42, -0.13, 0.3), (0.42, 0.13, 1.95), 0.5)
    n = S(lod, 10)
    arc = [(-0.42 * math.cos(math.pi * k / n), 1.95 + 0.42 * math.sin(math.pi * k / n)) for k in range(n + 1)]
    for k in range(n):
        (x0, z0), (x1, z1) = arc[k], arc[k + 1]
        _quad(cv, (x1, -0.13, z1), (x1, 0.13, z1), (x0, 0.13, z0), (x0, -0.13, z0))
        for y, rev in ((0.13, False), (-0.13, True)):
            t = [Vector((0, y, 1.95)), Vector((x0, y, z0)), Vector((x1, y, z1))]
            if rev:
                t.reverse()
            i = len(cv.v)
            cv.v += t
            cv.f.append((i, i + 1, i + 2))
            cv.uv.append([(0.5, 0.5), (0.5 + x0, 0.5 + z0 - 1.95), (0.5 + x1, 0.5 + z1 - 1.95)])
            cv.cn.append(None)
    if lod < 2:
        rows, cols = (5, 5) if lod == 0 else (3, 5)
        for r in range(rows):
            for c in range(cols):
                x = -0.26 + 0.52 * c / (cols - 1)
                z = 0.62 + 1.2 * r / max(1, rows - 1)
                box(br, (x - 0.014, 0.13, z - 0.09), (x + 0.014, 0.15, z + 0.09))
            box(br, (-0.31, 0.13, 0.62 + 1.2 * r / max(1, rows - 1) - 0.012),
                (0.31, 0.142, 0.62 + 1.2 * r / max(1, rows - 1) + 0.012))
        cyl(st, (0, 0.6, 0.0), (0, 0.6, 0.2), 0.16, 0.23, S(lod, 10))               # vasque d'offrande
        cyl(br, (0, 0.6, 0.2), (0, 0.6, 0.205), 0.18, 0.18, S(lod, 10))
    return m.out()


def p_tb_pedestal(spec, lod):
    """Piédestal de pierre : plinthe, dé à panneaux, corniche. Porte une statue, une orbe,
    un coffret. Cote : 0,9 x 0,9 x 1,2 m."""
    m = M()
    st, cv = m.p("Stone_Wall"), m.p("Stone_Carved")
    box(st, (-0.45, -0.45, 0.0), (0.45, 0.45, 0.12), 0.7)
    box(cv, (-0.38, -0.38, 0.12), (0.38, 0.38, 0.2), 0.7)
    box(cv, (-0.32, -0.32, 0.2), (0.32, 0.32, 1.0), 0.7)
    if lod < 2:
        for a in range(4):
            xf = Matrix.Rotation(a * math.pi / 2, 4, "Z")
            box(cv, (-0.22, 0.32, 0.3), (0.22, 0.34, 0.9), 0.7, xf)
    box(cv, (-0.38, -0.38, 1.0), (0.38, 0.38, 1.08), 0.7)
    box(cv, (-0.44, -0.44, 1.08), (0.44, 0.44, 1.2), 0.7)
    return m.out()


def _tb_stalagmite(part, rng, base, h, r, lod):
    """Concrétion conique irrégulière : anneaux décroissants décalés au hasard."""
    n = {0: 6, 1: 4, 2: 2}[lod]
    pts, radii = [], []
    for k in range(n + 1):
        t = k / n
        pts.append(Vector(base) + Vector((rng.uniform(-0.06, 0.06) * r * 4 * t, rng.uniform(-0.06, 0.06) * r * 4 * t, h * t)))
        radii.append(max(0.01, r * (1 - t) ** 1.25 * rng.uniform(0.85, 1.12) + 0.012))
    API["tube"](part, pts, radii, {0: 9, 1: 7, 2: 5}[lod], 0.6)


def p_tb_stalagmite(spec, lod):
    """Stalagmites : une grande concrétion entourée de plus petites, sur une coulée basse.
    Dimension normalisée par le registre (variantes par graine)."""
    m = M()
    rk = m.p("Rock_Grey")
    rng = random.Random(spec["seed"])
    lathe(rk, [(0.7, 0.0), (0.55, 0.1), (0.3, 0.2), (0.001, 0.22)], S(lod, 12), 0.6)
    _tb_stalagmite(rk, rng, (0, 0, 0.05), 2.0, 0.36, lod)
    for k in range({0: 5, 1: 3, 2: 2}[lod]):
        a = rng.uniform(0, 2 * math.pi)
        d = rng.uniform(0.3, 0.52)
        _tb_stalagmite(rk, rng, (math.cos(a) * d, math.sin(a) * d, 0.03), rng.uniform(0.4, 1.15), rng.uniform(0.1, 0.2), lod)
    return m.out()


def p_tb_stalagmite_column(spec, lod):
    """Colonne de grotte (stalagmite et stalactite soudées) : pied évasé, taille étranglée,
    tête évasée. Du sol au plafond d'une galerie de 4 m. Cote : 1,7 x 1,7 x 4,2 m (pied 1,7 m, tête 1,2 m)."""
    m = M()
    rk = m.p("Rock_Grey")
    rng = random.Random(spec["seed"])
    prof = [(0.85, 0.0), (0.6, 0.25), (0.42, 0.8), (0.3, 1.6), (0.24, 2.2), (0.29, 2.9), (0.38, 3.6), (0.5, 4.0), (0.62, 4.2)]
    if lod == 2:
        prof = prof[::2]
    n = len(prof)
    pts = [Vector((rng.uniform(-0.05, 0.05), rng.uniform(-0.05, 0.05), z)) for r, z in prof]
    API["tube"](rk, pts, [r * rng.uniform(0.92, 1.08) for r, z in prof], S(lod, 12), 0.6)
    cyl(rk, (pts[-1].x, pts[-1].y, 4.2), (pts[-1].x, pts[-1].y, 4.2), 0.6, 0.6, S(lod, 12))
    if lod < 2:
        for k in range(3):
            a = rng.uniform(0, 2 * math.pi)
            _tb_stalagmite(rk, rng, (math.cos(a) * 0.6, math.sin(a) * 0.6, 0.02), rng.uniform(0.4, 0.8), 0.13, lod)
    return m.out()


def p_tb_rubble_pile(spec, lod):
    """Éboulis : monticule de blocs taillés et de roche, une poutre brisée. Bloque un
    passage ou raconte un effondrement. Dimension normalisée par le registre."""
    m = M()
    st, rk, wd = m.p("Stone_Wall"), m.p("Rock_Grey"), m.p("Wood_Weathered")
    rng = random.Random(spec["seed"])
    lathe(rk, [(1.15, 0.0), (0.95, 0.22), (0.55, 0.5), (0.001, 0.6)], S(lod, 10), 0.6)
    for k in range({0: 26, 1: 13, 2: 6}[lod]):
        a = rng.uniform(0, 2 * math.pi)
        d = min(1.2, abs(rng.gauss(0, 0.55)))
        z = max(0.05, 0.6 * (1 - d / 1.15))
        s = rng.uniform(0.16, 0.36)
        xf = (Matrix.Translation((math.cos(a) * d, math.sin(a) * d, z))
              @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z") @ Matrix.Rotation(rng.uniform(-0.6, 0.6), 4, "X")
              @ Matrix.Rotation(rng.uniform(-0.6, 0.6), 4, "Y"))
        box(st if rng.random() < 0.6 else rk, (-s, -s * rng.uniform(0.5, 0.9), -s * 0.4), (s, s * rng.uniform(0.5, 0.9), s * rng.uniform(0.4, 0.8)), 0.8, xf)
    if lod < 2:
        xf = Matrix.Translation((0.15, -0.1, 0.62)) @ Matrix.Rotation(0.5, 4, "Z") @ Matrix.Rotation(0.42, 4, "Y")
        box(wd, (-1.1, -0.09, -0.09), (0.9, 0.09, 0.09), 1.0, xf)
    return m.out()


def p_tb_crystal(spec, lod):
    """Cristaux de donjon (familles génériques, hors salle de l'Oracle) : `shards` prismes
    (registre ; 1 = éclat isolé) rayonnant d'un pied commun, même matière lumineuse que
    les amas de l'Oracle (Crystal_Tip). Dimension normalisée par le registre."""
    m = M()
    rng = random.Random(spec["seed"])
    c = m.p("Crystal_Tip")
    total = int(spec.get("shards", 5))
    n = max(1, {0: total, 1: max(1, (total * 2 + 2) // 3), 2: max(1, (total + 1) // 2)}[lod])
    for k in range(n):
        a = 2 * math.pi * k / max(1, total - 1) + rng.uniform(-0.3, 0.3)
        tilt = rng.uniform(0.12, 0.5) if k else rng.uniform(0.0, 0.08)
        h = rng.uniform(0.9, 1.9) if k else 2.6
        r = rng.uniform(0.16, 0.3) if k else 0.38
        off = 0.3 * (k > 0)
        _prism(c, (math.cos(a) * off, math.sin(a) * off, 0), _poly(rng, r, 6 if lod == 0 else 5), h,
               (rng.uniform(-0.05, 0.05), rng.uniform(-0.05, 0.05)), (math.cos(a) * tilt, math.sin(a) * tilt), 0.6, tip_part=c)
    return m.out()


# ============================================================ boîte à outils, lot C2
# Décors de donjon, deuxième lot : prison, supplices, macabre (demande du propriétaire du
# 07/12/2026, arbitrage Q1 a : tous les objets violents sont admis). `ref` du registre =
# « GD boîte à outils C2 ». Face avant vers +Y, origine au sol, au centre.
def _tb2_chain(fe, a, b, lod, sag=0.0):
    """Chaîne de a à b, pendante de `sag` m au milieu. LOD0 : maillons alternés ; au-delà : un fil."""
    a, b = Vector(a), Vector(b)

    def at(t):
        return a.lerp(b, t) - Vector((0, 0, sag * 4 * t * (1 - t)))
    if lod > 0:
        API["tube"](fe, [at(0.0), at(0.5), at(1.0)], [0.012] * 3, 3)
        return
    n = max(2, int((b - a).length / 0.07))
    for k in range(n):
        r = 0.017 if k % 2 else 0.01
        API["tube"](fe, [at(k / n), at((k + 1) / n)], [r, r], 4)


def _tb2_skull(b, dk, c, up, fwd, lod, r=0.1):
    """Crâne centré en c, sommet vers `up`, face vers `fwd`. `dk` : matière sombre des orbites (LOD0)."""
    c, up, fwd = Vector(c), Vector(up).normalized(), Vector(fwd).normalized()
    sd = {0: 8, 1: 6, 2: 4}[lod]
    side = up.cross(fwd).normalized()
    fwd = side.cross(up).normalized()
    API["tube"](b, [c - up * r * 0.8, c - up * r * 0.45, c + up * r * 0.1, c + up * r * 0.65, c + up * r * 0.95],
                [r * 0.5, r * 0.86, r, r * 0.82, r * 0.38], sd, 0.5, True)
    if lod < 2:                                                    # face et mâchoire
        xf = Matrix(((side.x, fwd.x, up.x, c.x), (side.y, fwd.y, up.y, c.y), (side.z, fwd.z, up.z, c.z), (0, 0, 0, 1)))
        box(b, (-r * 0.5, r * 0.35, -r * 1.25), (r * 0.5, r * 0.95, -r * 0.3), 1.0, xf)
        if lod == 0 and dk is not None:
            for s in (-1, 1):
                box(dk, (s * r * 0.36 - r * 0.2, r * 0.9, -r * 0.2), (s * r * 0.36 + r * 0.2, r * 1.0, r * 0.2), 1.0, xf)
            box(dk, (-r * 0.09, r * 0.95, -r * 0.6), (r * 0.09, r * 0.99, -r * 0.3), 1.0, xf)
            box(dk, (-r * 0.4, r * 0.95, -r * 1.05), (r * 0.4, r * 0.97, -r * 0.95), 1.0, xf)


def _tb2_skeleton(b, dk, J, lod):
    """Squelette humain posé par articulations (m, repère de l'objet). J : neck, pelvis, fwd
    (direction du ventre), head, et des paires (gauche, droite) elbow, hand, knee, foot."""
    sd = {0: 5, 1: 4, 2: 3}[lod]
    neck, pelvis = Vector(J["neck"]), Vector(J["pelvis"])
    length = (pelvis - neck).length
    spine = (pelvis - neck).normalized()
    side = spine.cross(Vector(J["fwd"])).normalized()
    fwd = side.cross(spine).normalized()
    API["tube"](b, [neck, pelvis], [0.028, 0.035], sd)
    if lod < 2:
        seg = 8 if lod == 0 else 6
        for k in range(4 if lod == 0 else 3):
            c = neck + spine * length * (0.14 + 0.13 * k)
            rx, ry = 0.15 + 0.012 * k, 0.085 + 0.008 * k
            pts = [c + side * math.sin(2 * math.pi * j / seg) * rx + fwd * (1 - math.cos(2 * math.pi * j / seg)) * ry
                   for j in range(seg + 1)]
            API["tube"](b, pts, [0.016] * len(pts), 3)
    else:
        API["tube"](b, [neck + spine * length * 0.1 + fwd * 0.06, neck + spine * length * 0.55 + fwd * 0.06], [0.11, 0.12], 4, 0.5, True)
    API["tube"](b, [pelvis - side * 0.14, pelvis + side * 0.14], [0.05, 0.05], sd, 0.5, True)
    sh = neck + spine * length * 0.07
    API["tube"](b, [sh - side * 0.18, sh + side * 0.18], [0.02, 0.02], sd)
    for i, s in enumerate((-1, 1)):
        a0 = sh + side * s * 0.18
        API["tube"](b, [a0, Vector(J["elbow"][i]), Vector(J["hand"][i])], [0.024, 0.02, 0.016], sd)
        h0 = pelvis + side * s * 0.1
        API["tube"](b, [h0, Vector(J["knee"][i]), Vector(J["foot"][i])], [0.03, 0.026, 0.02], sd)
    _tb2_skull(b, dk, J["head"], J.get("head_up", -spine), J.get("head_fwd", fwd), lod)


def p_tb2_stocks(spec, lod):
    """Carcan : deux poteaux, deux madriers percés de trois lunettes (tête et poignets),
    ferrures et cadenas. Cote : 1,7 x 0,3 x 1,55 m."""
    m = M()
    wd, fe = m.p("Wood_Dark"), m.p("Iron")
    for x in (-0.75, 0.75):
        box(wd, (x - 0.08, -0.08, 0.0), (x + 0.08, 0.08, 1.55))
        box(wd, (x - 0.14, -0.15, 0.0), (x + 0.14, 0.15, 0.1))
    box(wd, (-0.85, -0.045, 0.95), (0.85, 0.045, 1.15))
    box(wd, (-0.85, -0.045, 1.16), (0.85, 0.045, 1.36))
    for x, r in ((-0.42, 0.06), (0.0, 0.11), (0.42, 0.06)):      # lunettes
        cyl(fe, (x, -0.048, 1.155), (x, 0.048, 1.155), r, r, S(lod, 10))
    if lod < 2:
        for x in (-0.84, 0.84):
            box(fe, (x - 0.02, -0.055, 0.93), (x + 0.02, 0.055, 1.38))
        box(fe, (0.86, -0.03, 1.1), (0.92, 0.03, 1.22))
    return m.out()


def p_tb2_whipping_post(spec, lod):
    """Poteau de flagellation : fût équarri sur dé de pierre, anneau de fer en tête, deux
    chaînes à bracelets. Cote : 0,7 x 0,7 x 2,35 m."""
    m = M()
    st, wd, fe = m.p("Stone_Wall"), m.p("Wood_Dark"), m.p("Iron")
    box(st, (-0.35, -0.35, 0.0), (0.35, 0.35, 0.22), 0.6)
    box(wd, (-0.11, -0.11, 0.22), (0.11, 0.11, 2.3))
    box(fe, (-0.13, -0.13, 2.05), (0.13, 0.13, 2.13))
    _tb_ring(fe, (0.0, 0.16, 2.09), 0.06, 0.012, S(lod, 8), "x")
    for s in (-1, 1):
        _tb2_chain(fe, (s * 0.02, 0.17, 2.03), (s * 0.2, 0.2, 1.42), lod, 0.03)
        _tb_ring(fe, (s * 0.2, 0.2, 1.37), 0.05, 0.012, S(lod, 8), "y")
    return m.out()


def p_tb2_shackle_block(spec, lod):
    """Bloc d'attache : dé de pierre scellé, anneau, chaîne traînant au sol, deux fers ouverts.
    Cote : 1,3 x 0,9 x 0,5 m environ."""
    m = M()
    st, fe = m.p("Stone_Carved"), m.p("Iron")
    box(st, (-0.6, -0.25, 0.0), (-0.1, 0.25, 0.42), 0.6)
    _tb_ring(fe, (-0.35, 0.0, 0.47), 0.06, 0.014, S(lod, 8), "y")
    _tb2_chain(fe, (-0.3, 0.0, 0.44), (0.0, 0.1, 0.03), lod, 0.0)
    _tb2_chain(fe, (0.0, 0.1, 0.03), (0.5, 0.3, 0.03), lod, 0.0)
    _tb2_chain(fe, (0.0, 0.1, 0.03), (0.55, -0.2, 0.03), lod, 0.0)
    for (x, y) in ((0.58, 0.32), (0.63, -0.22)):
        _tb_ring(fe, (x, y, 0.05), 0.05, 0.013, S(lod, 8), "x")
    return m.out()


def p_tb2_ball_chain(spec, lod):
    """Boulet de forçat : sphère de fer, chaîne et fer de cheville. Cote : 1,0 x 0,35 x 0,27 m."""
    m = M()
    fe = m.p("Iron")
    r = 0.13
    n = {0: 6, 1: 4, 2: 3}[lod]
    lathe_at(fe, -0.35, 0.0, [(max(0.004, r * math.sin(math.pi * k / n)), r - r * math.cos(math.pi * k / n)) for k in range(n + 1)], S(lod, 10))
    _tb_ring(fe, (-0.35, 0.0, 0.27), 0.03, 0.01, 6, "y")
    _tb2_chain(fe, (-0.3, 0.02, 0.24), (-0.1, 0.06, 0.03), lod, 0.0)
    _tb2_chain(fe, (-0.1, 0.06, 0.03), (0.42, -0.05, 0.03), lod, 0.0)
    _tb_ring(fe, (0.5, -0.06, 0.06), 0.055, 0.014, S(lod, 8), "x")
    return m.out()


def p_tb2_cell_bars(spec, lod):
    """Grille de cellule : lisses haute et basse, barreaux ronds, deux traverses plates.
    Se pose en file pour fermer une geôle. Cote : 2,0 x 0,12 x 2,6 m."""
    m = M()
    fe = m.p("Iron")
    box(fe, (-1.0, -0.06, 0.0), (1.0, 0.06, 0.1))
    box(fe, (-1.0, -0.06, 2.5), (1.0, 0.06, 2.6))
    n = {0: 11, 1: 7, 2: 5}[lod]
    for k in range(n):
        x = -0.92 + 1.84 * k / (n - 1)
        cyl(fe, (x, 0, 0.1), (x, 0, 2.5), 0.022, 0.022, {0: 6, 1: 4, 2: 3}[lod], False)
    for z in (0.9, 1.75):
        box(fe, (-1.0, -0.03, z - 0.03), (1.0, 0.03, z + 0.03))
    return m.out()


def p_tb2_cell_door(spec, lod):
    """Porte de cellule : dormant de fer, vantail à barreaux, plaque de serrure, deux gonds.
    Cote : 1,3 x 0,14 x 2,35 m."""
    m = M()
    fe, dk = m.p("Iron"), m.p("Wood_Charred")
    for x in (-0.65, 0.57):
        box(fe, (x, -0.07, 0.0), (x + 0.08, 0.07, 2.35))
    box(fe, (-0.57, -0.07, 2.27), (0.57, 0.07, 2.35))
    box(fe, (-0.55, -0.03, 0.06), (0.55, 0.03, 0.14))
    box(fe, (-0.55, -0.03, 2.14), (0.55, 0.03, 2.22))
    n = {0: 7, 1: 5, 2: 3}[lod]
    for k in range(n):
        x = -0.5 + 1.0 * k / (n - 1)
        cyl(fe, (x, 0, 0.14), (x, 0, 2.14), 0.02, 0.02, {0: 6, 1: 4, 2: 3}[lod], False)
    box(fe, (-0.55, -0.025, 1.05), (0.55, 0.025, 1.15))
    box(fe, (0.3, -0.05, 0.98), (0.55, 0.05, 1.24))                 # serrure
    if lod < 2:
        box(dk, (0.4, 0.05, 1.07), (0.45, 0.056, 1.15))
        for z in (0.45, 1.85):
            cyl(fe, (-0.57, 0.0, z - 0.08), (-0.57, 0.0, z + 0.08), 0.035, 0.035, 6)
    return m.out()


def p_tb2_prison_cot(spec, lod):
    """Bat-flanc : planches sur deux tréteaux bas, paillasse et couverture roulée.
    Cote : 1,95 x 0,8 x 0,5 m."""
    m = M()
    wd, sw, cl = m.p("Wood_Dark"), m.p("Straw"), m.p("Cloth_White")
    for y in (-0.7, 0.7):
        box(wd, (-0.36, y - 0.05, 0.0), (0.36, y + 0.05, 0.28))
        box(wd, (-0.4, y - 0.07, 0.0), (-0.3, y + 0.07, 0.05))
        box(wd, (0.3, y - 0.07, 0.0), (0.4, y + 0.07, 0.05))
    plank_row(wd, -0.4, 0.4, -0.97, 0.97, 0.28, 0.33, {0: 4, 1: 2, 2: 1}[lod], "x", 0.008)
    box(sw, (-0.36, -0.9, 0.33), (0.36, 0.9, 0.41), 1.2)
    cyl(cl, (-0.3, -0.72, 0.47), (0.3, -0.72, 0.47), 0.085, 0.085, S(lod, 8))
    return m.out()


def p_tb2_straw_pile(spec, lod):
    """Litière de paille : monticule bas et bottes défaites. Dimension normalisée par le registre."""
    m = M()
    sw = m.p("Straw")
    rng = random.Random(spec["seed"])
    lathe(sw, [(1.0, 0.0), (0.85, 0.12), (0.5, 0.26), (0.001, 0.32)], S(lod, 12), 1.2)
    for k in range({0: 9, 1: 5, 2: 0}[lod]):
        a = rng.uniform(0, 6.28)
        d = rng.uniform(0.2, 0.85)
        c = Vector((math.cos(a) * d, math.sin(a) * d, 0.12 + 0.18 * (1 - d)))
        t = rng.uniform(0, 3.14)
        u = Vector((math.cos(t), math.sin(t), rng.uniform(-0.15, 0.25))) * rng.uniform(0.25, 0.45)
        API["tube"](sw, [c - u, c + u], [0.07, 0.05], 5, 1.2, True)
    return m.out()


def p_tb2_bucket(spec, lod):
    """Seau de geôle : douves, deux cercles de fer, anse. Cote : 0,36 x 0,36 x 0,42 m."""
    m = M()
    wd, fe = m.p("Wood_Weathered"), m.p("Iron")
    sides = S(lod, 10)
    _tb_lathe(wd, [(0.14, 0.0), (0.17, 0.3), (0.15, 0.3), (0.125, 0.03), (0.0, 0.03)], sides)
    for z in (0.07, 0.24):
        rr = 0.143 + 0.1 * z
        cyl(fe, (0, 0, z), (0, 0, z + 0.025), rr, rr + 0.003, sides, False)
    if lod < 2:
        pts = [Vector((math.cos(t) * 0.17, 0, 0.28 + math.sin(t) * 0.14)) for t in [math.pi * k / 6 for k in range(7)]]
        API["tube"](fe, pts, [0.008] * 7, 4)
    return m.out()


def p_tb2_gibbet_cage(spec, lod):
    """Cage de gibet : potence à jambe de force, chaîne, cage de fer en forme de corps où
    reste un squelette recroquevillé. Cote : 1,9 x 0,7 x 3,7 m."""
    m = M()
    wd, fe, bn, dk = m.p("Wood_Dark"), m.p("Iron"), m.p("Bone"), m.p("Wood_Charred")
    box(wd, (-0.85, -0.1, 0.0), (-0.65, 0.1, 3.7))
    box(wd, (-1.0, -0.22, 0.0), (-0.5, 0.22, 0.14))
    box(wd, (-0.85, -0.08, 3.4), (0.75, 0.08, 3.56))
    xf = Matrix.Translation((-0.65, 0, 2.7)) @ Matrix.Rotation(math.radians(45), 4, "Y")
    box(wd, (-0.05, -0.06, 0.0), (0.05, 0.06, 0.95), 1.0, xf)
    cx, top, bot = 0.45, 2.75, 1.25
    _tb2_chain(fe, (cx, 0, 3.4), (cx, 0, top + 0.12), lod, 0.0)
    rings = [(0.08, top + 0.1), (0.24, top - 0.15), (0.3, top - 0.6), (0.3, bot + 0.3), (0.22, bot)]
    seg = S(lod, 10)
    for r, z in (rings[1:] if lod < 2 else rings[2::2]):
        pts = [Vector((cx + math.cos(2 * math.pi * k / seg) * r, math.sin(2 * math.pi * k / seg) * r, z)) for k in range(seg + 1)]
        API["tube"](fe, pts, [0.012] * (seg + 1), 3)
    bars = {0: 8, 1: 6, 2: 3}[lod]
    for k in range(bars):
        a = 2 * math.pi * k / bars
        API["tube"](fe, [Vector((cx + math.cos(a) * r, math.sin(a) * r, z)) for r, z in rings], [0.011] * len(rings), 3)
    cyl(fe, (cx, 0, bot - 0.02), (cx, 0, bot), 0.22, 0.22, seg)
    if lod < 2:
        J = {"neck": (cx, -0.05, 2.25), "pelvis": (cx, -0.08, 1.4), "fwd": (0, 1, 0), "head": (cx + 0.03, 0.03, 2.33),
             "head_up": (0.2, 0.3, 1), "head_fwd": (0, 1, -0.5),
             "elbow": ((cx - 0.22, 0.05, 1.85), (cx + 0.22, 0.05, 1.85)), "hand": ((cx - 0.12, 0.2, 1.55), (cx + 0.16, 0.2, 1.6)),
             "knee": ((cx - 0.13, 0.22, 1.65), (cx + 0.13, 0.22, 1.62)), "foot": ((cx - 0.1, 0.1, 1.3), (cx + 0.1, 0.12, 1.3))}
        _tb2_skeleton(bn, dk, J, lod)
    return m.out()


def p_tb2_torture_rack(spec, lod):
    """Chevalet : cadre sur quatre pieds, lit de planches, deux rouleaux à leviers, cordes et
    bracelets. Cote : 0,95 x 2,7 x 1,1 m (tête vers -Y)."""
    m = M()
    wd, rp, fe = m.p("Wood_Dark"), m.p("Rope"), m.p("Iron")
    for x in (-0.42, 0.42):
        box(wd, (x - 0.05, -1.25, 0.6), (x + 0.05, 1.25, 0.74))
        for y in (-1.1, 1.1):
            box(wd, (x - 0.05, y - 0.05, 0.0), (x + 0.05, y + 0.05, 0.6))
    plank_row(wd, -0.37, 0.37, -0.85, 0.85, 0.66, 0.7, {0: 5, 1: 3, 2: 1}[lod], "x", 0.008)
    sd = S(lod, 10)
    for y in (-1.1, 1.1):
        cyl(wd, (-0.47, y, 0.84), (0.47, y, 0.84), 0.09, 0.09, sd)
        if lod < 2:
            for a in (0.5, 2.1):
                d = Vector((0, math.cos(a), math.sin(a))) * 0.38
                cyl(wd, Vector((0.45, y, 0.84)) - d, Vector((0.45, y, 0.84)) + d, 0.02, 0.02, 5)
        for s in (-1, 1):
            cyl(rp, (s * 0.14, y, 0.93), (s * 0.14, y * 0.62, 0.72), 0.014, 0.014, 4, False)
            if lod < 2:
                _tb_ring(fe, (s * 0.14, y * 0.58, 0.74), 0.045, 0.012, 8, "x")
    return m.out()


def p_tb2_torture_table(spec, lod):
    """Table de question : plateau épais sur piétement, quatre sangles de cuir, bracelets de
    fer, plateau d'outils (pinces, lame, maillet). Cote : 2,1 x 1,0 x 0,95 m."""
    m = M()
    wd, lt, fe = m.p("Wood_Dark"), m.p("Leather"), m.p("Iron")
    for x in (-0.85, 0.85):
        for y in (-0.36, 0.36):
            box(wd, (x - 0.06, y - 0.06, 0.0), (x + 0.06, y + 0.06, 0.78))
        box(wd, (x - 0.04, -0.36, 0.2), (x + 0.04, 0.36, 0.28))
    box(wd, (-0.85, -0.04, 0.2), (0.85, 0.04, 0.28))
    plank_row(wd, -1.05, 1.05, -0.48, 0.48, 0.78, 0.86, {0: 4, 1: 2, 2: 1}[lod], "y", 0.008)
    for x in (-0.7, -0.25, 0.3, 0.72):
        box(lt, (x - 0.045, -0.5, 0.76), (x + 0.045, 0.5, 0.875))
        if lod < 2:
            box(fe, (x - 0.035, 0.49, 0.78), (x + 0.035, 0.51, 0.84))
    if lod < 2:
        for s in (-1, 1):
            _tb_ring(fe, (-0.98, s * 0.28, 0.9), 0.05, 0.012, 8, "x")
        box(wd, (0.82, -0.3, 0.86), (1.04, 0.3, 0.88))                        # plateau d'outils
        box(fe, (0.86, -0.24, 0.88), (0.89, 0.02, 0.895))
        box(fe, (0.93, -0.2, 0.88), (0.98, 0.1, 0.89))
        cyl(wd, (0.9, 0.1, 0.9), (0.9, 0.28, 0.9), 0.016, 0.016, 5)
        box(fe, (0.86, 0.2, 0.88), (0.94, 0.27, 0.93))
    return m.out()


def p_tb2_iron_maiden(spec, lod):
    """Vierge de fer : caisse de fer à silhouette humaine, vantail entrouvert hérissé de
    pointes, masque et rivets. Cote : 1,2 x 0,95 x 2,15 m."""
    m = M()
    fe, br = m.p("Iron"), m.p("Brass")
    prof = [(0.0, 0.3, 0.26), (0.5, 0.36, 0.3), (1.35, 0.4, 0.32), (1.7, 0.3, 0.26), (1.95, 0.2, 0.2), (2.15, 0.08, 0.1)]
    box(fe, (-0.36, -0.34, 0.0), (0.36, 0.34, 0.08))
    for k in range(len(prof) - 1):                                     # dos et flancs
        (z0, w0, d0), (z1, w1, d1) = prof[k], prof[k + 1]
        _quad(fe, (w0, -d0, z0), (-w0, -d0, z0), (-w1, -d1, z1), (w1, -d1, z1))
        _quad(fe, (-w0, -d0 + 0.02, z0), (w0, -d0 + 0.02, z0), (w1, -d1 + 0.02, z1), (-w1, -d1 + 0.02, z1))
        for s in (-1, 1):
            p = [(s * w0, -d0, z0), (s * w0, 0.0, z0), (s * w1, 0.0, z1), (s * w1, -d1, z1)]
            if s < 0:
                p.reverse()
            _quad(fe, *p)
    hinge = Matrix.Translation((-0.4, 0.0, 0.0)) @ Matrix.Rotation(math.radians(48), 4, "Z") @ Matrix.Translation((0.4, 0.0, 0.0))
    for k in range(len(prof) - 1):                                     # vantail, ouvert sur son gond gauche
        (z0, w0, d0), (z1, w1, d1) = prof[k], prof[k + 1]
        for y, rev in ((0.07, False), (0.02, True)):                   # deux faces, 5 cm d'épaisseur
            q = [hinge @ Vector(v) for v in ((-w0, y, z0), (w0, y, z0), (w1, y, z1), (-w1, y, z1))]
            if rev:
                q.reverse()
            _quad(fe, *q)
        if lod < 2:
            for sx in (-1, 1):                                          # chants
                q = [hinge @ Vector(v) for v in ((sx * w0, 0.02, z0), (sx * w0, 0.07, z0), (sx * w1, 0.07, z1), (sx * w1, 0.02, z1))]
                if sx > 0:
                    q.reverse()
                _quad(fe, *q)
    n = {0: (3, 6), 1: (2, 4), 2: (0, 0)}[lod]
    for i in range(n[0]):
        for j in range(n[1]):
            x = -0.2 + 0.4 * i / max(1, n[0] - 1)
            z = 0.4 + 1.2 * j / max(1, n[1] - 1)
            API["tube"](fe, [hinge @ Vector((x, 0.02, z)), hinge @ Vector((x, -0.2, z))], [0.022, 0.004], 4)
    if lod < 2:
        cyl(br, hinge @ Vector((0.0, 0.07, 1.86)), hinge @ Vector((0.0, 0.11, 1.86)), 0.11, 0.08, S(lod, 8))   # masque
        for z in (0.5, 1.5):
            cyl(fe, (-0.42, 0.0, z - 0.1), (-0.42, 0.0, z + 0.1), 0.03, 0.03, 6)
    return m.out()


def p_tb2_guillotine(spec, lod):
    """Guillotine : deux montants à rainure sur semelle, chapeau, couperet oblique lesté en
    haut de course, lunette, bascule et panier. Cote : 1,5 x 2,6 x 3,6 m."""
    m = M()
    wd, fe, rp, sw = m.p("Wood_Dark"), m.p("Iron"), m.p("Rope"), m.p("Straw")
    for x in (-0.36, 0.36):
        box(wd, (x - 0.07, -0.09, 0.0), (x + 0.07, 0.09, 3.5))
        box(wd, (x - 0.09, -0.7, 0.0), (x + 0.09, 0.7, 0.14))
        for sy in (-1, 1):
            xf = Matrix.Translation((x, sy * 0.62, 0.12)) @ Matrix.Rotation(math.radians(sy * 28), 4, "X")
            box(wd, (-0.045, -0.045, 0.0), (0.045, 0.045, 1.25), 1.0, xf)
    box(wd, (-0.5, -0.11, 3.46), (0.5, 0.11, 3.6))
    box(wd, (-0.29, -0.05, 2.75), (0.29, 0.05, 3.0))                   # mouton
    for y, flip in ((-0.012, False), (0.012, True)):                   # couperet oblique
        p = [(-0.29, y, 2.75), (0.29, y, 2.75), (0.29, y, 2.3), (-0.29, y, 2.55)]
        if flip:
            p.reverse()
        _quad(fe, *p)
    cyl(rp, (0.0, 0.0, 3.0), (0.0, 0.0, 3.46), 0.012, 0.012, 4, False)
    box(wd, (-0.29, -0.04, 0.85), (0.29, 0.04, 1.05))                  # lunette (deux demi-lunes)
    box(wd, (-0.29, -0.04, 1.06), (0.29, 0.04, 1.26))
    cyl(m.p("Wood_Charred"), (0, -0.045, 1.055), (0, 0.045, 1.055), 0.095, 0.095, S(lod, 10))
    box(wd, (-0.25, -1.9, 0.86), (0.25, -0.1, 0.92))                   # bascule
    for y in (-1.75, -0.45):
        box(wd, (-0.22, y - 0.04, 0.0), (0.22, y + 0.04, 0.86))
    _tb_lathe(sw, [(0.24, 0.0), (0.3, 0.34), (0.27, 0.34), (0.22, 0.04), (0.0, 0.04)], S(lod, 10), 1.0, (0.0, 0.5))   # panier
    return m.out()


def p_tb2_execution_block(spec, lod):
    """Billot : souche entaillée, hache de bourreau plantée, panier d'osier. Cote : 1,5 x 0,8 x 1,1 m."""
    m = M()
    wd, fe, sw = m.p("Wood_Weathered"), m.p("Iron"), m.p("Straw")
    sd = S(lod, 12)
    _tb_lathe(wd, [(0.36, 0.0), (0.33, 0.5), (0.0, 0.5)], sd)
    box(m.p("Wood_Charred"), (-0.14, 0.2, 0.44), (0.14, 0.34, 0.505))   # entaille du cou
    tilt = Matrix.Translation((-0.1, -0.05, 0.5)) @ Matrix.Rotation(math.radians(28), 4, "Y")
    cyl(m.p("Wood_Dark"), tilt @ Vector((0, 0, -0.02)), tilt @ Vector((0, 0, 0.95)), 0.022, 0.02, S(lod, 6))
    for y, flip in ((-0.012, False), (0.012, True)):
        p = [tilt @ Vector(q) for q in ((0.0, y, 0.22), (0.3, y, 0.3), (0.34, y, -0.04), (0.0, y, 0.02))]
        if flip:
            p.reverse()
        _quad(fe, *p)
    _tb_lathe(sw, [(0.2, 0.0), (0.26, 0.3), (0.23, 0.3), (0.18, 0.04), (0.0, 0.04)], S(lod, 10), 1.0, (0.7, 0.15))
    return m.out()


def p_tb2_breaking_wheel(spec, lod):
    """Roue de supplice : roue de charrette couchée en tête de mât, liens de corde, ossements
    restés pris dans les rais. Inclinée de 52° vers l'avant pour être lue de loin. Cote : 1,7 x 1,3 x 3,3 m."""
    m = M()
    wd, fe, rp, bn = m.p("Wood_Weathered"), m.p("Iron"), m.p("Rope"), m.p("Bone")
    box(m.p("Stone_Wall"), (-0.3, -0.3, 0.0), (0.3, 0.3, 0.18), 0.6)
    cyl(m.p("Wood_Dark"), (0, 0, 0.18), (0, 0, 2.6), 0.09, 0.075, S(lod, 8))
    tilt = Matrix.Translation((0, 0, 2.6)) @ Matrix.Rotation(math.radians(-52), 4, "X")
    seg = S(lod, 14)
    rim = [tilt @ Vector((math.cos(2 * math.pi * k / seg) * 0.8, math.sin(2 * math.pi * k / seg) * 0.8, 0.0)) for k in range(seg + 1)]
    API["tube"](wd, rim, [0.05] * (seg + 1), {0: 5, 1: 4, 2: 3}[lod])
    cyl(wd, tilt @ Vector((0, 0, -0.08)), tilt @ Vector((0, 0, 0.1)), 0.13, 0.11, S(lod, 8))
    n = {0: 10, 1: 8, 2: 4}[lod]
    for k in range(n):
        a = 2 * math.pi * k / n
        cyl(wd, tilt @ Vector((0, 0, 0)), tilt @ Vector((math.cos(a) * 0.78, math.sin(a) * 0.78, 0)), 0.025, 0.02, 4, False)
    if lod < 2:
        for a0, a1 in ((0.3, 1.9), (2.6, 4.1), (4.6, 5.8)):
            p0 = tilt @ Vector((math.cos(a0) * 0.3, math.sin(a0) * 0.3, 0.06))
            p1 = tilt @ Vector((math.cos(a1) * 0.7, math.sin(a1) * 0.7, 0.07))
            API["tube"](bn, [p0, p1], [0.026, 0.02], 5, 0.5, True)
        for a in (0.9, 3.3, 5.2):
            c = tilt @ Vector((math.cos(a) * 0.8, math.sin(a) * 0.8, 0.0))
            _tb_ring(rp, c, 0.07, 0.012, 6, "x")
        _tb2_skull(bn, fe if lod == 0 else None, tilt @ Vector((0.25, -0.2, 0.14)), tilt.to_3x3() @ Vector((0.3, 0, 1)), (0.4, 1, 0), lod, 0.095)
    return m.out()


def p_tb2_brazier_irons(spec, lod):
    """Brasero de bourreau : vasque de fer sur trépied, lit de braises, trois fers à marquer
    plongés dedans. Cote : 0,9 x 0,9 x 1,25 m."""
    m = M()
    fe, co, wd = m.p("Iron"), m.p("Wood_Charred"), m.p("Wood_Dark")
    sd = S(lod, 10)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.5
        cyl(fe, (math.cos(a) * 0.36, math.sin(a) * 0.36, 0.0), (math.cos(a) * 0.14, math.sin(a) * 0.14, 0.62), 0.022, 0.022, 4)
    _tb_lathe(fe, [(0.0, 0.58), (0.12, 0.58), (0.3, 0.74), (0.36, 0.9), (0.33, 0.9), (0.27, 0.76), (0.0, 0.68)], sd)
    lathe(co, [(0.3, 0.84), (0.16, 0.9), (0.001, 0.92)], sd, 1.5)
    if lod < 2:
        rng = random.Random(spec["seed"])
        for k in range(6):
            a = rng.uniform(0, 6.28)
            d = rng.uniform(0.05, 0.22)
            s = rng.uniform(0.04, 0.07)
            box(co, (math.cos(a) * d - s, math.sin(a) * d - s, 0.87), (math.cos(a) * d + s, math.sin(a) * d + s, 0.87 + s * 1.4), 1.5)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 1.6
        p0 = Vector((math.cos(a) * 0.08, math.sin(a) * 0.08, 0.88))
        p1 = Vector((math.cos(a) * 0.42, math.sin(a) * 0.42, 1.14))
        cyl(fe, p0, p1, 0.012, 0.012, 4)
        cyl(wd, p1, p1 + (p1 - p0).normalized() * 0.14, 0.022, 0.02, 5)
    return m.out()


def p_tb2_skull_pile(spec, lod):
    """Tas de crânes : pyramide d'une quinzaine de crânes, tournés au hasard.
    Dimension normalisée par le registre."""
    m = M()
    bn, dk = m.p("Bone"), m.p("Wood_Charred")
    rng = random.Random(spec["seed"])
    layers = [(8, 0.36, 0.1), (5, 0.2, 0.27), (1, 0.0, 0.44)] if lod < 2 else [(5, 0.3, 0.1), (1, 0.0, 0.3)]
    for n, d, z in layers:
        for k in range(n):
            a = 2 * math.pi * k / n + rng.uniform(-0.2, 0.2)
            c = Vector((math.cos(a) * d, math.sin(a) * d, z))
            look = Vector((math.cos(a + rng.uniform(-0.8, 0.8)), math.sin(a + rng.uniform(-0.8, 0.8)), rng.uniform(-0.3, 0.2)))
            up = Vector((rng.uniform(-0.25, 0.25), rng.uniform(-0.25, 0.25), 1))
            _tb2_skull(bn, dk if n < 8 else None, c, up, look, min(2, lod + (1 if n == 8 else 0)), 0.1)
    return m.out()


def p_tb2_skeleton_lying(spec, lod):
    """Squelette gisant sur le dos, un bras replié sur la poitrine, tête vers -Y.
    Cote : 0,9 x 1,8 x 0,25 m."""
    m = M()
    bn, dk = m.p("Bone"), m.p("Wood_Charred")
    J = {"neck": (0, -0.55, 0.06), "pelvis": (0, 0.05, 0.06), "fwd": (0, 0, 1), "head": (0.02, -0.7, 0.1),
         "head_up": (0.15, -1, 0.1), "head_fwd": (0.2, 0, 1),
         "elbow": ((-0.36, -0.3, 0.04), (0.3, -0.28, 0.06)), "hand": ((-0.42, -0.02, 0.03), (0.05, -0.2, 0.2)),
         "knee": ((-0.14, 0.5, 0.05), (0.2, 0.45, 0.14)), "foot": ((-0.16, 0.93, 0.04), (0.14, 0.88, 0.04))}
    _tb2_skeleton(bn, dk, J, lod)
    return m.out()


def p_tb2_skeleton_chained(spec, lod):
    """Squelette enchaîné : pilier de pierre, deux fers scellés en hauteur, squelette pendu
    par les poignets, genoux fléchis. Cote : 1,0 x 0,75 x 2,3 m."""
    m = M()
    st, fe, bn, dk = m.p("Stone_Wall"), m.p("Iron"), m.p("Bone"), m.p("Wood_Charred")
    box(st, (-0.3, -0.5, 0.0), (0.3, -0.1, 2.3), 0.6)
    box(st, (-0.36, -0.56, 0.0), (0.36, -0.04, 0.2), 0.6)
    hands = ((-0.42, -0.02, 1.86), (0.42, -0.02, 1.86))
    for s, h in zip((-1, 1), hands):
        _tb_ring(fe, (s * 0.2, -0.08, 2.1), 0.045, 0.012, 6, "x")
        _tb2_chain(fe, (s * 0.2, -0.06, 2.08), h, lod, 0.02)
        _tb_ring(fe, h, 0.04, 0.012, 6, "y")
    J = {"neck": (0, 0.02, 1.42), "pelvis": (0, 0.06, 0.82), "fwd": (0, 1, 0), "head": (0.03, 0.12, 1.47),
         "head_up": (0.1, 0.5, 1), "head_fwd": (0, 1, -0.8),
         "elbow": ((-0.33, 0.0, 1.58), (0.33, 0.0, 1.58)), "hand": hands,
         "knee": ((-0.13, 0.3, 0.5), (0.14, 0.26, 0.48)), "foot": ((-0.14, 0.08, 0.05), (0.15, 0.1, 0.05))}
    _tb2_skeleton(bn, dk, J, lod)
    return m.out()


def p_tb2_impaled(spec, lod):
    """Empalé : pal de bois épointé fiché dans un tas de pierres, squelette embroché par le
    tronc, membres pendants. Cote : 1,0 x 0,9 x 3,0 m."""
    m = M()
    rk, wd, bn, dk = m.p("Rock_Grey"), m.p("Wood_Weathered"), m.p("Bone"), m.p("Wood_Charred")
    lathe(rk, [(0.45, 0.0), (0.36, 0.16), (0.16, 0.26), (0.001, 0.28)], S(lod, 10), 0.6)
    API["tube"](wd, [Vector((0, 0, 0.1)), Vector((0.02, 0, 2.6)), Vector((0.03, 0, 3.0))], [0.06, 0.045, 0.006], S(lod, 6))
    J = {"neck": (0.03, 0.04, 2.5), "pelvis": (0.0, 0.03, 1.85), "fwd": (0, 1, 0), "head": (0.06, 0.16, 2.52),
         "head_up": (0.2, 0.7, 0.7), "head_fwd": (0, 0.6, -1),
         "elbow": ((-0.3, 0.05, 2.2), (0.32, 0.03, 2.22)), "hand": ((-0.34, 0.1, 1.9), (0.36, 0.08, 1.92)),
         "knee": ((-0.14, 0.12, 1.42), (0.15, 0.1, 1.4)), "foot": ((-0.16, 0.02, 0.98), (0.17, 0.0, 0.96))}
    _tb2_skeleton(bn, dk, J, lod)
    return m.out()


def p_tb2_head_pikes(spec, lod):
    """Têtes sur piques : trois hampes ferrées de hauteurs inégales plantées dans un cairn,
    un crâne fiché sur chacune. Cote : 1,3 x 0,8 x 2,7 m."""
    m = M()
    rk, wd, fe, bn, dk = m.p("Rock_Grey"), m.p("Wood_Dark"), m.p("Iron"), m.p("Bone"), m.p("Wood_Charred")
    lathe(rk, [(0.6, 0.0), (0.48, 0.14), (0.2, 0.24), (0.001, 0.26)], S(lod, 10), 0.6)
    for x, y, h, lean, look in ((-0.3, 0.05, 2.1, -0.1, (-0.3, 1, -0.2)), (0.02, -0.1, 2.6, 0.02, (0.1, 1, -0.3)), (0.33, 0.1, 1.8, 0.12, (0.4, 1, -0.1))):
        top = Vector((x + lean * h, y, h))
        cyl(wd, (x, y, 0.1), top, 0.028, 0.022, S(lod, 6))
        API["tube"](fe, [top, top + Vector((lean, 0, 1)).normalized() * 0.22], [0.02, 0.004], 4)
        _tb2_skull(bn, dk, top + Vector((lean * 0.05, 0, 0.02)), (lean, 0, 1), look, lod, 0.105)
    return m.out()


def p_tb2_corpse_shroud(spec, lod):
    """Corps sous linceul : forme allongée cousue dans un drap, trois liens de corde, tête
    vers -Y. Cote : 0,6 x 1,9 x 0,32 m."""
    m = M()
    cl, rp = m.p("Cloth_White"), m.p("Rope")
    prof = [(-0.95, 0.03, 0.1), (-0.85, 0.12, 0.13), (-0.68, 0.13, 0.14), (-0.58, 0.1, 0.11), (-0.4, 0.26, 0.15),
            (-0.1, 0.25, 0.15), (0.2, 0.2, 0.13), (0.6, 0.15, 0.1), (0.82, 0.12, 0.1), (0.95, 0.04, 0.12)]
    if lod == 2:
        prof = prof[::2] + [prof[-1]]
    seg = {0: 10, 1: 7, 2: 5}[lod]
    rings = []
    for (y, w, h) in prof:
        rings.append([Vector((math.cos(2 * math.pi * k / seg) * w, y, h + math.sin(2 * math.pi * k / seg) * h)) for k in range(seg)])
    for a, b in zip(rings[:-1], rings[1:]):
        for k in range(seg):
            _quad(cl, a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k])
    for ring, rev in ((rings[0], True), (rings[-1], False)):
        i = len(cl.v)
        cl.v += list(reversed(ring)) if rev else list(ring)
        cl.f.append(tuple(range(i, i + seg)))
        cl.uv.append([(0.5, 0.5)] * seg)
        cl.cn.append(None)
    if lod < 2:
        for y, w, h in ((-0.58, 0.105, 0.115), (0.0, 0.245, 0.15), (0.62, 0.155, 0.105)):
            pts = [Vector((math.cos(2 * math.pi * k / 8) * w, y, h + math.sin(2 * math.pi * k / 8) * h)) for k in range(9)]
            API["tube"](rp, pts, [0.012] * 9, 3)
    return m.out()


def p_tb2_organ_jars(spec, lod):
    """Bocaux d'organes : trois bocaux de verre bouchés à la cire, une masse sombre dans
    chacun, sur une planchette. Cote : 0,75 x 0,3 x 0,45 m."""
    m = M()
    wd, gl, wx, lt = m.p("Wood_Dark"), m.p("Glass_Green", True), m.p("Wax"), m.p("Leather")
    box(wd, (-0.37, -0.15, 0.0), (0.37, 0.15, 0.03))
    sd = S(lod, 10)
    for x, r, h in ((-0.23, 0.1, 0.36), (0.02, 0.075, 0.26), (0.24, 0.09, 0.3)):
        lathe_at(gl, x, 0.0, [(r * 0.9, 0.03), (r, 0.06), (r, 0.03 + h * 0.8), (r * 0.55, 0.03 + h)], sd)
        cyl(wx, (x, 0, 0.03 + h), (x, 0, 0.03 + h + 0.035), r * 0.6, r * 0.5, sd)
        if lod < 2:
            API["tube"](lt, [Vector((x, 0, 0.07)), Vector((x + r * 0.2, 0.01, 0.05 + h * 0.35)), Vector((x - r * 0.1, 0, 0.04 + h * 0.6))],
                        [r * 0.3, r * 0.55, r * 0.25], 6, 0.5, True)
    return m.out()


# ============================================================ boîte à outils, lot C3
# Décors de donjon, troisième lot : rituel et magie (demande du propriétaire du 07/12/2026 ;
# arbitrage Q3 a : motifs neutres, aucun blason du lore). `ref` du registre = « GD boîte à
# outils C3 ». Face avant vers +Y, origine au sol, au centre.
def _tb3_ball(part, c, r, lod, sides=None):
    """Sphère de rayon r centrée en c (parallèles réduits avec le niveau de détail)."""
    n = {0: 6, 1: 4, 2: 3}[lod]
    prof = [(max(0.004, r * math.sin(math.pi * k / n)), c[2] - r * math.cos(math.pi * k / n)) for k in range(n + 1)]
    lathe_at(part, c[0], c[1], prof, sides or S(lod, 10))


def _tb3_glow_band(gl, x0, x1, y, z, t=0.012):
    """Trait de rune lumineux sur une face tournée vers +Y (ou -Y si t < 0)."""
    box(gl, (min(x0, x1), min(y, y + t), z - 0.02), (max(x0, x1), max(y, y + t), z + 0.02))


def _tb3_runes(gl, rng, x0, x1, y, z0, z1, n, t=0.012):
    """Colonne de n signes abstraits (traits droits, sans alphabet réel) entre z0 et z1."""
    for k in range(n):
        z = z0 + (z1 - z0) * (k + 0.5) / n
        w = (x1 - x0)
        kind = rng.randrange(4)
        if kind == 0:
            _tb3_glow_band(gl, x0 + w * 0.15, x1 - w * 0.15, y, z, t)
        elif kind == 1:
            box(gl, (x0 + w * 0.45, min(y, y + t), z - 0.07), (x0 + w * 0.55, max(y, y + t), z + 0.07))
        elif kind == 2:
            _tb3_glow_band(gl, x0 + w * 0.15, x0 + w * 0.5, y, z + 0.035, t)
            _tb3_glow_band(gl, x0 + w * 0.5, x1 - w * 0.15, y, z - 0.035, t)
        else:
            box(gl, (x0 + w * 0.2, min(y, y + t), z - 0.06), (x0 + w * 0.3, max(y, y + t), z + 0.06))
            box(gl, (x1 - w * 0.3, min(y, y + t), z - 0.06), (x1 - w * 0.2, max(y, y + t), z + 0.06))


def p_tb3_ritual_circle(spec, lod):
    """Cercle rituel : couronne de pierre au ras du sol, anneau et étoile à cinq branches de
    laiton incrustés, cinq cierges aux pointes. Marchable. Cote : 4,0 x 4,0 x 0,35 m."""
    m = M()
    st, br = m.p("Stone_Carved"), m.p("Brass")
    sd = S(lod, 20)
    _tb_lathe(st, [(2.0, 0.0), (2.0, 0.04), (1.95, 0.05), (0.0, 0.05)], sd, 0.6)
    _tb_lathe(br, [(1.72, 0.05), (1.72, 0.058), (1.62, 0.058), (1.62, 0.05)], sd)
    pts = [Vector((math.sin(2 * math.pi * k / 5) * 1.62, math.cos(2 * math.pi * k / 5) * 1.62, 0.05)) for k in range(5)]
    if lod < 2:
        for k in range(5):
            a, b = pts[k], pts[(k + 2) % 5]
            d = (b - a).normalized()
            nrm = Vector((-d.y, d.x, 0)) * 0.025
            _quad(br, a - nrm + Vector((0, 0, 0.008)), a + nrm + Vector((0, 0, 0.008)), b + nrm + Vector((0, 0, 0.008)), b - nrm + Vector((0, 0, 0.008)))
            _quad(br, b - nrm + Vector((0, 0, 0.008)), b + nrm + Vector((0, 0, 0.008)), a + nrm + Vector((0, 0, 0.008)), a - nrm + Vector((0, 0, 0.008)))
    for p in pts:
        q = p * (1.84 / 1.62)
        cyl(br, Vector((q.x, q.y, 0.05)), Vector((q.x, q.y, 0.09)), 0.07, 0.05, S(lod, 8))
        candle(m, Vector((q.x, q.y, 0.09)), 0.24, 0.028, lod)
    return m.out()


def _tb3_slab(part, outline, y0, y1, uv=0.6):
    """Dalle dressée : contour CONVEXE [(x, z)…] donné en sens trigonométrique vu de face
    (x vers la droite, z vers le haut), épaisse de y0 à y1."""
    n = len(outline)
    for i in range(n):
        (ax, az), (bx, bz) = outline[i], outline[(i + 1) % n]
        e = math.hypot(bx - ax, bz - az)
        _quad(part, (ax, y1, az), (bx, y1, bz), (bx, y0, bz), (ax, y0, az),
              ((0, 0), (e * uv, 0), (e * uv, (y1 - y0) * uv), (0, (y1 - y0) * uv)))
    for y, order in ((y0, range(n)), (y1, range(n - 1, -1, -1))):
        i = len(part.v)
        part.v += [Vector((outline[k][0], y, outline[k][1])) for k in order]
        part.f.append(tuple(range(i, i + n)))
        part.uv.append([(outline[k][0] * uv, outline[k][1] * uv) for k in order])
        part.cn.append(None)


def p_tb3_rune_stone(spec, lod):
    """Pierre runique : dalle dressée, brute, au sommet cassé en biais, gravée d'une colonne
    de signes lumineux sur ses deux faces. Cote : 1,2 x 0,5 x 2,3 m."""
    m = M()
    rk, gl = m.p("Rock_Grey"), m.p("Crystal_Glow")
    rng = random.Random(spec["seed"])
    _tb_extrude(rk, [(-0.6, -0.25), (0.6, -0.25), (0.6, 0.25), (-0.6, 0.25)], 0.0, 0.12, 0.6)
    _tb3_slab(rk, [(-0.5, 0.12), (0.5, 0.12), (0.54, 1.3), (0.46, 1.95), (0.12, 2.3), (-0.3, 2.12), (-0.52, 1.5)], -0.17, 0.17)
    if lod < 2:
        _tb3_runes(gl, rng, -0.2, 0.2, 0.17, 0.4, 1.85, 7 if lod == 0 else 4)
        _tb3_runes(gl, rng, -0.2, 0.2, -0.17, 0.4, 1.85, 7 if lod == 0 else 4, -0.012)
    return m.out()


def p_tb3_rune_obelisk(spec, lod):
    """Obélisque runique : fût effilé sur socle à degrés, quatre bandeaux de signes lumineux,
    pyramidion de cristal. Cote : 1,3 x 1,3 x 4,0 m."""
    m = M()
    st, gl, ct = m.p("Stone_Carved"), m.p("Crystal_Glow"), m.p("Crystal_Tip")
    rng = random.Random(spec["seed"])
    box(st, (-0.65, -0.65, 0.0), (0.65, 0.65, 0.2), 0.6)
    box(st, (-0.5, -0.5, 0.2), (0.5, 0.5, 0.4), 0.6)
    b0, b1, z0, z1 = 0.36, 0.2, 0.4, 3.5
    for k in range(4):
        xf = Matrix.Rotation(k * math.pi / 2, 4, "Z")
        _quad(st, xf @ Vector((-b0, b0, z0)), xf @ Vector((b0, b0, z0)), xf @ Vector((b1, b1, z1)), xf @ Vector((-b1, b1, z1)),
              ((0, 0), (0.45, 0), (0.38, 1.9), (0.07, 1.9)))
        _quad(ct, xf @ Vector((-b1, b1, z1)), xf @ Vector((b1, b1, z1)), xf @ Vector((0.004, 0.004, 4.0)), xf @ Vector((-0.004, 0.004, 4.0)))
        if lod < 2:
            for j in range(3 if lod == 0 else 2):
                z = 1.0 + 0.8 * j
                w = b0 + (b1 - b0) * (z - z0) / (z1 - z0)
                box(gl, (-w * 0.7, w - 0.005, z - 0.03), (w * 0.7, w + 0.012, z + 0.03), 1.0, xf)
    return m.out()


def p_tb3_orb_pedestal(spec, lod):
    """Orbe sur colonne : fût de pierre, griffe de laiton à quatre branches, orbe lumineux.
    Cote : 0,7 x 0,7 x 1,75 m."""
    m = M()
    st, br, gl = m.p("Stone_Carved"), m.p("Brass"), m.p("Crystal_Glow")
    sd = S(lod, 10)
    lathe(st, [(0.35, 0.0), (0.35, 0.1), (0.24, 0.16), (0.17, 0.3), (0.15, 1.0), (0.22, 1.1), (0.26, 1.18), (0.001, 1.18)], sd, 0.6)
    _tb3_ball(gl, (0, 0, 1.5), 0.22, lod)
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        u = Vector((math.cos(a), math.sin(a), 0))
        API["tube"](br, [u * 0.1 + Vector((0, 0, 1.18)), u * 0.27 + Vector((0, 0, 1.36)), u * 0.21 + Vector((0, 0, 1.62))], [0.022, 0.018, 0.008], 4)
    return m.out()


def p_tb3_crystal_pylon(spec, lod):
    """Pylône à cristal : pile carrée à chapiteau, deux crochets de fer, grand cristal dressé
    au sommet. Borne une barrière magique. Cote : 0,8 x 0,8 x 2,6 m."""
    m = M()
    st, fe, ct = m.p("Stone_Wall"), m.p("Iron"), m.p("Crystal_Tip")
    rng = random.Random(spec["seed"])
    box(st, (-0.4, -0.4, 0.0), (0.4, 0.4, 0.16), 0.6)
    box(st, (-0.28, -0.28, 0.16), (0.28, 0.28, 1.5), 0.6)
    box(st, (-0.36, -0.36, 1.5), (0.36, 0.36, 1.64), 0.6)
    _prism(ct, (0, 0, 1.64), _poly(rng, 0.17, 6 if lod == 0 else 5), 0.95, (0.03, -0.02), (0.02, 0.01), 0.6, tip_part=ct)
    if lod < 2:
        for s in (-1, 1):
            API["tube"](fe, [Vector((s * 0.3, 0, 1.64)), Vector((s * 0.3, 0, 1.9)), Vector((s * 0.16, 0, 2.0))], [0.02, 0.018, 0.012], 4)
        _prism(ct, (0.16, 0.12, 1.64), _poly(rng, 0.07, 5), 0.35, (0.01, 0.01), (0.1, 0.08), 0.6, tip_part=ct)
    return m.out()


def p_tb3_lectern(spec, lod):
    """Lutrin au grimoire : pied tourné sur trépied, tablette inclinée, grand livre ouvert,
    signet rouge, chaîne. Cote : 0,8 x 0,7 x 1,45 m."""
    m = M()
    wd, pg, lt, fe = m.p("Wood_Dark"), m.p("Paper"), m.p("Leather"), m.p("Iron")
    sd = S(lod, 8)
    box(wd, (-0.3, -0.3, 0.0), (0.3, 0.3, 0.06))
    lathe(wd, [(0.14, 0.06), (0.06, 0.16), (0.05, 0.6), (0.085, 0.68), (0.05, 0.76), (0.06, 1.05)], sd)
    tilt = Matrix.Translation((0, 0, 1.12)) @ Matrix.Rotation(math.radians(-28), 4, "X")
    box(wd, (-0.38, -0.27, -0.03), (0.38, 0.27, 0.0), 1.0, tilt)
    box(wd, (-0.38, 0.25, 0.0), (0.38, 0.28, 0.05), 1.0, tilt)                  # rebord bas (vers le lecteur)
    box(lt, (-0.33, -0.22, 0.0), (0.33, 0.23, 0.02), 1.0, tilt)
    for s in (-1, 1):
        box(pg, (min(0.005 * s, 0.31 * s), -0.2, 0.02), (max(0.005 * s, 0.31 * s), 0.21, 0.06), 1.0, tilt)
    if lod < 2:
        box(m.p("Cloth_Red"), (-0.015, -0.1, 0.06), (0.015, 0.3, 0.064), 1.0, tilt)
        _tb2_chain(fe, tilt @ Vector((0.36, 0.2, 0.0)), Vector((0.12, 0.05, 0.62)), lod, 0.1)
    return m.out()


def p_tb3_cauldron(spec, lod):
    """Chaudron de sorcière : marmite ventrue sur trépied de fer, bûches calcinées dessous,
    brouet vert au ras du bord, louche. Cote : 1,1 x 1,1 x 1,05 m."""
    m = M()
    fe, ch, br = m.p("Iron"), m.p("Wood_Charred"), m.p("Glass_Green")
    sd = S(lod, 12)
    _tb_lathe(fe, [(0.0, 0.26), (0.3, 0.3), (0.46, 0.5), (0.48, 0.7), (0.42, 0.86), (0.46, 0.9), (0.4, 0.9), (0.38, 0.84)], sd)
    _tb_lathe(br, [(0.38, 0.84), (0.0, 0.84)], sd)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.4
        cyl(fe, (math.cos(a) * 0.52, math.sin(a) * 0.52, 0.0), (math.cos(a) * 0.36, math.sin(a) * 0.36, 0.44), 0.025, 0.025, 4)
    for k in range({0: 4, 1: 3, 2: 2}[lod]):
        a = k * 0.9 + 0.3
        d = Vector((math.cos(a), math.sin(a), 0)) * 0.34
        cyl(ch, Vector((0, 0, 0.06 + 0.03 * k)) - d, Vector((0, 0, 0.06 + 0.03 * k)) + d, 0.05, 0.045, 5)
    if lod < 2:
        cyl(m.p("Wood_Dark"), (0.2, 0.1, 0.82), (0.5, 0.26, 1.05), 0.014, 0.014, 4)
        for s in (-1, 1):
            _tb_ring(fe, (s * 0.47, 0.0, 0.8), 0.05, 0.012, 6, "y")
    return m.out()


def p_tb3_idol(spec, lod):
    """Idole de pierre : figure trapue assise en tailleur, ventre rond, mains sur les
    genoux, tête ronde à deux cornes, yeux de cristal. Aucune figure du lore.
    Cote : 1,2 x 0,9 x 1,7 m."""
    m = M()
    st, gl = m.p("Stone_Carved"), m.p("Crystal_Glow")
    sd = S(lod, 10)
    tb = {0: 6, 1: 5, 2: 4}[lod]
    box(m.p("Stone_Wall"), (-0.55, -0.45, 0.0), (0.55, 0.45, 0.18), 0.6)
    _tb_lathe(st, [(0.0, 0.18), (0.36, 0.18), (0.4, 0.5), (0.36, 0.82), (0.24, 1.08), (0.16, 1.16), (0.0, 1.16)], sd, 0.6)   # ventre et torse
    for s in (-1, 1):
        API["tube"](st, [Vector((s * 0.12, 0.3, 0.3)), Vector((s * 0.42, 0.24, 0.32)), Vector((s * 0.5, -0.05, 0.3))], [0.11, 0.13, 0.11], tb, 0.6, True)   # jambe repliée
        API["tube"](st, [Vector((s * 0.3, 0.0, 1.02)), Vector((s * 0.46, 0.06, 0.74)), Vector((s * 0.4, 0.24, 0.46))], [0.1, 0.085, 0.075], tb, 0.6, True)   # bras, main au genou
    _tb3_ball(st, (0.0, 0.02, 1.36), 0.27, lod, sd)                                                       # tête
    for s in (-1, 1):
        API["tube"](st, [Vector((s * 0.2, 0.0, 1.5)), Vector((s * 0.36, 0.0, 1.6)), Vector((s * 0.34, 0.0, 1.72))], [0.07, 0.055, 0.012], tb)
        if lod < 2:
            box(gl, (s * 0.11 - 0.04, 0.24, 1.36), (s * 0.11 + 0.04, 0.275, 1.42))
    if lod < 2:
        box(st, (-0.05, 0.24, 1.24), (0.05, 0.31, 1.36), 0.6)                                              # nez
    return m.out()


def p_tb3_offering_bowl(spec, lod):
    """Vasque d'offrandes : coupe de pierre sur fût court, emplie de pièces d'or.
    Cote : 0,9 x 0,9 x 0,95 m."""
    m = M()
    st, go = m.p("Stone_Carved"), m.p("Gold")
    sd = S(lod, 12)
    _tb_lathe(st, [(0.3, 0.0), (0.3, 0.08), (0.14, 0.14), (0.12, 0.5), (0.2, 0.6), (0.42, 0.82), (0.45, 0.9), (0.4, 0.9), (0.34, 0.8)], sd, 0.6)
    _tb_lathe(go, [(0.36, 0.82), (0.2, 0.9), (0.0, 0.95)], sd, 2.0)
    if lod == 0:
        rng = random.Random(spec["seed"])
        for k in range(8):
            a, d = rng.uniform(0, 6.28), rng.uniform(0.05, 0.3)
            cyl(go, (math.cos(a) * d, math.sin(a) * d, 0.92 - d * 0.2), (math.cos(a) * d, math.sin(a) * d, 0.93 - d * 0.2), 0.035, 0.035, 6)
    return m.out()


def p_tb3_incense_burner(spec, lod):
    """Encensoir : cassolette de laiton ajourée à couvercle conique, suspendue par trois
    chaînettes à un trépied. Cote : 0,8 x 0,8 x 1,5 m."""
    m = M()
    br, fe = m.p("Brass"), m.p("Iron")
    top = Vector((0, 0, 1.45))
    for k in range(3):
        a = 2 * math.pi * k / 3
        foot = Vector((math.cos(a) * 0.4, math.sin(a) * 0.4, 0.0))
        cyl(fe, foot, top, 0.018, 0.014, 4)
        _tb2_chain(br, top - Vector((0, 0, 0.1)), Vector((math.cos(a + 1.0) * 0.14, math.sin(a + 1.0) * 0.14, 0.82)), min(2, lod + 1), 0.0)
    sd = S(lod, 10)
    lathe(br, [(0.001, 0.56), (0.12, 0.6), (0.17, 0.72), (0.15, 0.82), (0.16, 0.84), (0.1, 0.96), (0.02, 1.06), (0.001, 1.08)], sd)
    if lod < 2:
        cyl(fe, (0, 0, 0.82), (0, 0, 0.845), 0.165, 0.165, sd, False)
    return m.out()


def p_tb3_bone_totem(spec, lod):
    """Totem d'os : mât planté dans un cairn, trois crânes étagés, os croisés liés de corde,
    lambeaux de fourrure. Cote : 1,1 x 0,7 x 2,9 m."""
    m = M()
    rk, wd, bn, dk, rp, fu = m.p("Rock_Grey"), m.p("Wood_Dark"), m.p("Bone"), m.p("Wood_Charred"), m.p("Rope"), m.p("Fur")
    lathe(rk, [(0.5, 0.0), (0.4, 0.14), (0.16, 0.24), (0.001, 0.26)], S(lod, 10), 0.6)
    cyl(wd, (0, 0, 0.1), (0, 0, 2.6), 0.055, 0.04, S(lod, 6))
    for z, r in ((2.68, 0.12), (2.0, 0.1), (1.42, 0.1)):
        _tb2_skull(bn, dk, (0, 0.05 if z < 2.5 else 0.0, z), (0, 0, 1), (0, 1, -0.1), lod, r)
    for z in (2.32, 1.72):
        for a in (0.6, -0.6):
            d = Vector((math.cos(a), 0, math.sin(a))) * 0.5
            API["tube"](bn, [Vector((0, 0.06, z)) - d, Vector((0, 0.06, z)) + d], [0.03, 0.03], {0: 5, 1: 4, 2: 3}[lod], 0.5, True)
        if lod < 2:
            _tb_ring(rp, (0, 0.03, z), 0.07, 0.014, 6, "y")
    if lod < 2:
        for s in (-1, 1):
            _quad(fu, (s * 0.42, 0.06, 2.32), (s * 0.5, 0.06, 2.3), (s * 0.48, 0.07, 1.85), (s * 0.4, 0.07, 1.9))
            _quad(fu, (s * 0.4, 0.07, 1.9), (s * 0.48, 0.07, 1.85), (s * 0.5, 0.06, 2.3), (s * 0.42, 0.06, 2.32))
    return m.out()


def p_tb3_scrying_basin(spec, lod):
    """Bassin de divination : vasque large sur trois pieds griffus, eau immobile, cercle de
    laiton gravé. Cote : 1,5 x 1,5 x 0,95 m."""
    m = M()
    st, br, wa = m.p("Stone_Carved"), m.p("Brass"), m.p("Water_Still")
    sd = S(lod, 14)
    _tb_lathe(st, [(0.0, 0.42), (0.4, 0.46), (0.68, 0.7), (0.75, 0.9), (0.66, 0.9), (0.6, 0.74)], sd, 0.6)
    _tb_lathe(wa, [(0.63, 0.84), (0.0, 0.84)], sd)
    _tb_lathe(br, [(0.76, 0.9), (0.76, 0.95), (0.66, 0.95), (0.66, 0.9)], sd)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.5
        u = Vector((math.cos(a), math.sin(a), 0))
        API["tube"](st, [u * 0.62, u * 0.5 + Vector((0, 0, 0.3)), u * 0.42 + Vector((0, 0, 0.58))], [0.09, 0.075, 0.06], {0: 6, 1: 5, 2: 4}[lod])
    return m.out()


def p_tb3_rune_arch(spec, lod):
    """Arche runique : deux piles gravées de signes lumineux, linteau, clef de cristal.
    Passage libre de 2,0 m entre les piles. Cote : 3,4 x 0,7 x 3,7 m."""
    m = M()
    st, gl, ct = m.p("Stone_Carved"), m.p("Crystal_Glow"), m.p("Crystal_Tip")
    rng = random.Random(spec["seed"])
    for s in (-1, 1):
        box(st, (s * 1.35 - 0.4, -0.35, 0.0), (s * 1.35 + 0.4, 0.35, 0.2), 0.6)
        box(st, (s * 1.35 - 0.3, -0.27, 0.2), (s * 1.35 + 0.3, 0.27, 2.9), 0.6)
        if lod < 2:
            _tb3_runes(gl, rng, s * 1.35 - 0.16, s * 1.35 + 0.16, 0.27, 0.6, 2.7, 8 if lod == 0 else 4)
            _tb3_runes(gl, rng, s * 1.35 - 0.16, s * 1.35 + 0.16, -0.27, 0.6, 2.7, 8 if lod == 0 else 4, -0.012)
    box(st, (-1.7, -0.32, 2.9), (1.7, 0.32, 3.3), 0.6)
    box(st, (-1.5, -0.27, 3.3), (1.5, 0.27, 3.45), 0.6)
    _prism(ct, (0, 0, 3.3), _poly(rng, 0.2, 6 if lod == 0 else 5), 0.4, (0.0, 0.0), (0.0, 0.0), 0.6, tip_part=ct)
    return m.out()


def p_tb3_candle_cluster(spec, lod):
    """Cierges fondus : une douzaine de bougies de tailles inégales soudées par une coulée
    de cire. Dimension normalisée par le registre."""
    m = M()
    wx = m.p("Wax")
    rng = random.Random(spec["seed"])
    lathe(wx, [(0.34, 0.0), (0.28, 0.02), (0.12, 0.04), (0.001, 0.045)], S(lod, 10))
    for k in range({0: 12, 1: 8, 2: 4}[lod]):
        a, d = rng.uniform(0, 6.28), rng.uniform(0.0, 0.26)
        candle(m, Vector((math.cos(a) * d, math.sin(a) * d, 0.02)), rng.uniform(0.08, 0.34), rng.uniform(0.018, 0.032), lod)
    return m.out()


def p_tb3_skull_candle(spec, lod):
    """Crâne à la bougie : crâne posé, cierge fiché au sommet, coulées de cire.
    Cote : 0,25 x 0,3 x 0,4 m."""
    m = M()
    bn, dk, wx = m.p("Bone"), m.p("Wood_Charred"), m.p("Wax")
    _tb2_skull(bn, dk, (0, 0, 0.115), (0, 0, 1), (0, 1, 0), lod, 0.11)
    cyl(wx, (0, 0, 0.2), (0, 0, 0.235), 0.07, 0.045, S(lod, 8))
    candle(m, Vector((0, 0, 0.23)), 0.16, 0.022, lod)
    if lod < 2:
        for a in (0.4, 2.3, 4.4):
            API["tube"](wx, [Vector((math.cos(a) * 0.06, math.sin(a) * 0.06, 0.22)), Vector((math.cos(a) * 0.1, math.sin(a) * 0.1, 0.14))], [0.014, 0.008], 4)
    return m.out()


def p_tb3_relic_casket(spec, lod):
    """Coffret reliquaire : coffre d'or à couvercle bombé cerclé de laiton, gemme en
    façade, sur coussin rouge et tabouret de pierre. Cote : 0,7 x 0,5 x 1,05 m."""
    m = M()
    st, cl, go, br = m.p("Stone_Carved"), m.p("Cloth_Red"), m.p("Gold"), m.p("Brass")
    box(st, (-0.35, -0.25, 0.0), (0.35, 0.25, 0.08), 0.6)
    box(st, (-0.24, -0.17, 0.08), (0.24, 0.17, 0.56), 0.6)
    box(st, (-0.33, -0.23, 0.56), (0.33, 0.23, 0.64), 0.6)
    box(cl, (-0.29, -0.2, 0.64), (0.29, 0.2, 0.71))
    box(go, (-0.22, -0.13, 0.71), (0.22, 0.13, 0.87))

    def lid(part, x0, x1, ry, rz, z, caps):
        n = {0: 6, 1: 4, 2: 3}[lod]
        arc = [(ry * math.cos(math.pi * k / n), z + rz * math.sin(math.pi * k / n)) for k in range(n + 1)]
        for (y0, z0), (y1, z1) in zip(arc[:-1], arc[1:]):
            _quad(part, (x1, y0, z0), (x1, y1, z1), (x0, y1, z1), (x0, y0, z0))
        if caps:
            for x, order in ((x1, range(n, -1, -1)), (x0, range(n + 1))):
                i = len(part.v)
                part.v += [Vector((x, arc[k][0], arc[k][1])) for k in order]
                part.f.append(tuple(range(i, i + n + 1)))
                part.uv.append([(arc[k][0], arc[k][1] - z) for k in order])
                part.cn.append(None)

    lid(go, -0.22, 0.22, 0.13, 0.16, 0.87, True)
    if lod < 2:
        for x in (-0.15, 0.15):
            box(br, (x - 0.025, -0.136, 0.71), (x + 0.025, 0.136, 0.87))
            lid(br, x - 0.025, x + 0.025, 0.136, 0.167, 0.87, True)
        box(br, (-0.225, -0.135, 0.855), (0.225, 0.135, 0.885))
        _tb3_ball(m.p("Crystal_Tip"), (0.0, 0.13, 0.8), 0.035, lod, 6)
    return m.out()


def p_tb3_ritual_banner(spec, lod):
    """Bannière de rite : hampe sur pied de pierre, traverse, drap rouge à pointe, bande
    d'or et losange (motif neutre, aucun blason du lore). Cote : 1,1 x 0,5 x 3,3 m."""
    m = M()
    st, wd, cl, go = m.p("Stone_Wall"), m.p("Wood_Dark"), m.p("Cloth_Red"), m.p("Gold")
    box(st, (-0.25, -0.25, 0.0), (0.25, 0.25, 0.22), 0.6)
    cyl(wd, (0, 0, 0.22), (0, 0, 3.25), 0.035, 0.03, S(lod, 6))
    cyl(wd, (-0.55, 0, 3.05), (0.55, 0, 3.05), 0.025, 0.025, S(lod, 6))
    cyl(go, (0, 0, 3.25), (0, 0, 3.3), 0.05, 0.01, S(lod, 6))
    out = [(-0.5, 3.03), (0.5, 3.03), (0.5, 1.35), (0.0, 1.0), (-0.5, 1.35)]
    for y, rev in ((0.045, False), (0.035, True)):
        for tri in ((0, 1, 2), (0, 2, 4), (4, 2, 3)):
            t = [Vector((out[k][0], y, out[k][1])) for k in tri]
            if rev:
                t.reverse()
            i = len(cl.v)
            cl.v += t
            cl.f.append((i, i + 1, i + 2))
            cl.uv.append([(v.x, v.z) for v in t])
            cl.cn.append(None)
    box(go, (-0.5, 0.046, 2.78), (0.5, 0.052, 2.88))
    if lod < 2:
        loz = [(0.0, 2.45), (0.22, 2.1), (0.0, 1.75), (-0.22, 2.1)]
        _quad(go, *[(x, 0.05, z) for x, z in loz])
    return m.out()


def p_tb3_spell_scrolls(spec, lod):
    """Rouleaux de sorts : tas de parchemins roulés, un rouleau à demi déroulé, sceau de
    cire. Dimension normalisée par le registre."""
    m = M()
    pg, wx = m.p("Paper"), m.p("Wax")
    rng = random.Random(spec["seed"])
    for k in range({0: 7, 1: 5, 2: 3}[lod]):
        a = rng.uniform(0, 3.14)
        c = Vector((rng.uniform(-0.2, 0.2), rng.uniform(-0.15, 0.15), 0.035 + 0.06 * (k // 4)))
        d = Vector((math.cos(a), math.sin(a), 0)) * rng.uniform(0.16, 0.22)
        cyl(pg, c - d, c + d, 0.035, 0.035, {0: 8, 1: 6, 2: 4}[lod])
    box(pg, (0.12, -0.34, 0.0), (0.46, -0.02, 0.006))
    cyl(pg, (0.12, -0.34, 0.03), (0.46, -0.34, 0.03), 0.03, 0.03, {0: 8, 1: 6, 2: 4}[lod])
    if lod < 2:
        cyl(wx, (0.3, -0.08, 0.006), (0.3, -0.08, 0.016), 0.035, 0.03, 6)
    return m.out()


def p_tb3_summoning_stones(spec, lod):
    """Pierres d'invocation : cinq pierres levées en cercle (rayon 1,8 m), chacune coiffée
    d'un éclat lumineux, tournées vers le centre. On passe entre elles. Cote : 4,2 x 4,1 x 1,9 m."""
    m = M()
    rk, ct = m.p("Rock_Grey"), m.p("Crystal_Tip")
    rng = random.Random(spec["seed"])
    for k in range(5):
        a = 2 * math.pi * k / 5
        c = Vector((math.sin(a) * 1.8, math.cos(a) * 1.8, 0))
        xf = Matrix.Translation(c) @ Matrix.Rotation(-a, 4, "Z")
        h = rng.uniform(1.25, 1.55)
        box(rk, (-0.3, -0.2, 0.0), (0.3, 0.2, h * 0.55), 0.6, xf)
        box(rk, (-0.26, -0.17, h * 0.55), (0.24, 0.17, h), 0.6, xf)
        _prism(ct, (c.x, c.y, h), _poly(rng, 0.09, 5), 0.3, (0.01, 0.01), (0.0, 0.0), 0.6, tip_part=ct)
    return m.out()


def p_tb3_magic_brazier(spec, lod):
    """Brasero à flamme froide : coupe de pierre sur colonne torse, flamme froide
    à plusieurs langues torses (cœur lumineux). Cote : 0,9 x 0,9 x 2,1 m."""
    m = M()
    st, gl = m.p("Stone_Carved"), m.p("Crystal_Glow")
    sd = S(lod, 10)
    _tb_lathe(st, [(0.38, 0.0), (0.38, 0.1), (0.2, 0.18), (0.14, 0.5), (0.18, 0.8), (0.13, 1.05), (0.2, 1.15), (0.42, 1.34), (0.45, 1.42), (0.38, 1.42), (0.3, 1.34), (0.0, 1.3)], sd, 0.6)
    rng = random.Random(spec["seed"])
    ct = m.p("Crystal_Tip")
    for k, (dx, dy, h, r) in enumerate(((0.0, 0.0, 0.72, 0.15), (0.15, 0.07, 0.46, 0.1), (-0.13, -0.09, 0.52, 0.11), (0.02, -0.16, 0.38, 0.09))):
        if lod == 2 and k:
            break
        sw = rng.uniform(-0.07, 0.07)
        API["tube"](gl if k == 0 else ct,
                    [Vector((dx, dy, 1.32)), Vector((dx * 1.25, dy * 1.25, 1.32 + h * 0.3)),
                     Vector((dx * 0.8 + sw, dy * 0.8 - sw, 1.32 + h * 0.68)), Vector((dx * 0.5 - sw, dy * 0.5 + sw, 1.32 + h))],
                    [r * 0.7, r, r * 0.55, 0.008], {0: 6, 1: 5, 2: 4}[lod])
    return m.out()


def p_tb3_star_table(spec, lod):
    """Table des astres : table ronde, carte du ciel de parchemin, compas de laiton, deux
    cierges, pile de livres. Cote : 1,5 x 1,5 x 1,15 m."""
    m = M()
    wd, pg, br, bk = m.p("Wood_Dark"), m.p("Paper"), m.p("Brass"), m.p("Book_Covers")
    sd = S(lod, 14)
    _tb_lathe(wd, [(0.2, 0.74), (0.75, 0.74), (0.75, 0.8), (0.0, 0.8)], sd)
    lathe(wd, [(0.34, 0.0), (0.3, 0.06), (0.09, 0.14), (0.08, 0.66), (0.2, 0.74)], S(lod, 8))
    _tb_lathe(pg, [(0.55, 0.8), (0.55, 0.806), (0.0, 0.806)], sd)
    if lod < 2:
        for r in (0.2, 0.38):
            _tb_lathe(br, [(r, 0.806), (r, 0.81), (r - 0.012, 0.81), (r - 0.012, 0.806)], sd)
        API["tube"](br, [Vector((0.1, 0.05, 0.81)), Vector((0.2, 0.2, 0.9)), Vector((0.34, 0.12, 0.81))], [0.008, 0.012, 0.008], 4)
        box(bk, (-0.62, -0.2, 0.8), (-0.36, 0.0, 0.86))
        box(bk, (-0.6, -0.18, 0.86), (-0.38, -0.02, 0.91))
    for (x, y) in ((0.45, -0.4), (-0.3, 0.52)):
        cyl(br, (x, y, 0.8), (x, y, 0.84), 0.05, 0.035, S(lod, 8))
        candle(m, Vector((x, y, 0.84)), 0.26, 0.024, lod)
    return m.out()


def p_tb3_ward_stone(spec, lod):
    """Borne de garde : petite borne taillée, un signe lumineux par face, éclat de cristal
    serti au sommet. Délimite un cercle protégé. Cote : 0,5 x 0,5 x 1,1 m."""
    m = M()
    st, gl, ct = m.p("Stone_Carved"), m.p("Crystal_Glow"), m.p("Crystal_Tip")
    rng = random.Random(spec["seed"])
    box(st, (-0.25, -0.25, 0.0), (0.25, 0.25, 0.1), 0.6)
    _tb_extrude(st, [(-0.18, -0.18), (0.18, -0.18), (0.18, 0.18), (-0.18, 0.18)], 0.1, 0.8, 0.6)
    _prism(ct, (0, 0, 0.8), _poly(rng, 0.1, 5), 0.3, (0.01, 0.0), (0.0, 0.0), 0.6, tip_part=ct)
    if lod < 2:
        for k in range(4):
            xf = Matrix.Rotation(k * math.pi / 2, 4, "Z")
            box(gl, (-0.09, 0.18, 0.56), (0.09, 0.19, 0.6), 1.0, xf)       # signe neutre : deux traits
            box(gl, (-0.025, 0.18, 0.42), (0.025, 0.19, 0.47), 1.0, xf)    # et un point
            box(gl, (-0.09, 0.18, 0.29), (0.09, 0.19, 0.33), 1.0, xf)
    return m.out()


def p_tb3_shrine(spec, lod):
    """Oratoire : édicule de pierre à deux colonnettes et fronton, niche abritant une
    figurine dorée, deux cierges, coupe d'offrande. Cote : 1,4 x 0,8 x 2,45 m."""
    m = M()
    st, cv, go = m.p("Stone_Wall"), m.p("Stone_Carved"), m.p("Gold")
    box(st, (-0.7, -0.4, 0.0), (0.7, 0.4, 0.9), 0.6)
    box(cv, (-0.75, -0.42, 0.9), (0.75, 0.42, 1.0), 0.6)
    box(cv, (-0.6, -0.36, 1.0), (0.6, -0.2, 1.95), 0.6)                         # fond de niche
    for s in (-1, 1):
        cyl(cv, (s * 0.52, 0.2, 1.0), (s * 0.52, 0.2, 1.9), 0.075, 0.065, S(lod, 8))
        box(cv, (s * 0.62 - 0.04, -0.2, 1.0), (s * 0.62 + 0.04, 0.1, 1.95), 0.6)
    box(cv, (-0.72, -0.4, 1.9), (0.72, 0.36, 2.05), 0.6)
    for y, rev in ((0.36, False), (-0.4, True)):                               # fronton
        t = [Vector((-0.72, y, 2.05)), Vector((0.72, y, 2.05)), Vector((0.0, y, 2.45))]
        if rev:
            t.reverse()
        i = len(cv.v)
        cv.v += t
        cv.f.append((i, i + 1, i + 2))
        cv.uv.append([(0, 0), (0.9, 0), (0.45, 0.3)])
        cv.cn.append(None)
    for s in (-1, 1):
        p = [(s * 0.72, 0.36, 2.05), (s * 0.72, -0.4, 2.05), (0.0, -0.4, 2.45), (0.0, 0.36, 2.45)]
        if s < 0:
            p.reverse()
        _quad(cv, *p)
    lathe_at(go, 0.0, -0.05, [(0.1, 1.0), (0.07, 1.06), (0.09, 1.3), (0.05, 1.42), (0.075, 1.52), (0.001, 1.6)], S(lod, 8))
    for s in (-1, 1):
        candle(m, Vector((s * 0.3, 0.12, 1.0)), 0.22, 0.024, lod)
    if lod < 2:
        _tb_lathe(cv, [(0.06, 1.0), (0.11, 1.08), (0.09, 1.08), (0.05, 1.03), (0.0, 1.03)], S(lod, 8), 1.0, (0.0, 0.26))
    return m.out()


# =====================================================================================
# Boîte à outils — lots C4 à C9 (10/12/2026) : nature de grotte, décor mural et objets
# suspendus, artisanat et alchimie, guerre, aquatique, remplissage de sol.
# Conventions : X largeur, Y profondeur (face vers +Y), Z haut ; le point le plus bas est
# à z = 0. Objet MURAL : son dos (côté mur) est en -Y. Objet SUSPENDU : son sommet touche
# la voûte (pose : toolbox::PlaceHanging). Motifs neutres (aucun blason du lore).
# =====================================================================================

def _tb4_blob(part, rng, c, rx, rz, lod, uv=0.6, jit=0.18):
    """Bloc arrondi irrégulier (rocher, tas, ballot) : sphère aplatie de demi-largeur rx et
    de demi-hauteur rz, centrée en c, aux anneaux décalés au hasard."""
    n = {0: 6, 1: 4, 2: 3}[lod]
    pts, radii = [], []
    for k in range(n + 1):
        t = k / n
        off = jit * min(rx, rz) * 0.5   # décalage borné par la plus petite dimension : pas de bascule
        pts.append(Vector((c[0] + rng.uniform(-off, off), c[1] + rng.uniform(-off, off), c[2] - rz + 2 * rz * t)))
        radii.append(max(0.01, rx * math.sin(math.pi * t) * rng.uniform(1 - jit, 1 + jit)))
    API["tube"](part, pts, radii, {0: 8, 1: 6, 2: 5}[lod], uv, True)


def _tb4_stalactite(part, rng, top, h, r, lod):
    """Concrétion pendue : large en haut (point `top`, contre la voûte), pointe en bas."""
    n = {0: 6, 1: 4, 2: 2}[lod]
    pts, radii = [], []
    for k in range(n + 1):
        t = k / n
        pts.append(Vector(top) + Vector((rng.uniform(-0.05, 0.05) * r * 3 * t, rng.uniform(-0.05, 0.05) * r * 3 * t, -h * t)))
        radii.append(max(0.01, r * (1 - t) ** 1.25 * rng.uniform(0.85, 1.12) + 0.012))
    API["tube"](part, pts, radii, {0: 9, 1: 7, 2: 5}[lod], 0.6)


def _tb4_flask(gl, ck, x, y, z, r, h, sides):
    """Fiole ventrue à col droit, posée en (x, y, z), bouchée de liège."""
    _tb_lathe(gl, [(0.0, z), (r * 0.8, z), (r, z + h * 0.25), (r * 0.8, z + h * 0.5), (r * 0.3, z + h * 0.68),
                   (r * 0.3, z + h * 0.92), (0.0, z + h * 0.92)], sides, 1.0, (x, y))
    _tb_lathe(ck, [(r * 0.32, z + h * 0.9), (r * 0.32, z + h), (0.0, z + h)], max(4, sides // 2), 1.0, (x, y))


# ---------------------------------------------------------------- C4 : nature de grotte

def p_tb4_stalactite(spec, lod):
    """Stalactite : une grande concrétion pendue à la voûte et deux petites. Suspendue
    (sommet contre la voûte). Dimension normalisée par le registre (variantes par graine)."""
    m = M()
    rk = m.p("Rock_Grey")
    rng = random.Random(spec["seed"])
    H = 1.7
    _tb_lathe(rk, [(0.0, H - 0.12), (0.5, H), (0.0, H)], S(lod, 10), 0.6)
    _tb4_stalactite(rk, rng, (0, 0, H - 0.02), H - 0.02, 0.3, lod)
    for k in range({0: 2, 1: 2, 2: 1}[lod]):
        a = rng.uniform(0, 2 * math.pi)
        _tb4_stalactite(rk, rng, (math.cos(a) * 0.3, math.sin(a) * 0.3, H - 0.03), rng.uniform(0.4, 0.8), 0.13, lod)
    return m.out()


def p_tb4_stalactite_cluster(spec, lod):
    """Rideau de stalactites : une dizaine de concrétions de tailles inégales sous une croûte
    de voûte. Suspendu. Cote : 2,4 x 1,6 x 1,3 m."""
    m = M()
    rk = m.p("Rock_Grey")
    rng = random.Random(spec["seed"])
    H = 1.3
    _tb_extrude(rk, [(-1.2, -0.8), (1.2, -0.8), (1.2, 0.8), (-1.2, 0.8)], H - 0.1, H, 0.6)
    for k in range({0: 10, 1: 7, 2: 4}[lod]):
        x, y = rng.uniform(-1.0, 1.0), rng.uniform(-0.6, 0.6)
        _tb4_stalactite(rk, rng, (x, y, H - 0.08), rng.uniform(0.35, 1.2) if k else 1.22, rng.uniform(0.1, 0.2), lod)
    return m.out()


def p_tb4_cave_column_broken(spec, lod):
    """Colonne de grotte brisée : souche de concrétion et ses morceaux tombés autour.
    Cote : 2,0 x 1,8 x 1,4 m."""
    m = M()
    rk = m.p("Rock_Grey")
    rng = random.Random(spec["seed"])
    _tb_lathe(rk, [(0.0, 0.0), (0.72, 0.0), (0.52, 0.3), (0.4, 0.85), (0.44, 1.25), (0.3, 1.4), (0.12, 1.3), (0.0, 1.34)], S(lod, 10), 0.6)
    for k, (x, y, r) in enumerate(((0.85, 0.3, 0.2), (-0.8, -0.45, 0.24), (0.3, -0.75, 0.16), (-0.5, 0.7, 0.14))):
        if lod == 2 and k > 1:
            break
        _tb4_blob(rk, rng, (x, y, r * 0.8), r, r * 0.8, lod)
    return m.out()


def p_tb4_boulder_moss(spec, lod):
    """Rocher moussu : gros bloc arrondi coiffé de mousse, un petit bloc à son pied.
    Cote : 2,1 x 1,9 x 1,3 m."""
    m = M()
    rk, ms = m.p("Rock_Grey"), m.p("Rock_Mossy")
    rng = random.Random(spec["seed"])
    _tb4_blob(rk, rng, (0, 0, 0.6), 0.95, 0.62, lod)
    _tb4_blob(ms, rng, (0.03, -0.03, 1.02), 0.62, 0.28, lod, 0.6, 0.1)
    _tb4_blob(rk, rng, (0.85, 0.5, 0.2), 0.3, 0.22, lod)
    return m.out()


def p_tb4_mushroom_giant(spec, lod):
    """Champignon géant : pied courbe pâle, large chapeau, pastilles lumineuses sous le bord.
    Cote : 1,8 x 1,8 x 2,0 m."""
    m = M()
    st, cp, gl = m.p("Plaster"), m.p("Rock_Red"), m.p("Crystal_Glow")
    sd = S(lod, 12)
    API["tube"](st, [Vector((0.1, 0, 0)), Vector((0.1, 0, 0.12)), Vector((0.02, 0, 0.6)), Vector((-0.04, 0, 1.2)), Vector((0, 0, 1.5))],
                [0.26, 0.22, 0.16, 0.13, 0.12], S(lod, 8), 0.6)
    _tb_lathe(cp, [(0.1, 1.46), (0.9, 1.36), (0.86, 1.56), (0.55, 1.84), (0.0, 1.98)], sd, 0.6)
    if lod < 2:
        for k in range(6 if lod == 0 else 4):
            a = 2 * math.pi * k / (6 if lod == 0 else 4) + 0.3
            _tb3_ball(gl, (math.cos(a) * 0.74, math.sin(a) * 0.74, 1.36), 0.05, lod, 6)
    return m.out()


def p_tb4_mushroom_cluster(spec, lod):
    """Touffe de champignons lumineux : cinq à sept petits champignons à chapeau de cristal
    sur une motte. Dimension normalisée par le registre."""
    m = M()
    er, st, gl = m.p("Earth"), m.p("Plaster"), m.p("Crystal_Blue")
    rng = random.Random(spec["seed"])
    _tb_lathe(er, [(0.0, 0.0), (0.5, 0.0), (0.36, 0.06), (0.0, 0.09)], S(lod, 10), 0.6)
    for k in range({0: 7, 1: 5, 2: 3}[lod]):
        a, d = rng.uniform(0, 6.28), rng.uniform(0.0, 0.34)
        x, y, h, r = math.cos(a) * d, math.sin(a) * d, rng.uniform(0.18, 0.5), rng.uniform(0.07, 0.14)
        API["tube"](st, [Vector((x, y, 0.04)), Vector((x + rng.uniform(-0.03, 0.03), y, h))], [0.03, 0.022], 5)
        _tb_lathe(gl, [(0.02, h - 0.01), (r, h - 0.03), (r * 0.8, h + r * 0.45), (0.0, h + r * 0.7)], S(lod, 8), 1.0, (x, y))
    return m.out()


def p_tb4_roots_hanging(spec, lod):
    """Racines pendantes : faisceau de racines qui percent la voûte et descendent en
    s'effilant. Suspendu. Cote : 1,5 x 1,3 x 2,3 m."""
    m = M()
    bk, er = m.p("Bark_Dark"), m.p("Earth")
    rng = random.Random(spec["seed"])
    H = 2.3
    _tb_lathe(er, [(0.0, H - 0.1), (0.6, H), (0.0, H)], S(lod, 9), 0.6)
    for k in range({0: 8, 1: 6, 2: 3}[lod]):
        a, d = rng.uniform(0, 6.28), rng.uniform(0.05, 0.42)
        x, y = math.cos(a) * d, math.sin(a) * d
        L = rng.uniform(0.9, 2.1) if k else 2.28
        n = 4 if lod == 0 else 2
        pts = [Vector((x + rng.uniform(-0.16, 0.16) * (j / n), y + rng.uniform(-0.16, 0.16) * (j / n), H - 0.02 - L * j / n)) for j in range(n + 1)]
        API["tube"](bk, pts, [0.06 * (1 - 0.85 * j / n) for j in range(n + 1)], 5, 0.6)
    return m.out()


def p_tb4_cave_pool(spec, lod):
    """Vasque de grotte : flaque d'eau claire dans un bourrelet de calcite, galets au bord.
    Marchable. Cote : 3,2 x 3,2 x 0,3 m."""
    m = M()
    rk, wa = m.p("Rock_Grey"), m.p("Water_Still")
    rng = random.Random(spec["seed"])
    sd = S(lod, 14)
    _tb_lathe(rk, [(1.6, 0.0), (1.5, 0.11), (1.28, 0.13), (1.18, 0.03)], sd, 0.6)
    _tb_lathe(wa, [(1.2, 0.07), (0.0, 0.07)], sd)
    for k in range({0: 5, 1: 3, 2: 2}[lod]):
        a = rng.uniform(0, 6.28)
        r = rng.uniform(0.08, 0.15)
        _tb4_blob(rk, rng, (math.cos(a) * 1.4, math.sin(a) * 1.4, 0.1 + r * 0.7), r, r * 0.8, lod)
    return m.out()


def p_tb4_cocoon_hanging(spec, lod):
    """Cocon suspendu : proie emmaillotée de soie, pendue à la voûte par un câble de fils.
    Suspendu. Cote : 0,7 x 0,7 x 2,2 m."""
    m = M()
    sk, rp = m.p("Cloth_White"), m.p("Rope")
    rng = random.Random(spec["seed"])
    H = 2.2
    API["tube"](sk, [Vector((0, 0, H)), Vector((0.02, 0, 1.7)), Vector((0, 0, 1.36))], [0.05, 0.022, 0.05], 5)
    _tb4_blob(sk, rng, (0, 0, 0.7), 0.34, 0.7, lod, 1.0, 0.1)
    if lod < 2:
        for z in ((0.3, 0.6, 0.9, 1.15) if lod == 0 else (0.5, 0.95)):
            r = 0.34 * math.sin(math.pi * z / 1.4) + 0.012
            _tb_lathe(rp, [(r, z - 0.02), (r + 0.012, z), (r, z + 0.02)], S(lod, 8))
    return m.out()


def p_tb4_nest_giant(spec, lod):
    """Nid géant : couronne de branches et de paille, trois œufs au creux.
    Cote : 2,3 x 2,3 x 0,7 m."""
    m = M()
    sw, bk, eg = m.p("Straw"), m.p("Bark_Dark"), m.p("Bone")
    rng = random.Random(spec["seed"])
    _tb_lathe(sw, [(0.0, 0.0), (0.9, 0.0), (1.1, 0.24), (1.0, 0.5), (0.78, 0.5), (0.6, 0.22), (0.0, 0.16)], S(lod, 12), 1.2)
    for k in range({0: 12, 1: 7, 2: 0}[lod]):
        a = rng.uniform(0, 6.28)
        b = a + rng.uniform(0.5, 1.1)
        z = rng.uniform(0.2, 0.52)
        API["tube"](bk, [Vector((math.cos(a) * 1.08, math.sin(a) * 1.08, z)), Vector((math.cos(b) * 1.14, math.sin(b) * 1.14, z + rng.uniform(-0.1, 0.16)))],
                    [0.03, 0.018], 4)
    for k, (x, y) in enumerate(((0.0, 0.16), (-0.2, -0.12), (0.2, -0.1))):
        if lod == 2 and k:
            break
        _tb4_blob(eg, rng, (x, y, 0.33), 0.14, 0.18, lod, 1.0, 0.03)
    return m.out()


# ------------------------------------------------------ C5 : décor mural et suspendu

def p_tb5_wall_lever(spec, lod):
    """Levier mural (décor) : platine de fer à fente, bras relevé, poignée de bois. Mural.
    Cote : 0,26 x 0,3 x 0,62 m."""
    m = M()
    fe, wd = m.p("Iron"), m.p("Wood_Dark")
    box(fe, (-0.13, -0.03, 0.0), (0.13, 0.0, 0.5))
    box(fe, (-0.035, 0.0, 0.1), (0.035, 0.02, 0.4))
    API["tube"](fe, [Vector((0, 0.0, 0.25)), Vector((0, 0.14, 0.45)), Vector((0, 0.22, 0.56))], [0.02, 0.018, 0.018], S(lod, 6))
    _tb3_ball(wd, (0, 0.235, 0.58), 0.04, lod, 6)
    if lod == 0:
        for x in (-0.1, 0.1):
            for z in (0.04, 0.46):
                box(fe, (x - 0.012, 0.0, z - 0.012), (x + 0.012, 0.01, z + 0.012))
    return m.out()


def p_tb5_pulley_hanging(spec, lod):
    """Poulie suspendue : crochet de voûte, chape de fer, réa de bois, corde qui retombe des
    deux côtés, crochet de levage. Suspendue. Cote : 0,5 x 0,35 x 2,0 m."""
    m = M()
    fe, wd, rp = m.p("Iron"), m.p("Wood_Dark"), m.p("Rope")
    H = 2.0
    API["tube"](fe, [Vector((0, 0, H)), Vector((0, 0, H - 0.18))], [0.02, 0.02], 5)
    for x in (-0.06, 0.06):
        box(fe, (x - 0.01, -0.04, H - 0.52), (x + 0.01, 0.04, H - 0.16))
    cyl(wd, (-0.045, 0, H - 0.38), (0.045, 0, H - 0.38), 0.15, 0.15, S(lod, 12))
    API["tube"](rp, [Vector((0, 0.15, 0.22)), Vector((0, 0.15, H - 0.38))], [0.014, 0.014], 4)
    API["tube"](rp, [Vector((0, -0.15, H - 0.38)), Vector((0, -0.17, 0.9))], [0.014, 0.014], 4)
    API["tube"](fe, [Vector((0, 0.15, 0.24)), Vector((0, 0.15, 0.1)), Vector((0, 0.09, 0.01)), Vector((0, 0.03, 0.08))], [0.016, 0.016, 0.014, 0.008], 5)
    return m.out()


def p_tb5_wall_ring(spec, lod):
    """Anneau mural : platine rivée et gros anneau de fer pendant. Mural.
    Cote : 0,24 x 0,1 x 0,34 m."""
    m = M()
    fe = m.p("Iron")
    box(fe, (-0.09, -0.02, 0.16), (0.09, 0.0, 0.34))
    API["tube"](fe, [Vector((0, 0.0, 0.25)), Vector((0, 0.05, 0.25))], [0.02, 0.02], 5)
    _tb_ring(fe, (0, 0.05, 0.125), 0.11, 0.014, S(lod, 10), "y")
    return m.out()


def p_tb5_wall_shackles(spec, lod):
    """Fers muraux : platine, deux chaînes pendantes terminées par des bracelets. Mural.
    Cote : 0,9 x 0,12 x 1,1 m."""
    m = M()
    fe = m.p("Iron")
    box(fe, (-0.45, -0.02, 0.9), (0.45, 0.0, 1.1))
    for s in (-1, 1):
        API["tube"](fe, [Vector((s * 0.3, 0.0, 1.0)), Vector((s * 0.3, 0.04, 1.0))], [0.022, 0.022], 5)
        _tb2_chain(fe, (s * 0.3, 0.04, 0.98), (s * 0.34, 0.05, 0.2), lod)
        _tb_ring(fe, (s * 0.34, 0.05, 0.1), 0.085, 0.016, S(lod, 8), "y")
    return m.out()


def p_tb5_wall_torch_bracket(spec, lod):
    """Torchère murale : platine, bras coudé, bague, torche de bois à tête d'étoupe. Murale.
    Cote : 0,2 x 0,4 x 0,85 m."""
    m = M()
    fe, wd, hd = m.p("Iron"), m.p("Wood_Dark"), m.p("Wood_Charred")
    box(fe, (-0.07, -0.02, 0.1), (0.07, 0.0, 0.42))
    API["tube"](fe, [Vector((0, 0.0, 0.2)), Vector((0, 0.16, 0.2)), Vector((0, 0.24, 0.3))], [0.016, 0.016, 0.016], 5)
    _tb_lathe(fe, [(0.04, 0.28), (0.052, 0.3), (0.052, 0.36), (0.04, 0.36)], S(lod, 8), 1.0, (0.0, 0.24))
    API["tube"](wd, [Vector((0, 0.2, 0.0)), Vector((0, 0.3, 0.66))], [0.022, 0.032], S(lod, 6))
    _tb4_blob(hd, random.Random(spec["seed"]), (0, 0.315, 0.75), 0.06, 0.1, lod, 1.0, 0.1)
    return m.out()


def p_tb5_wall_banner(spec, lod):
    """Bannière murale : hampe horizontale sur deux consoles, drap à pointe et losange
    neutre. Murale. Cote : 1,1 x 0,12 x 2,3 m."""
    m = M()
    fe, wd, cl, mo = m.p("Iron"), m.p("Wood_Dark"), m.p("Cloth_Red"), m.p("Cloth_Yellow")
    for x in (-0.48, 0.48):
        box(fe, (x - 0.02, -0.03, 2.16), (x + 0.02, 0.09, 2.2))
    cyl(wd, (-0.55, 0.06, 2.24), (0.55, 0.06, 2.24), 0.025, 0.025, S(lod, 6))
    _tb3_slab(cl, [(-0.45, 0.35), (0.0, 0.0), (0.45, 0.35), (0.45, 2.22), (-0.45, 2.22)], 0.05, 0.065)
    _tb3_slab(mo, [(0.0, 1.0), (0.2, 1.3), (0.0, 1.6), (-0.2, 1.3)], 0.065, 0.072)
    if lod < 2:
        box(mo, (-0.45, 0.064, 2.0), (0.45, 0.07, 2.06))
    return m.out()


def p_tb5_wall_tapestry(spec, lod):
    """Tapisserie murale : tringle de bois, grand tissu à losanges, frange au bas. Murale.
    Cote : 2,5 x 0,1 x 1,9 m."""
    m = M()
    wd, cp, fr = m.p("Wood_Dark"), m.p("Carpet_Diamond"), m.p("Cloth_Ochre")
    cyl(wd, (-1.25, 0.04, 1.86), (1.25, 0.04, 1.86), 0.03, 0.03, S(lod, 6))
    box(cp, (-1.15, 0.03, 0.12), (1.15, 0.05, 1.86), 0.5)
    box(fr, (-1.15, 0.03, 0.0), (1.15, 0.045, 0.12), 2.0)
    if lod == 0:
        for x in (-1.0, -0.5, 0.0, 0.5, 1.0):
            box(wd, (x - 0.03, 0.0, 1.84), (x + 0.03, 0.08, 1.9))
    return m.out()


def p_tb5_wall_shield_arms(spec, lod):
    """Panoplie murale : bouclier rond à ombon de fer devant deux épées croisées. Murale.
    Cote : 1,3 x 0,16 x 1,3 m."""
    m = M()
    fe, wd, br = m.p("Iron"), m.p("Wood_Painted"), m.p("Brass")
    c = Vector((0, 0.06, 0.545))
    for s in (-1, 1):
        d = Vector((s * 0.6, 0, 0.6)).normalized()
        API["tube"](fe, [Vector((0, 0.02, 0.545)) - d * 0.55, Vector((0, 0.02, 0.545)) + d * 0.9], [0.03, 0.012], 4)
        g = Vector((-d.z, 0, d.x))
        gc = Vector((0, 0.02, 0.545)) - d * 0.55
        API["tube"](br, [gc - g * 0.12, gc + g * 0.12], [0.016, 0.016], 4)
        API["tube"](wd, [gc - d * 0.2, gc], [0.02, 0.02], 5)
    cyl(wd, (0, 0.04, 0.545), (0, 0.09, 0.545), 0.42, 0.42, S(lod, 14))
    _tb_ring(fe, (0, 0.085, 0.545), 0.42, 0.016, S(lod, 14), "y")
    _tb3_ball(fe, (c.x, 0.1, c.z), 0.09, lod, 8)
    return m.out()


def p_tb5_hanging_chain(spec, lod):
    """Chaîne pendante : platine de voûte, chaîne de 2,4 m et crochet de boucher. Suspendue.
    Cote : 0,2 x 0,2 x 2,6 m."""
    m = M()
    fe = m.p("Iron")
    H = 2.6
    box(fe, (-0.08, -0.08, H - 0.02), (0.08, 0.08, H))
    _tb2_chain(fe, (0, 0, H - 0.02), (0, 0, 0.24), lod)
    API["tube"](fe, [Vector((0, 0, 0.25)), Vector((0, 0, 0.1)), Vector((0.07, 0, 0.01)), Vector((0.12, 0, 0.1))], [0.018, 0.018, 0.016, 0.006], 5)
    return m.out()


def p_tb5_hanging_cage(spec, lod):
    """Cage suspendue : chaîne, cage ronde à barreaux, fond plein et toit conique. Suspendue.
    Cote : 0,9 x 0,9 x 2,8 m."""
    m = M()
    fe = m.p("Iron")
    H = 2.8
    box(fe, (-0.08, -0.08, H - 0.02), (0.08, 0.08, H))
    _tb2_chain(fe, (0, 0, H - 0.02), (0, 0, 1.62), lod)
    _tb_lathe(fe, [(0.0, 0.0), (0.44, 0.0), (0.44, 0.05), (0.0, 0.05)], S(lod, 10))
    _tb_lathe(fe, [(0.44, 1.25), (0.44, 1.3), (0.0, 1.62)], S(lod, 10))
    for z in ((0.45, 0.85) if lod == 0 else (0.65,)):
        _tb_lathe(fe, [(0.43, z - 0.015), (0.45, z), (0.43, z + 0.015)], S(lod, 10))
    nb = {0: 12, 1: 8, 2: 6}[lod]
    for k in range(nb):
        a = 2 * math.pi * k / nb
        API["tube"](fe, [Vector((math.cos(a) * 0.43, math.sin(a) * 0.43, 0.05)), Vector((math.cos(a) * 0.43, math.sin(a) * 0.43, 1.25))], [0.012, 0.012], 3)
    return m.out()


# ------------------------------------------------------ C6 : artisanat et alchimie

def p_tb6_alchemy_table(spec, lod):
    """Table d'alchimie : plateau épais, fioles de couleur, réchaud à trépied, livre ouvert.
    Cote : 1,8 x 0,8 x 1,3 m."""
    m = M()
    wd, fe, ck, pp = m.p("Wood_Dark"), m.p("Iron"), m.p("Wood_Fresh"), m.p("Paper")
    box(wd, (-0.9, -0.4, 0.8), (0.9, 0.4, 0.88))
    for x in (-0.8, 0.8):
        for y in (-0.32, 0.32):
            box(wd, (x - 0.05, y - 0.05, 0.0), (x + 0.05, y + 0.05, 0.8))
    box(wd, (-0.8, -0.03, 0.2), (0.8, 0.03, 0.28))
    sd = S(lod, 8)
    for k, (x, y, r, h, tex) in enumerate(((-0.62, 0.12, 0.09, 0.34, "Glass_Green"), (-0.38, -0.14, 0.07, 0.26, "Glass_Amber"),
                                           (0.7, 0.16, 0.08, 0.3, "Glass_Rose"), (0.52, -0.18, 0.06, 0.22, "Glass_Green"))):
        if lod == 2 and k > 1:
            break
        _tb4_flask(m.p(tex), ck, x, y, 0.88, r, h, sd)
    for k in range(3):
        a = 2 * math.pi * k / 3
        API["tube"](fe, [Vector((0.16 + math.cos(a) * 0.12, math.sin(a) * 0.12, 0.88)), Vector((0.16 + math.cos(a) * 0.07, math.sin(a) * 0.07, 1.06))], [0.008, 0.008], 3)
    _tb_lathe(fe, [(0.07, 1.05), (0.085, 1.06), (0.07, 1.07)], sd, 1.0, (0.16, 0.0))
    _tb4_flask(m.p("Glass_Clear"), ck, 0.16, 0.0, 1.07, 0.085, 0.24, sd)
    if lod < 2:
        box(pp, (-0.2, -0.3, 0.88), (0.0, -0.04, 0.91))
        box(pp, (-0.4, -0.3, 0.88), (-0.2, -0.04, 0.905))
    return m.out()


def p_tb6_mortar_pestle(spec, lod):
    """Grand mortier de pierre sur pied et son pilon de bois. Cote : 0,6 x 0,6 x 0,95 m."""
    m = M()
    st, wd = m.p("Stone_Carved"), m.p("Wood_Dark")
    _tb_lathe(st, [(0.0, 0.0), (0.24, 0.0), (0.2, 0.08), (0.12, 0.2), (0.14, 0.32), (0.28, 0.5), (0.3, 0.66), (0.25, 0.66), (0.2, 0.46), (0.0, 0.4)], S(lod, 12), 0.6)
    API["tube"](wd, [Vector((0.05, 0.02, 0.44)), Vector((0.16, 0.06, 0.78)), Vector((0.2, 0.08, 0.93))], [0.05, 0.028, 0.035], S(lod, 6))
    return m.out()


def p_tb6_potion_shelf(spec, lod):
    """Étagère à fioles : meuble haut à quatre tablettes garnies de fioles, bocaux et livres.
    Cote : 1,2 x 0,36 x 1,9 m."""
    m = M()
    wd, ck, bk = m.p("Wood_Dark"), m.p("Wood_Fresh"), m.p("Book_Covers")
    rng = random.Random(spec["seed"])
    for x in (-0.6, 0.56):
        box(wd, (x, -0.18, 0.0), (x + 0.04, 0.18, 1.9))
    box(wd, (-0.6, -0.18, 0.0), (0.6, -0.16, 1.9))
    box(wd, (-0.6, -0.18, 1.86), (0.6, 0.18, 1.9))
    glass = ("Glass_Green", "Glass_Amber", "Glass_Rose", "Glass_Clear")
    for i, z in enumerate((0.1, 0.55, 1.0, 1.42)):
        box(wd, (-0.56, -0.16, z - 0.03), (0.56, 0.18, z))
        if lod == 2:
            continue
        x = -0.48
        while x < 0.46:
            if rng.random() < 0.3:
                wb = rng.uniform(0.14, 0.24)
                box(bk, (x, -0.1, z), (x + wb, 0.1, z + rng.uniform(0.2, 0.28)))
                x += wb + 0.03
            else:
                r = rng.uniform(0.045, 0.075)
                _tb4_flask(m.p(rng.choice(glass)), ck, x + r, rng.uniform(-0.04, 0.06), z, r, rng.uniform(0.16, 0.3), 6 if lod == 0 else 5)
                x += 2 * r + rng.uniform(0.03, 0.09)
            if lod == 1:
                x += 0.12
    return m.out()


def p_tb6_herb_rack(spec, lod):
    """Séchoir à herbes : deux montants sur patins, deux traverses, bottes d'herbes pendues
    la tête en bas. Cote : 1,7 x 0,5 x 1,9 m."""
    m = M()
    wd, lf, rp = m.p("Wood_Fresh"), m.p("Leaves_Ivy", True), m.p("Rope")
    rng = random.Random(spec["seed"])
    for x in (-0.8, 0.8):
        box(wd, (x - 0.04, -0.04, 0.0), (x + 0.04, 0.04, 1.9))
        box(wd, (x - 0.05, -0.25, 0.0), (x + 0.05, 0.25, 0.07))
    for z in (1.8, 1.25):
        cyl(wd, (-0.85, 0, z), (0.85, 0, z), 0.025, 0.025, S(lod, 6))
        n = {0: 6, 1: 4, 2: 2}[lod]
        for k in range(n):
            x = -0.62 + 1.24 * k / max(1, n - 1) + rng.uniform(-0.05, 0.05)
            L = rng.uniform(0.28, 0.42)
            API["tube"](rp, [Vector((x, 0, z)), Vector((x, 0, z - 0.08))], [0.008, 0.008], 3)
            API["tube"](lf, [Vector((x, 0, z - 0.06)), Vector((x + rng.uniform(-0.02, 0.02), 0, z - 0.06 - L * 0.6)), Vector((x, 0, z - 0.06 - L))],
                        [0.02, 0.075, 0.03], 5, 1.5)
    return m.out()


def p_tb6_athanor(spec, lod):
    """Athanor : fourneau d'alchimiste en brique, porte de fer, regard rougeoyant, dôme et
    tuyau coudé. Cote : 1,0 x 1,1 x 2,1 m."""
    m = M()
    bk, fe, gl = m.p("Brick_Red"), m.p("Iron"), m.p("Glass_Amber")
    sd = S(lod, 12)
    _tb_lathe(bk, [(0.0, 0.0), (0.5, 0.0), (0.5, 0.12), (0.44, 0.16), (0.44, 1.15), (0.48, 1.2), (0.4, 1.34), (0.2, 1.5), (0.0, 1.52)], sd, 0.6)
    box(fe, (-0.16, 0.42, 0.3), (0.16, 0.47, 0.62))
    box(gl, (-0.1, 0.43, 0.82), (0.1, 0.455, 0.9))
    box(fe, (-0.13, 0.42, 0.78), (0.13, 0.445, 0.94))
    API["tube"](fe, [Vector((0, 0, 1.48)), Vector((0, 0, 1.85)), Vector((0, -0.2, 2.05)), Vector((0, -0.5, 2.06))], [0.09, 0.08, 0.08, 0.08], S(lod, 8), 0.5, True)
    if lod < 2:
        for z in (0.5, 0.9):
            _tb_lathe(fe, [(0.445, z - 0.02), (0.455, z), (0.445, z + 0.02)], sd)
    return m.out()


def p_tb6_specimen_tank(spec, lod):
    """Cuve à spécimen : cylindre de verre vert sur socle de fer, couvercle riveté, forme
    pâle en suspension. Cote : 0,95 x 0,95 x 1,75 m."""
    m = M()
    fe, gl, sp = m.p("Iron"), m.p("Glass_Green"), m.p("Bone")
    rng = random.Random(spec["seed"])
    sd = S(lod, 12)
    _tb_lathe(fe, [(0.0, 0.0), (0.47, 0.0), (0.47, 0.1), (0.42, 0.22), (0.0, 0.22)], sd)
    _tb4_blob(sp, rng, (0.0, 0.0, 0.85), 0.2, 0.42, lod, 1.0, 0.25)
    if lod < 2:
        API["tube"](sp, [Vector((0.1, 0, 0.6)), Vector((0.2, 0.05, 0.42)), Vector((0.14, 0.1, 0.3))], [0.05, 0.03, 0.012], 4)
    _tb_lathe(gl, [(0.38, 0.22), (0.38, 1.5)], sd)
    _tb_lathe(fe, [(0.42, 1.5), (0.44, 1.56), (0.3, 1.66), (0.08, 1.7), (0.0, 1.75)], sd)
    return m.out()


def p_tb6_grindstone(spec, lod):
    """Meule à aiguiser : roue de grès sur chevalet de bois, manivelle, auge à eau dessous.
    Cote : 1,2 x 0,7 x 1,1 m."""
    m = M()
    wd, st, fe, wa = m.p("Wood_Dark"), m.p("Rock_Grey"), m.p("Iron"), m.p("Water_Still")
    for x in (-0.5, 0.5):
        for y in (-0.16, 0.16):
            box(wd, (x - 0.04, y - 0.04, 0.0), (x + 0.04, y + 0.04, 0.7))
    for y in (-0.16, 0.16):
        box(wd, (-0.56, y - 0.04, 0.62), (0.56, y + 0.04, 0.7))
    cyl(st, (0, -0.07, 0.72), (0, 0.07, 0.72), 0.38, 0.38, S(lod, 14))
    API["tube"](fe, [Vector((0, -0.22, 0.72)), Vector((0, 0.3, 0.72)), Vector((0.16, 0.3, 0.72)), Vector((0.16, 0.42, 0.72))], [0.018] * 4, 4)
    box(wd, (-0.32, -0.14, 0.2), (0.32, 0.14, 0.24))
    for y in (-0.14, 0.11):
        box(wd, (-0.32, y, 0.24), (0.32, y + 0.03, 0.36))
    for x in (-0.32, 0.29):
        box(wd, (x, -0.14, 0.24), (x + 0.03, 0.14, 0.36))
    _quad(wa, (-0.29, -0.11, 0.32), (0.29, -0.11, 0.32), (0.29, 0.11, 0.32), (-0.29, 0.11, 0.32))
    return m.out()


def p_tb6_bellows(spec, lod):
    """Soufflet de forge : deux flasques de bois en goutte, cuir plissé, tuyère de fer, sur
    chevalet. Cote : 0,8 x 1,7 x 1,25 m."""
    m = M()
    wd, le, fe = m.p("Wood_Dark"), m.p("Leather"), m.p("Iron")
    drop = [(0.0, -0.75), (0.3, -0.35), (0.38, 0.1), (0.26, 0.45), (0.0, 0.58), (-0.26, 0.45), (-0.38, 0.1), (-0.3, -0.35)]
    fold = [(x * 0.9, y * 0.94) for x, y in drop]
    _tb_extrude(wd, drop, 0.9, 0.94)
    _tb_extrude(le, fold, 0.94, 1.14, 2.0)
    _tb_extrude(wd, drop, 1.14, 1.18)
    API["tube"](fe, [Vector((0, -0.72, 1.04)), Vector((0, -1.05, 1.0))], [0.05, 0.025], S(lod, 6), 0.5, True)
    API["tube"](wd, [Vector((0, 0.5, 1.16)), Vector((0, 0.66, 1.22))], [0.025, 0.025], 5)
    for y in (-0.4, 0.3):
        for x in (-0.3, 0.3):
            box(wd, (x - 0.035, y - 0.035, 0.0), (x + 0.035, y + 0.035, 0.9))
        box(wd, (-0.34, y - 0.035, 0.3), (0.34, y + 0.035, 0.36))
    return m.out()


def p_tb6_crucible_stand(spec, lod):
    """Creuset sur trépied : coupe de pierre réfractaire au contenu rougeoyant, braises au
    sol. Cote : 0,8 x 0,8 x 1,0 m."""
    m = M()
    fe, st, gl, co = m.p("Iron"), m.p("Rock_Grey"), m.p("Glass_Amber"), m.p("Wood_Charred")
    rng = random.Random(spec["seed"])
    sd = S(lod, 10)
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.5
        API["tube"](fe, [Vector((math.cos(a) * 0.38, math.sin(a) * 0.38, 0.0)), Vector((math.cos(a) * 0.2, math.sin(a) * 0.2, 0.62))], [0.02, 0.02], 4)
    _tb_lathe(fe, [(0.2, 0.6), (0.23, 0.62), (0.2, 0.64)], sd)
    _tb_lathe(st, [(0.0, 0.56), (0.12, 0.56), (0.24, 0.78), (0.27, 1.0), (0.22, 1.0), (0.17, 0.8), (0.0, 0.74)], sd, 0.6)
    _tb_lathe(gl, [(0.2, 0.92), (0.0, 0.92)], sd)
    for k in range({0: 5, 1: 3, 2: 2}[lod]):
        a = rng.uniform(0, 6.28)
        _tb4_blob(co, rng, (math.cos(a) * 0.12, math.sin(a) * 0.12, 0.06), 0.08, 0.06, lod)
    return m.out()


def p_tb6_reagent_crate(spec, lod):
    """Caisse de réactifs : caisse ouverte garnie de paille, cols de fioles et sachets de
    toile. Cote : 0,8 x 0,6 x 0,62 m."""
    m = M()
    wd, sw, ck, cv = m.p("Wood_Plank"), m.p("Straw"), m.p("Wood_Fresh"), m.p("Canvas")
    rng = random.Random(spec["seed"])
    box(wd, (-0.4, -0.3, 0.0), (0.4, 0.3, 0.04))
    for y in (-0.3, 0.27):
        box(wd, (-0.4, y, 0.04), (0.4, y + 0.03, 0.45))
    for x in (-0.4, 0.37):
        box(wd, (x, -0.27, 0.04), (x + 0.03, 0.27, 0.45))
    box(sw, (-0.37, -0.27, 0.04), (0.37, 0.27, 0.36), 2.0)
    for k, (x, y, tex) in enumerate(((-0.2, 0.1, "Glass_Green"), (0.05, -0.08, "Glass_Amber"), (0.24, 0.12, "Glass_Rose"))):
        if lod == 2 and k:
            break
        _tb4_flask(m.p(tex), ck, x, y, 0.3, 0.07, 0.3, 6)
    if lod < 2:
        _tb4_blob(cv, rng, (-0.22, -0.14, 0.42), 0.09, 0.08, lod)
        _tb4_blob(cv, rng, (0.22, -0.15, 0.41), 0.08, 0.07, lod)
    return m.out()


# ------------------------------------------------------------------- C7 : guerre

def _tb7_spear(wd, fe, a, b, lod, tip=0.22):
    """Lance de a (talon) à b (pointe) : hampe de bois, fer effilé sur les `tip` derniers mètres."""
    a, b = Vector(a), Vector(b)
    d = (b - a).normalized()
    API["tube"](wd, [a, b - d * tip], [0.018, 0.016], 4)
    API["tube"](fe, [b - d * tip, b - d * (tip * 0.55), b], [0.016, 0.03, 0.004], 4)


def p_tb7_weapon_rack_floor(spec, lod):
    """Râtelier d'armes : deux montants sur patins, deux lisses, lances, hallebarde et épées
    appuyées. Cote : 1,9 x 0,7 x 2,3 m."""
    m = M()
    wd, fe, ha = m.p("Wood_Dark"), m.p("Iron"), m.p("Wood_Fresh")
    for x in (-0.9, 0.9):
        box(wd, (x - 0.04, -0.05, 0.0), (x + 0.04, 0.05, 1.5))
        box(wd, (x - 0.05, -0.32, 0.0), (x + 0.05, 0.32, 0.08))
    for z in (0.35, 1.35):
        box(wd, (-0.94, -0.03, z), (0.94, 0.03, z + 0.07))
    xs = (-0.7, -0.35, 0.0, 0.35, 0.7) if lod < 2 else (-0.5, 0.0, 0.5)
    for k, x in enumerate(xs):
        if k % 2 == 0:
            _tb7_spear(ha, fe, (x, 0.2, 0.0), (x, 0.06, 2.2 + 0.05 * k), lod)
        else:
            API["tube"](fe, [Vector((x, 0.18, 0.3)), Vector((x, 0.07, 1.3))], [0.03, 0.01], 4)
            API["tube"](fe, [Vector((x - 0.1, 0.17, 0.32)), Vector((x + 0.1, 0.17, 0.32))], [0.014, 0.014], 4)
            API["tube"](wd, [Vector((x, 0.2, 0.08)), Vector((x, 0.18, 0.31))], [0.02, 0.02], 4)
    return m.out()


def p_tb7_shield_stack(spec, lod):
    """Pile de boucliers : trois boucliers ronds appuyés l'un sur l'autre contre un chevalet,
    un quatrième à plat. Cote : 1,3 x 1,0 x 0,95 m."""
    m = M()
    wd, fe, pt = m.p("Wood_Dark"), m.p("Iron"), m.p("Wood_Painted")
    sd = S(lod, 12)
    box(wd, (-0.5, -0.4, 0.0), (0.5, -0.34, 0.9))
    for k, y in enumerate((-0.28, -0.14, 0.0)):
        if lod == 2 and k == 1:
            continue
        c = Vector((-0.1 + 0.1 * k, y, 0.475))
        n = Vector((0, 1, 0.34)).normalized()
        cyl(pt if k % 2 == 0 else wd, c - n * 0.02, c + n * 0.02, 0.44, 0.44, sd)
        _tb3_ball(fe, c + n * 0.03, 0.08, lod, 6)
    cyl(pt, (0.25, 0.42, 0.0), (0.25, 0.42, 0.045), 0.4, 0.4, sd)
    _tb3_ball(fe, (0.25, 0.42, 0.05), 0.08, lod, 6)
    return m.out()


def p_tb7_arrow_barrel(spec, lod):
    """Baril de flèches : tonnelet cerclé d'où dépassent une quinzaine de flèches empennées.
    Cote : 0,6 x 0,6 x 1,25 m."""
    m = M()
    wd, fe, sh, ft = m.p("Wood_Plank"), m.p("Iron"), m.p("Wood_Fresh"), m.p("Cloth_White")
    rng = random.Random(spec["seed"])
    sd = S(lod, 10)
    _tb_lathe(wd, [(0.0, 0.0), (0.22, 0.0), (0.27, 0.3), (0.24, 0.6), (0.21, 0.6), (0.22, 0.34), (0.0, 0.3)], sd)
    for z in (0.12, 0.48):
        _tb_lathe(fe, [(0.25, z - 0.02), (0.262, z), (0.25, z + 0.02)], sd)
    for k in range({0: 14, 1: 8, 2: 4}[lod]):
        a, d = rng.uniform(0, 6.28), rng.uniform(0.0, 0.16)
        x, y = math.cos(a) * d, math.sin(a) * d
        top = Vector((x * 1.9, y * 1.9, rng.uniform(1.05, 1.24)))
        API["tube"](sh, [Vector((x, y, 0.32)), top], [0.006, 0.006], 3)
        if lod == 0:
            box(ft, (top.x - 0.004, top.y - 0.03, top.z - 0.14), (top.x + 0.004, top.y + 0.03, top.z - 0.01))
    return m.out()


def p_tb7_archery_target(spec, lod):
    """Cible de tir : paillasson rond aux cercles peints sur trépied de bois, deux flèches
    plantées. Cote : 1,3 x 1,0 x 1,75 m."""
    m = M()
    wd, sw, rd, wh, fe = m.p("Wood_Fresh"), m.p("Straw"), m.p("Cloth_Red"), m.p("Cloth_White"), m.p("Iron")
    sd = S(lod, 14)
    n = Vector((0, 1, 0.2)).normalized()
    c = Vector((0, 0.05, 1.1))
    for sx in (-0.55, 0.55):
        API["tube"](wd, [Vector((sx, 0.22, 0.0)), c - n * 0.12 + Vector((sx * 0.3, 0, 0.3))], [0.03, 0.03], 4)
    API["tube"](wd, [Vector((0, -0.75, 0.0)), c - n * 0.12 + Vector((0, 0, 0.3))], [0.03, 0.03], 4)
    cyl(sw, c - n * 0.1, c + n * 0.1, 0.62, 0.62, sd, True, 2.0)
    for k, (r, part) in enumerate(((0.5, wh), (0.34, rd), (0.18, wh), (0.07, rd))):
        if lod == 2 and k % 2:
            continue
        cyl(part, c + n * (0.1 + 0.004 * k), c + n * (0.104 + 0.004 * k), r, r, sd)
    if lod < 2:
        for dx, dz in ((0.1, 0.12), (-0.22, -0.2)):
            p = c + Vector((dx, 0, dz)) + n * 0.1
            API["tube"](wd, [p, p + n * 0.5], [0.006, 0.006], 3)
    return m.out()


def p_tb7_war_table(spec, lod):
    """Table de guerre : lourde table à tréteaux, carte déroulée, pions, dague plantée et
    chandelle. Cote : 2,4 x 1,4 x 1,15 m."""
    m = M()
    wd, mp, rd, bl, fe = m.p("Wood_Dark"), m.p("Parchment_Map"), m.p("Wood_Red"), m.p("Wood_Painted"), m.p("Iron")
    rng = random.Random(spec["seed"])
    box(wd, (-1.2, -0.7, 0.8), (1.2, 0.7, 0.9))
    for x in (-0.9, 0.9):
        box(wd, (x - 0.07, -0.55, 0.0), (x + 0.07, 0.55, 0.1))
        box(wd, (x - 0.06, -0.08, 0.1), (x + 0.06, 0.08, 0.8))
    box(wd, (-0.9, -0.04, 0.35), (0.9, 0.04, 0.45))
    _quad(mp, (-0.9, -0.5, 0.905), (0.9, -0.5, 0.905), (0.9, 0.5, 0.905), (-0.9, 0.5, 0.905), ((0, 0), (1, 0), (1, 1), (0, 1)))
    for k in range({0: 9, 1: 5, 2: 0}[lod]):
        x, y = rng.uniform(-0.8, 0.8), rng.uniform(-0.42, 0.42)
        _tb_lathe(rd if k % 2 else bl, [(0.035, 0.905), (0.02, 0.96), (0.03, 0.99), (0.0, 1.0)], 6, 1.0, (x, y))
    if lod < 2:
        API["tube"](fe, [Vector((0.55, 0.3, 0.9)), Vector((0.6, 0.33, 1.08))], [0.004, 0.02], 4)
        API["tube"](wd, [Vector((0.6, 0.33, 1.08)), Vector((0.625, 0.345, 1.15))], [0.015, 0.015], 4)
        candle(m, Vector((-1.0, 0.5, 0.9)), 0.2, 0.025, lod)
    return m.out()


def p_tb7_war_standard(spec, lod):
    """Étendard de guerre : haute hampe sur socle de pierre, traverse, long drap rayé à
    pointe et fer de lance. Cote : 1,3 x 0,6 x 4,4 m."""
    m = M()
    st, wd, cl, fe = m.p("Stone_Wall"), m.p("Wood_Dark"), m.p("Cloth_Striped"), m.p("Iron")
    box(st, (-0.3, -0.3, 0.0), (0.3, 0.3, 0.3), 0.6)
    cyl(wd, (0, 0, 0.3), (0, 0, 4.1), 0.04, 0.035, S(lod, 6))
    cyl(wd, (-0.62, 0.0, 3.8), (0.62, 0.0, 3.8), 0.025, 0.025, S(lod, 5))
    _tb3_slab(cl, [(-0.55, 1.75), (0.0, 1.3), (0.55, 1.75), (0.55, 3.78), (-0.55, 3.78)], 0.045, 0.06, 1.0)
    API["tube"](fe, [Vector((0, 0, 4.1)), Vector((0, 0, 4.22)), Vector((0, 0, 4.4))], [0.035, 0.05, 0.004], 4)
    return m.out()


def p_tb7_spear_bundle(spec, lod):
    """Faisceau de lances : sept lances dressées en gerbe, liées d'une corde, dans un pied à
    trois branches. Cote : 0,9 x 0,9 x 2,5 m."""
    m = M()
    wd, ha, fe, rp = m.p("Wood_Dark"), m.p("Wood_Fresh"), m.p("Iron"), m.p("Rope")
    for k in range(3):
        a = 2 * math.pi * k / 3
        API["tube"](wd, [Vector((math.cos(a) * 0.42, math.sin(a) * 0.42, 0.0)), Vector((math.cos(a) * 0.12, math.sin(a) * 0.12, 0.5))], [0.03, 0.03], 4)
    nb = {0: 7, 1: 5, 2: 3}[lod]
    for k in range(nb):
        a = 2 * math.pi * k / nb + 0.2
        _tb7_spear(ha, fe, (math.cos(a) * 0.3, math.sin(a) * 0.3, 0.0), (math.cos(a + 2.6) * 0.3, math.sin(a + 2.6) * 0.3, 2.3 + 0.03 * k), lod)
    _tb_lathe(rp, [(0.07, 1.1), (0.085, 1.14), (0.07, 1.18)], S(lod, 8))
    return m.out()


# ---------------------------------------------------------------- C8 : aquatique

def p_tb8_sewer_grate(spec, lod):
    """Grille d'égout : cadre de pierre au ras du sol, barreaux de fer, eau noire au fond.
    Marchable. Cote : 1,4 x 1,4 x 0,1 m."""
    m = M()
    st, fe, wa = m.p("Stone_Wall"), m.p("Iron"), m.p("Water_Still")
    for y0, y1 in ((-0.7, -0.5), (0.5, 0.7)):
        box(st, (-0.7, y0, 0.0), (0.7, y1, 0.08), 0.6)
    for x0, x1 in ((-0.7, -0.5), (0.5, 0.7)):
        box(st, (x0, -0.5, 0.0), (x1, 0.5, 0.08), 0.6)
    _quad(wa, (-0.5, -0.5, 0.012), (0.5, -0.5, 0.012), (0.5, 0.5, 0.012), (-0.5, 0.5, 0.012))
    nb = {0: 7, 1: 5, 2: 3}[lod]
    for k in range(nb):
        x = -0.42 + 0.84 * k / (nb - 1)
        box(fe, (x - 0.02, -0.52, 0.05), (x + 0.02, 0.52, 0.09))
    for y in (-0.25, 0.25):
        box(fe, (-0.52, y - 0.02, 0.045), (0.52, y + 0.02, 0.085))
    return m.out()


def p_tb8_drain_pipe(spec, lod):
    """Bouche d'évacuation : bloc de pierre mural, gueule de tuyau, filet d'eau qui tombe
    dans une flaque. Murale. Cote : 1,0 x 1,25 x 1,3 m."""
    m = M()
    st, fe, wa, dk = m.p("Stone_Wall"), m.p("Iron"), m.p("Water_Still"), m.p("Wood_Charred")
    sd = S(lod, 10)
    box(st, (-0.5, -0.3, 0.5), (0.5, 0.0, 1.3), 0.6)
    cyl(fe, (0, -0.02, 0.9), (0, 0.22, 0.9), 0.26, 0.26, sd)
    cyl(dk, (0, 0.22, 0.9), (0, 0.224, 0.9), 0.2, 0.2, sd)
    API["tube"](wa, [Vector((0, 0.2, 0.74)), Vector((0, 0.32, 0.5)), Vector((0, 0.36, 0.03))], [0.07, 0.05, 0.04], S(lod, 6))
    _tb_lathe(wa, [(0.55, 0.0), (0.55, 0.02), (0.0, 0.025)], sd, 1.0, (0.0, 0.4))
    return m.out()


def p_tb8_cistern(spec, lod):
    """Citerne : grande cuve ronde de pierre pleine d'eau, à demi couverte d'un plancher.
    Cote : 2,8 x 2,8 x 1,1 m."""
    m = M()
    st, wa, wd = m.p("Stone_Wall"), m.p("Water_Still"), m.p("Wood_Plank")
    sd = S(lod, 16)
    _tb_lathe(st, [(1.4, 0.0), (1.4, 0.95), (1.34, 1.02), (1.12, 1.02), (1.12, 0.2)], sd, 0.6)
    _tb_lathe(wa, [(1.12, 0.78), (0.0, 0.78)], sd)
    nb = {0: 5, 1: 3, 2: 2}[lod]
    for k in range(nb):
        y = -1.2 + 1.1 * k / nb
        half = math.sqrt(max(0.05, 1.38 ** 2 - (y + 0.11) ** 2))
        box(wd, (-half, y, 1.02), (half, y + 1.1 / nb - 0.015, 1.07))
    return m.out()


def p_tb8_sluice_gate(spec, lod):
    """Vanne : deux montants, traverse et volant de manœuvre, vantail de planches à demi
    levé sur un seuil de pierre. Cote : 2,2 x 0,5 x 2,9 m."""
    m = M()
    st, wd, fe = m.p("Stone_Wall"), m.p("Wood_Dark"), m.p("Iron")
    box(st, (-1.1, -0.25, 0.0), (1.1, 0.25, 0.2), 0.6)
    for x in (-0.95, 0.95):
        box(wd, (x - 0.1, -0.1, 0.2), (x + 0.1, 0.1, 2.6))
    box(wd, (-1.1, -0.12, 2.4), (1.1, 0.12, 2.6))
    nb = {0: 6, 1: 4, 2: 2}[lod]
    for k in range(nb):
        x0 = -0.85 + 1.7 * k / nb
        box(wd, (x0, -0.04, 0.6), (x0 + 1.7 / nb - 0.012, 0.04, 1.9))
    for z in (0.8, 1.7):
        box(fe, (-0.85, 0.04, z), (0.85, 0.055, z + 0.07))
    API["tube"](fe, [Vector((0, 0, 1.9)), Vector((0, 0, 2.75))], [0.03, 0.03], 5)
    _tb_ring(fe, (0, 0, 2.75), 0.15, 0.016, S(lod, 10), "y")
    if lod < 2:
        API["tube"](fe, [Vector((-0.15, 0, 2.75)), Vector((0.15, 0, 2.75))], [0.012, 0.012], 3)
    return m.out()


def p_tb8_rowboat_wreck(spec, lod):
    """Barque échouée : coque à clins éventrée sur un flanc, bancs, une rame cassée.
    Cote : 1,5 x 3,6 x 0,7 m."""
    m = M()
    wd, dk = m.p("Wood_Plank"), m.p("Wood_Dark")
    ns = {0: 8, 1: 5, 2: 3}[lod]
    nr = {0: 6, 1: 4, 2: 2}[lod]
    L, D = 3.4, 0.55

    def station(i):
        t = i / ns
        w = 0.66 * math.sin(math.pi * (0.06 + 0.88 * t)) ** 0.7
        y = -L / 2 + L * t
        return [Vector((w * math.sin(-math.pi / 2 + math.pi * j / nr), y, D * (1 - math.cos(-math.pi / 2 + math.pi * j / nr)) + 0.02 * abs(t - 0.5)))
                for j in range(nr + 1)]
    rows = [station(i) for i in range(ns + 1)]
    for i in range(ns):
        for j in range(nr):
            if lod == 0 and j == nr - 1 and 2 <= i <= 4:
                continue  # bordé arraché sur le flanc droit
            a, b, c, d = rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]
            _quad(wd, a, b, c, d)   # dehors
            _quad(wd, d, c, b, a)   # dedans
    box(dk, (-0.03, -L / 2, 0.0), (0.03, L / 2, 0.06))
    for y in ((-0.7, 0.5) if lod < 2 else (0.0,)):
        box(dk, (-0.5, y - 0.1, 0.36), (0.5, y + 0.1, 0.4))
    if lod < 2:
        API["tube"](dk, [Vector((0.72, -1.1, 0.03)), Vector((0.66, 0.3, 0.03))], [0.025, 0.025], 4)
        box(dk, (0.6, 0.3, 0.0), (0.74, 0.75, 0.03))
    return m.out()


def p_tb8_mooring_post(spec, lod):
    """Pieu d'amarrage : gros pieu de bois coiffé de fer, tours de cordage et anneau.
    Cote : 0,5 x 0,5 x 1,4 m."""
    m = M()
    wd, rp, fe = m.p("Wood_Dark"), m.p("Rope"), m.p("Iron")
    sd = S(lod, 8)
    _tb_lathe(wd, [(0.0, 0.0), (0.17, 0.0), (0.15, 1.3), (0.0, 1.3)], sd, 0.6)
    _tb_lathe(fe, [(0.155, 1.24), (0.165, 1.3), (0.1, 1.4), (0.0, 1.4)], sd)
    for k in range({0: 4, 1: 3, 2: 1}[lod]):
        z = 0.62 + 0.07 * k
        _tb_lathe(rp, [(0.158, z - 0.03), (0.2, z), (0.158, z + 0.03)], sd, 2.0)
    if lod < 2:
        _tb_ring(fe, (0, 0.2, 1.0), 0.08, 0.014, 8, "x")
    return m.out()


def p_tb8_anchor(spec, lod):
    """Ancre : grande ancre de fer plantée debout, jas de bois, organeau et bout de chaîne.
    Cote : 1,3 x 1,0 x 2,0 m."""
    m = M()
    fe, wd = m.p("Iron"), m.p("Wood_Dark")
    API["tube"](fe, [Vector((0, 0, 0.1)), Vector((0, 0, 1.75))], [0.06, 0.045], S(lod, 6))
    n = 5 if lod == 0 else 3
    for s in (-1, 1):
        pts = [Vector((s * 0.6 * math.sin(math.pi / 2 * j / n), 0, 0.1 + 0.5 * (1 - math.cos(math.pi / 2 * j / n)))) for j in range(n + 1)]
        API["tube"](fe, pts, [0.06 - 0.02 * j / n for j in range(n + 1)], 5)
        tipc = pts[-1]
        _tb3_slab(fe, [(tipc.x - 0.12, tipc.z - 0.1), (tipc.x + 0.12, tipc.z - 0.1), (tipc.x, tipc.z + 0.22)], -0.02, 0.02, 1.0)
    cyl(wd, (0, -0.5, 1.55), (0, 0.5, 1.55), 0.05, 0.05, S(lod, 6))
    _tb_ring(fe, (0, 0, 1.87), 0.12, 0.02, S(lod, 10), "y")
    if lod < 2:
        _tb2_chain(fe, (0.1, 0, 1.8), (0.5, 0.2, 0.03), lod, 0.2)
    return m.out()


def _tb8_branch(part, rng, base, d, length, r, depth, lod):
    """Branche de corail : tube effilé qui se divise en deux, `depth` fois."""
    tip = Vector(base) + Vector(d) * length
    API["tube"](part, [Vector(base), tip], [r, r * 0.7], 4 if lod else 5, 0.6)
    if depth <= 0:
        return
    for s in (-1, 1):
        nd = (Vector(d) + Vector((rng.uniform(0.3, 0.7) * s, rng.uniform(-0.5, 0.5), rng.uniform(0.1, 0.5)))).normalized()
        _tb8_branch(part, rng, tip, nd, length * 0.72, r * 0.7, depth - 1, lod)


def p_tb8_coral_cluster(spec, lod):
    """Massif de corail : branches rouges ramifiées sur un rocher. Dimension normalisée par
    le registre (variantes par graine)."""
    m = M()
    rk, co = m.p("Rock_Grey"), m.p("Rock_Red")
    rng = random.Random(spec["seed"])
    _tb4_blob(rk, rng, (0, 0, 0.2), 0.5, 0.2, lod)
    for k in range({0: 4, 1: 3, 2: 2}[lod]):
        a = 2 * math.pi * k / 4 + rng.uniform(-0.3, 0.3)
        _tb8_branch(co, rng, (math.cos(a) * 0.2, math.sin(a) * 0.2, 0.22), (math.cos(a) * 0.35, math.sin(a) * 0.35, 0.9),
                    rng.uniform(0.4, 0.55), 0.06, {0: 3, 1: 2, 2: 1}[lod], lod)
    return m.out()


def p_tb8_shell_giant(spec, lod):
    """Coquillage géant : grand bénitier entrouvert, deux valves côtelées en éventail et une
    perle au creux. Cote : 1,7 x 1,0 x 0,75 m."""
    m = M()
    ce, pe = m.p("Ceramic"), m.p("Bone")
    n = {0: 10, 1: 6, 2: 4}[lod]
    hinge = Vector((0.0, -0.45, 0.235))

    def valve(open_rad, sign):
        rot = Matrix.Rotation(open_rad, 3, "X")
        ring, edge = [], []
        for i in range(n + 1):
            a = math.radians(-72 + 144 * i / n)
            rib = -0.035 if i % 2 else 0.0
            ring.append(hinge + rot @ Vector((0.5 * math.sin(a), 0.5 * math.cos(a), sign * (0.2 + rib))))
            edge.append(hinge + rot @ Vector((0.92 * math.sin(a), 0.92 * math.cos(a), sign * (0.04 + rib))))
        for i in range(n):
            for quad in ((hinge, ring[i], ring[i + 1]), (ring[i], edge[i], edge[i + 1], ring[i + 1])):
                for pts in (quad, tuple(reversed(quad))):   # les deux faces
                    k = len(ce.v)
                    ce.v += [Vector(q) for q in pts]
                    ce.f.append(tuple(range(k, k + len(pts))))
                    ce.uv.append([(q.x, q.y) for q in pts])
                    ce.cn.append(None)

    valve(0.0, -1)                    # valve du dessous, posée
    valve(math.radians(38), 1)        # valve du dessus, entrouverte
    for i in range(1):
        _tb3_ball(pe, (0.0, -0.05, 0.3), 0.1, lod, 8)
    return m.out()

def p_tb8_plank_bridge(spec, lod):
    """Passerelle de planches : deux longerons, platelage et lisse basse d'un côté.
    Marchable. Cote : 1,4 x 3,2 x 0,75 m."""
    m = M()
    wd, pl = m.p("Wood_Dark"), m.p("Wood_Plank")
    for x in (-0.5, 0.5):
        box(wd, (x - 0.06, -1.6, 0.0), (x + 0.06, 1.6, 0.18))
    nb = {0: 12, 1: 6, 2: 1}[lod]
    for k in range(nb):
        y0 = -1.6 + 3.2 * k / nb
        box(pl, (-0.7, y0, 0.18), (0.7, y0 + 3.2 / nb - (0.012 if nb > 1 else 0.0), 0.23))
    for y in (-1.5, 0.0, 1.5):
        box(wd, (0.62, y - 0.04, 0.23), (0.7, y + 0.04, 0.75))
    box(wd, (0.63, -1.55, 0.66), (0.69, 1.55, 0.72))
    return m.out()


# ------------------------------------------------------- C9 : remplissage de sol

def p_tb9_debris_planks(spec, lod):
    """Planches brisées : sept planches cassées jetées en tas. Sans collision.
    Dimension normalisée par le registre (variantes par graine)."""
    m = M()
    pl = m.p("Wood_Plank")
    rng = random.Random(spec["seed"])
    for k in range({0: 7, 1: 5, 2: 3}[lod]):
        L, w = rng.uniform(0.5, 1.3), rng.uniform(0.1, 0.18)
        xf = (Matrix.Translation((rng.uniform(-0.4, 0.4), rng.uniform(-0.4, 0.4), 0.1 + 0.02 * k))
              @ Matrix.Rotation(rng.uniform(0, math.pi), 4, "Z") @ Matrix.Rotation(rng.uniform(-0.12, 0.12), 4, "Y"))
        box(pl, (-L / 2, -w / 2, -0.012), (L / 2, w / 2, 0.012), 1.0, xf)
    box(pl, (-0.5, -0.07, 0.0), (0.4, 0.07, 0.024))
    return m.out()


def p_tb9_broken_pottery(spec, lod):
    """Poterie brisée : fond de jarre aux bords déchiquetés et tessons épars. Sans collision.
    Cote : 0,9 x 0,8 x 0,35 m."""
    m = M()
    ce = m.p("Ceramic")
    rng = random.Random(spec["seed"])
    _tb_lathe(ce, [(0.0, 0.0), (0.14, 0.0), (0.24, 0.16), (0.25, 0.3), (0.22, 0.3), (0.2, 0.16), (0.0, 0.03)], S(lod, 10))
    for k in range({0: 7, 1: 4, 2: 2}[lod]):
        a, d = rng.uniform(0, 6.28), rng.uniform(0.3, 0.42)
        xf = (Matrix.Translation((math.cos(a) * d, math.sin(a) * d, 0.025)) @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z")
              @ Matrix.Rotation(rng.uniform(-0.4, 0.4), 4, "X"))
        s = rng.uniform(0.05, 0.11)
        box(ce, (-s, -s * 0.6, -0.008), (s, s * 0.6, 0.008), 1.0, xf)
    return m.out()


def p_tb9_rubble_small(spec, lod):
    """Gravats : une dizaine de pierres et d'éclats de maçonnerie. Sans collision.
    Dimension normalisée par le registre (variantes par graine)."""
    m = M()
    rk, st = m.p("Rock_Grey"), m.p("Stone_Wall")
    rng = random.Random(spec["seed"])
    for k in range({0: 9, 1: 6, 2: 3}[lod]):
        a, d = rng.uniform(0, 6.28), rng.uniform(0.0, 0.6)
        r = rng.uniform(0.07, 0.2)
        _tb4_blob(rk, rng, (math.cos(a) * d, math.sin(a) * d, r * 0.6), r, r * 0.6, lod)
    for k in range({0: 3, 1: 2, 2: 1}[lod]):
        xf = Matrix.Translation((rng.uniform(-0.5, 0.5), rng.uniform(-0.5, 0.5), 0.06)) @ Matrix.Rotation(rng.uniform(0, 3.1), 4, "Z")
        box(st, (-0.16, -0.09, -0.06), (0.16, 0.09, 0.06), 0.6, xf)
    return m.out()


def p_tb9_rags_pile(spec, lod):
    """Tas de chiffons : hardes et toiles entassées. Sans collision. Cote : 1,1 x 1,0 x 0,35 m."""
    m = M()
    rng = random.Random(spec["seed"])
    for k, (x, y, r, tex) in enumerate(((0.0, 0.0, 0.42, "Canvas"), (0.26, 0.14, 0.3, "Cloth_Ochre"), (-0.24, -0.12, 0.28, "Cloth_Striped"),
                                        (0.05, -0.26, 0.22, "Cloth_Red"))):
        if lod == 2 and k > 1:
            break
        _tb4_blob(m.p(tex), rng, (x, y, 0.1 + 0.025 * k), r, 0.1 + 0.025 * k, lod, 1.5, 0.16)
    return m.out()


def p_tb9_broken_crate(spec, lod):
    """Caisse éventrée : fond, deux flancs debout, planches arrachées au sol.
    Cote : 1,3 x 1,1 x 0,6 m."""
    m = M()
    pl = m.p("Wood_Plank")
    rng = random.Random(spec["seed"])
    box(pl, (-0.4, -0.35, 0.0), (0.4, 0.35, 0.04))
    box(pl, (-0.4, -0.35, 0.04), (-0.37, 0.35, 0.6))
    box(pl, (-0.37, -0.35, 0.04), (0.4, -0.32, 0.5))
    for k in range({0: 5, 1: 3, 2: 1}[lod]):
        xf = (Matrix.Translation((rng.uniform(0.2, 0.75), rng.uniform(-0.1, 0.6), 0.02 + 0.025 * k))
              @ Matrix.Rotation(rng.uniform(0, 3.1), 4, "Z"))
        box(pl, (-0.35, -0.06, -0.012), (0.35, 0.06, 0.012), 1.0, xf)
    return m.out()


def p_tb9_broken_barrel(spec, lod):
    """Tonneau éventré : fût couché ouvert, cercles de fer, fond tombé et douves éparses.
    Cote : 1,4 x 1,2 x 0,75 m."""
    m = M()
    wd, fe = m.p("Wood_Plank"), m.p("Iron")
    rng = random.Random(spec["seed"])
    sd = S(lod, 10)
    pts = [Vector((-0.45, 0, 0.36)), Vector((-0.15, 0, 0.36)), Vector((0.15, 0, 0.36)), Vector((0.45, 0, 0.36))]
    API["tube"](wd, pts, [0.3, 0.36, 0.36, 0.3], sd, 1.0)
    API["tube"](wd, list(reversed(pts)), [0.29, 0.35, 0.35, 0.29], sd, 1.0)   # intérieur visible
    for x in (-0.3, 0.3):
        _tb_ring(fe, (x, 0, 0.36), 0.345, 0.014, sd, "x")
    cyl(wd, (0.75, 0.4, 0.0), (0.75, 0.4, 0.03), 0.28, 0.28, sd)
    for k in range({0: 4, 1: 2, 2: 0}[lod]):
        xf = (Matrix.Translation((rng.uniform(-0.3, 0.5), rng.uniform(0.45, 0.75), 0.015 + 0.02 * k))
              @ Matrix.Rotation(rng.uniform(0, 3.1), 4, "Z"))
        box(wd, (-0.35, -0.045, -0.01), (0.35, 0.045, 0.01), 1.0, xf)
    return m.out()


def p_tb9_fallen_beam(spec, lod):
    """Poutre tombée : grosse poutre calcinée, un bout au sol, l'autre posé sur un tas de
    gravats. Cote : 3,6 x 1,2 x 1,0 m."""
    m = M()
    ch, rk = m.p("Wood_Charred"), m.p("Rock_Grey")
    rng = random.Random(spec["seed"])
    for k, (x, y, r) in enumerate(((1.3, 0.0, 0.42), (1.0, 0.35, 0.26), (1.5, -0.3, 0.24))):
        if lod == 2 and k:
            break
        _tb4_blob(rk, rng, (x, y, r * 0.75), r, r * 0.75, lod)
    ang = math.atan2(0.72, 3.3)
    xf = Matrix.Translation((0.0, 0.0, 0.5)) @ Matrix.Rotation(-ang, 4, "Y")
    box(ch, (-1.75, -0.14, -0.14), (1.75, 0.14, 0.14), 0.6, xf)
    return m.out()


def p_tb9_chain_pile(spec, lod):
    """Tas de chaînes : chaîne lovée en spirale, un bout qui traîne. Sans collision.
    Cote : 0,9 x 0,8 x 0,2 m."""
    m = M()
    fe = m.p("Iron")
    n = {0: 30, 1: 16, 2: 8}[lod]
    pts = []
    for k in range(n + 1):
        t = k / n
        a = t * 3.2 * 2 * math.pi
        pts.append(Vector((math.cos(a) * (0.3 - 0.2 * t), math.sin(a) * (0.3 - 0.2 * t), 0.03 + 0.13 * t)))
    API["tube"](fe, pts, [0.026] * len(pts), 4)
    API["tube"](fe, [Vector((0.3, 0.0, 0.03)), Vector((0.42, -0.2, 0.026)), Vector((0.52, -0.4, 0.026))], [0.026, 0.026, 0.02], 4)
    return m.out()



# ------------------------------------------------------------------ animaux (playtest 15/12/2026)
# Playtest ORH-15 : sangliers, loups et lapins s'affichaient en humanoïdes (maillage « orcs »).
# Silhouettes low-poly posées sur leurs pattes, tête vers +Y (convention du chariot : le
# client tourne l'objet mobile selon le cap du serveur). Origine au sol, entre les pattes.
# Rendus comme objets mobiles (models/props/entities, build_entity_props.py) : pas de
# squelette, donc pas d'animation de marche pour l'instant.
def _quadruped(m, rng, fur, L, H, girth, head, leg_r, snout, ears, tail, extra=None, lod=0):
    """Corps tubulaire le long de Y (longueur L, garrot H), quatre pattes, tête et museau.
    \param girth rayon du corps ; head rayon de la tête ; leg_r rayon des pattes ;
    \param snout (longueur, rayon bout) ; ears (hauteur, rayon, écart) ; tail (longueur, rayon)."""
    sides = S(lod, 10)
    belly = H - girth * 2.0          # dessus du dos au garrot H
    body = [Vector((0, -L * 0.5, belly + girth * 0.9)), Vector((0, -L * 0.25, belly + girth)),
            Vector((0, L * 0.15, belly + girth * 1.05)), Vector((0, L * 0.42, belly + girth * 1.1))]
    API["tube"](fur, body, [girth * 0.55, girth * 0.95, girth, girth * 0.8], sides, 0.5)
    # pattes (légèrement évasées)
    for sx in (-1, 1):
        for sy, k in ((-1, 0.32), (1, 0.30)):
            x, y = sx * girth * 0.55, sy * L * k
            cyl(fur, (x, y, belly + girth * 0.5), (x * 1.05, y, 0.0), leg_r, leg_r * 0.7, S(lod, 6), True, 0.5)
    # cou et tête
    neck = Vector((0, L * 0.5, belly + girth * 1.15))
    hc = Vector((0, L * 0.5 + head * 0.9, belly + girth * 1.15 + head * 0.15))
    API["tube"](fur, [neck, hc], [girth * 0.7, head], sides, 0.5)
    tip = hc + Vector((0, snout[0], -head * 0.25))
    API["tube"](fur, [hc, tip], [head * 0.95, snout[1]], sides, 0.5)
    # oreilles
    for sx in (-1, 1):
        base = hc + Vector((sx * ears[2], -head * 0.2, head * 0.75))
        cyl(fur, tuple(base), tuple(base + Vector((sx * ears[1] * 0.4, -ears[1] * 0.5, ears[0]))), ears[1], 0.01, 4, True, 0.5)
    # queue
    tb = Vector((0, -L * 0.5, belly + girth * 1.1))
    cyl(fur, tuple(tb), tuple(tb + Vector((0, -tail[0], -tail[0] * 0.4))), tail[1], tail[1] * 0.4, 4, True, 0.5)
    # yeux (petites sphères sombres approximées par cônes doubles)
    eye = m.p("Iron")
    for sx in (-1, 1):
        e = hc + Vector((sx * head * 0.62, head * 0.45, head * 0.25))
        cyl(eye, tuple(e - Vector((0, 0.01, 0))), tuple(e + Vector((0, 0.03, 0))), head * 0.14, head * 0.05, 5, True)
    return hc, tip


def _face_minus_y(m):
    """Playtest ANI-01 (16/12/2026) : les animaux marchaient à reculons (tête vers +Y comme
    le timon du chariot, alors que leur cap de marche pointe vers -Y). Retourne le modèle de
    180° autour de Z : (x, y) → (-x, -y), rotation qui conserve l'ordre des faces."""
    for part in m.parts.values():
        part.v = [Vector((-v.x, -v.y, v.z)) for v in part.v]
        part.cn = [None if c is None else [Vector((-n.x, -n.y, n.z)) for n in c] for c in part.cn]
    return m


def p_animal_boar(spec, lod):
    """Sanglier des collines (≈ 1,3 m, 0,8 m au garrot) : corps massif, défenses d'os."""
    m = M()
    rng = random.Random(spec["seed"])
    fur = m.p("Fur_Boar")
    hc, tip = _quadruped(m, rng, fur, L=1.15, H=0.85, girth=0.3, head=0.2, leg_r=0.07,
                         snout=(0.32, 0.07), ears=(0.12, 0.05, 0.12), tail=(0.18, 0.02), lod=lod)
    bone = m.p("Bone")
    for sx in (-1, 1):
        b = tip + Vector((sx * 0.06, -0.08, 0.0))
        cyl(bone, tuple(b), tuple(b + Vector((sx * 0.05, 0.03, 0.12))), 0.022, 0.004, 5, True)
    # crinière dorsale
    for k in range({0: 7, 1: 4, 2: 2}[lod]):
        y = -0.35 + 0.12 * k
        cyl(fur, (0, y, 0.8), (0, y + 0.03, 0.93), 0.05, 0.01, 4, True, 0.5)
    return _face_minus_y(m).out()


def p_animal_wolf(spec, lod):
    """Loup gris (≈ 1,4 m, 0,8 m au garrot) : longues pattes, museau pointu, queue touffue."""
    m = M()
    rng = random.Random(spec["seed"])
    fur = m.p("Fur_Wolf")
    _quadruped(m, rng, fur, L=1.1, H=0.82, girth=0.22, head=0.15, leg_r=0.05,
               snout=(0.24, 0.04), ears=(0.13, 0.05, 0.08), tail=(0.45, 0.07), lod=lod)
    return _face_minus_y(m).out()


def p_animal_rabbit(spec, lod):
    """Lapin des prés (≈ 0,4 m) : corps rond, longues oreilles dressées."""
    m = M()
    rng = random.Random(spec["seed"])
    fur = m.p("Fur_Rabbit")
    _quadruped(m, rng, fur, L=0.26, H=0.26, girth=0.11, head=0.075, leg_r=0.025,
               snout=(0.05, 0.03), ears=(0.13, 0.025, 0.035), tail=(0.04, 0.035), lod=lod)
    return _face_minus_y(m).out()


def p_animal_chicken(spec, lod):
    """Poule de basse-cour (≈ 0,4 m de haut, 0,4 m de long) : corps rond roux, queue relevée,
    crête et barbillons rouges, bec et pattes jaunes. Playtest ORH-23 (20/12/2026) : poulailler
    sans poules. Tête vers +Y puis retournée (_face_minus_y), comme les quadrupèdes."""
    m = M()
    feather = m.p("Fur")          # plumage roux-brun
    red = m.p("Cloth_Red")        # crête, barbillons
    horn = m.p("Cloth_Ochre")     # bec, pattes
    sides = S(lod, 10)
    # Corps : tube ventru le long de Y, posé sur les pattes (dessous à 0,16 m).
    body = [Vector((0, -0.17, 0.27)), Vector((0, -0.08, 0.25)), Vector((0, 0.05, 0.25)), Vector((0, 0.13, 0.28))]
    API["tube"](feather, body, [0.06, 0.11, 0.11, 0.07], sides, 0.5)
    # Queue relevée : deux plumes en éventail.
    for sx in (-0.03, 0.03):
        cyl(feather, (sx, -0.16, 0.29), (sx * 1.6, -0.24, 0.42), 0.045, 0.012, S(lod, 6), True, 0.5)
    # Cou et tête.
    neck = Vector((0, 0.13, 0.29))
    head = Vector((0, 0.17, 0.39))
    API["tube"](feather, [neck, head], [0.055, 0.045], sides, 0.5)
    cyl(feather, tuple(head), tuple(head + Vector((0, 0.03, 0.03))), 0.045, 0.02, sides, True, 0.5)
    # Bec.
    cyl(horn, tuple(head + Vector((0, 0.035, 0.0))), tuple(head + Vector((0, 0.075, -0.012))), 0.016, 0.002, S(lod, 6), True)
    # Crête et barbillons.
    if lod < 2:
        for k in range(3):
            y = -0.02 + 0.02 * k
            cyl(red, tuple(head + Vector((0, y, 0.035))), tuple(head + Vector((0, y + 0.004, 0.065 - abs(k - 1) * 0.012))), 0.012, 0.004, 4, True)
    cyl(red, tuple(head + Vector((0, 0.03, -0.02))), tuple(head + Vector((0, 0.034, -0.05))), 0.012, 0.006, 4, True)
    # Ailes repliées sur les flancs.
    for sx in (-1, 1):
        cyl(feather, (sx * 0.095, 0.06, 0.27), (sx * 0.1, -0.12, 0.25), 0.05, 0.02, S(lod, 6), True, 0.5)
    # Pattes.
    for sx in (-0.04, 0.04):
        cyl(horn, (sx, 0.0, 0.17), (sx, 0.01, 0.0), 0.012, 0.009, S(lod, 5), True)
        if lod < 2:
            for a in (-0.5, 0.0, 0.5):
                cyl(horn, (sx, 0.01, 0.005), (sx + math.sin(a) * 0.04, 0.01 + math.cos(a) * 0.04, 0.003), 0.006, 0.004, 4, True)
    # Yeux.
    eye = m.p("Iron")
    for sx in (-1, 1):
        e = head + Vector((sx * 0.04, 0.02, 0.01))
        cyl(eye, tuple(e - Vector((0, 0.005, 0))), tuple(e + Vector((0, 0.01, 0))), 0.008, 0.003, 5, True)
    return _face_minus_y(m).out()


def register(api):
    API.update(api)
    out = {}
    for k, v in dict(globals()).items():
        if k.startswith("p_") and callable(v):
            out[k[2:]] = v
    return out
