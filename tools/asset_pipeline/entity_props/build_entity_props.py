#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Objets mobiles du monde (chariot d'escorte, reliquaire d'opération) — 10/12/2026.

Le client ne sait donner une pose qui change à chaque image qu'aux maillages « animés »
(un squelette, même réduit à un os) : c'est le chemin du bateau des lignes maritimes
(src/client/app/Engine.cpp, RecordBoats). Les décors, eux, sont cuits à leur place une
fois pour toutes. Ce script fabrique donc, à partir d'un décor EXISTANT du catalogue
(game/data/meshes/props/<Nom>.gltf + .bin), un fichier .glb à un seul os, que le client
peut déplacer et tourner : aucune géométrie nouvelle, aucun logiciel tiers (pas de
Blender), sortie identique d'une exécution à l'autre.

Pour chaque entrée de ENTITY_PROPS, il écrit dans game/data/models/props/entities/<id>/ :
  - <id>.glb            : la géométrie du décor, liée à l'os unique « root » (poids 1) ;
  - <id>.materials.json : pour chaque matériau du .glb, ses textures (chemins relatifs à
                          game/data), reprises telles quelles du décor d'origine.

Usage :
  python tools/asset_pipeline/entity_props/build_entity_props.py            # écrit les fichiers
  python tools/asset_pipeline/entity_props/build_entity_props.py --check    # vérifie (CI), n'écrit rien

Ajouter un objet mobile : une ligne dans ENTITY_PROPS, relancer le script, puis déclarer
"model": { "prop": "<id>" } dans l'archétype (game/data/creatures/archetypes.json).
Documentation : docs/world/BOITE_A_OUTILS.md (§ objets mobiles).
"""
import json
import os
import struct
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
CONTENT = os.path.join(ROOT, "game", "data")
SOURCE_DIR = "meshes/props"
OUTPUT_DIR = "models/props/entities"

# id de l'objet mobile -> décor d'origine (sans extension), dans game/data/meshes/props/.
ENTITY_PROPS = {
    "chariot": "Prop_Wagon_Loaded",     # chariot bâché du convoi d'escorte (lot 3 bis, Q8 b)
    "reliquaire": "Relic_Casket_1",     # objet unique d'une opération multifactions (lot 4)
    # Playtest ORH-15 (15/12/2026) : animaux affichés jusque-là en humanoïdes.
    "sanglier": "Animal_Boar",
    "loup": "Animal_Wolf",
    "lapin": "Animal_Rabbit",
    # Playtest ORH-23 (20/12/2026) : poules de la basse-cour des hameaux et villages.
    "poule": "Animal_Chicken",
}


def _pad(data, fill):
    """Complète \\p data à un multiple de 4 octets (alignement exigé par le format .glb)."""
    return data + fill * ((4 - len(data) % 4) % 4)


def build(entity_id, source_name):
    """Rend (octets du .glb, texte du .materials.json) pour un objet mobile."""
    gltf_path = os.path.join(CONTENT, SOURCE_DIR, source_name + ".gltf")
    with open(gltf_path, encoding="utf-8") as f:
        src = json.load(f)
    if len(src.get("buffers", [])) != 1 or "uri" not in src["buffers"][0]:
        raise SystemExit("%s : un seul tampon externe attendu" % gltf_path)
    with open(os.path.join(CONTENT, SOURCE_DIR, src["buffers"][0]["uri"]), "rb") as f:
        binary = _pad(f.read(), b"\0")

    accessors = [dict(a) for a in src["accessors"]]
    views = [dict(v) for v in src["bufferViews"]]
    max_vertices = 0
    lo, hi = [1e30] * 3, [-1e30] * 3
    for mesh in src["meshes"]:
        for prim in mesh["primitives"]:
            position = accessors[prim["attributes"]["POSITION"]]
            max_vertices = max(max_vertices, position["count"])
            for axis in range(3):
                lo[axis] = min(lo[axis], position["min"][axis])
                hi[axis] = max(hi[axis], position["max"][axis])
    # Sphère englobante (tri de visibilité côté client) : centrée sur l'axe vertical de
    # l'objet, à mi-hauteur ; rayon = demi-diagonale de la boîte, arrondi au centimètre.
    center_y = round((lo[1] + hi[1]) / 2.0, 2)
    half = [max(abs(lo[0]), abs(hi[0])), (hi[1] - lo[1]) / 2.0, max(abs(lo[2]), abs(hi[2]))]
    radius = round((half[0] ** 2 + half[1] ** 2 + half[2] ** 2) ** 0.5 + 0.005, 2)

    # Tampons ajoutés : os de chaque sommet (toujours l'os 0), poids (1, 0, 0, 0), et la
    # matrice de liaison de l'os (identité : l'os est à l'origine du modèle).
    joints_offset = len(binary)
    binary += _pad(b"\0\0\0\0" * max_vertices, b"\0")
    weights_offset = len(binary)
    binary += struct.pack("<4f", 1.0, 0.0, 0.0, 0.0) * max_vertices
    ibm_offset = len(binary)
    binary += struct.pack("<16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)

    joints_view = len(views)
    views.append({"buffer": 0, "byteOffset": joints_offset, "byteLength": 4 * max_vertices, "target": 34962})
    weights_view = len(views)
    views.append({"buffer": 0, "byteOffset": weights_offset, "byteLength": 16 * max_vertices, "target": 34962})
    ibm_view = len(views)
    views.append({"buffer": 0, "byteOffset": ibm_offset, "byteLength": 64})

    meshes = []
    for mesh in src["meshes"]:
        prims = []
        for prim in mesh["primitives"]:
            count = accessors[prim["attributes"]["POSITION"]]["count"]
            attributes = dict(prim["attributes"])
            attributes["JOINTS_0"] = len(accessors)
            accessors.append({"bufferView": joints_view, "componentType": 5121, "count": count, "type": "VEC4"})
            attributes["WEIGHTS_0"] = len(accessors)
            accessors.append({"bufferView": weights_view, "componentType": 5126, "count": count, "type": "VEC4"})
            out = dict(prim)
            out["attributes"] = attributes
            prims.append(out)
        meshes.append({"name": mesh.get("name", entity_id), "primitives": prims})
    ibm_accessor = len(accessors)
    accessors.append({"bufferView": ibm_view, "componentType": 5126, "count": 1, "type": "MAT4"})

    # Nœuds : un par maillage du décor (porteur de la peau), puis l'os unique.
    nodes = [{"name": m["name"], "mesh": i, "skin": 0} for i, m in enumerate(meshes)]
    joint = len(nodes)
    nodes.append({"name": "root"})

    # Matériaux : le .glb ne garde que les noms ; les textures vont dans le fichier voisin.
    def uri(texture_ref):
        if not texture_ref:
            return ""
        image = src["images"][src["textures"][texture_ref["index"]]["source"]]
        return SOURCE_DIR + "/" + image["uri"]

    materials, material_table = [], []
    for mat in src.get("materials", []):
        name = mat.get("name", "")
        materials.append({"name": name, "doubleSided": bool(mat.get("doubleSided", False))})
        pbr = mat.get("pbrMetallicRoughness", {})
        material_table.append({
            "name": name,
            "base_color": uri(pbr.get("baseColorTexture")),
            "normal": uri(mat.get("normalTexture")),
            "orm": uri(pbr.get("metallicRoughnessTexture")),
        })

    out = {
        "asset": {"version": "2.0", "generator": "LCDLLN build_entity_props.py"},
        "scene": 0,
        "scenes": [{"nodes": list(range(len(nodes)))}],
        "nodes": nodes,
        "meshes": meshes,
        "materials": materials,
        "skins": [{"joints": [joint], "inverseBindMatrices": ibm_accessor, "skeleton": joint}],
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(binary)}],
    }
    text = _pad(json.dumps(out, separators=(",", ":"), ensure_ascii=False).encode("utf-8"), b" ")
    glb = struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(text) + 8 + len(binary))
    glb += struct.pack("<I4s", len(text), b"JSON") + text
    glb += struct.pack("<I4s", len(binary), b"BIN\0") + binary

    sidecar = json.dumps({
        "_comment": "GÉNÉRÉ par tools/asset_pipeline/entity_props/build_entity_props.py à partir du décor "
                    + SOURCE_DIR + "/" + source_name + ".gltf — ne pas modifier à la main. Textures de chaque "
                    "matériau du .glb voisin, chemins relatifs à game/data ; bounds = sphère englobante (m) "
                    "au-dessus de l'origine de l'objet (lu par le client : "
                    "src/client/world/EntityPropCatalog.h).",
        "schema_version": 1,
        "source": SOURCE_DIR + "/" + source_name + ".gltf",
        "bounds": {"center_y": center_y, "radius": radius},
        "materials": material_table,
    }, indent=2, ensure_ascii=False)
    return glb, sidecar


def main():
    check = "--check" in sys.argv[1:]
    stale = []
    for entity_id in sorted(ENTITY_PROPS):
        glb, sidecar = build(entity_id, ENTITY_PROPS[entity_id])
        folder = os.path.join(CONTENT, OUTPUT_DIR, entity_id)
        targets = ((os.path.join(folder, entity_id + ".glb"), glb),
                   (os.path.join(folder, entity_id + ".materials.json"), sidecar.encode("utf-8")))
        for path, data in targets:
            current = open(path, "rb").read() if os.path.exists(path) else None
            if current == data:
                continue
            if check:
                stale.append(os.path.relpath(path, ROOT))
                continue
            os.makedirs(folder, exist_ok=True)
            with open(path, "wb") as f:
                f.write(data)
            print("écrit : %s (%d octets)" % (os.path.relpath(path, ROOT), len(data)))
    if stale:
        print("Objets mobiles périmés (relancer build_entity_props.py) :")
        for path in stale:
            print("  " + path)
        return 1
    print("objets mobiles : %d à jour" % len(ENTITY_PROPS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
