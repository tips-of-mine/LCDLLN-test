#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# tools/lore/sync_decors.py — recopie le registre de l'atelier décors dans le lore (clé `decors`).
#
# Chaîne : tools/asset_pipeline/decor/decor_objects.json (objets inventoriés dans les BD :
#   numéro, nom, tome, placement prévu) + decor_specs.json (assets produits : id, famille,
#   références BD, asset remplacé) + sources de tools/world_gen (le mesh est-il posé par le
#   générateur ?) → ce script → legacy/world-builder-html/lune-noire-data.json et
#   lune-noire-data-v20.json, clé `decors` : une fiche par objet.
#
# Fiche : id « decor_<num> », num, name, tome (0 = demande du propriétaire), family,
# meshes (assets livrés), replaces (assets historiques remplacés, id gardé), references_bd,
# placement (prévu à l'inventaire), generated (au moins un mesh posé par le générateur ;
# sinon catalogue de l'éditeur seulement), source.
#
# Sérialisation du lore inchangée : json.dumps(indent=2, ensure_ascii=False), sans retour à
# la ligne final ; seule la clé `decors` change (vérifié avant écriture).
#
# Lancement : python3 tools/lore/sync_decors.py [--check]
#   --check : n'écrit rien, sort en erreur (code 1) si le lore n'est pas à jour.

import argparse
import glob
import json
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DECOR = os.path.join(REPO, "tools", "asset_pipeline", "decor")
LORES = [os.path.join(REPO, "legacy", "world-builder-html", n) for n in ("lune-noire-data.json", "lune-noire-data-v20.json")]
# Toolbox.cpp est exclu de la recherche directe : son catalogue NOMME des meshes (boîte à
# outils, 06/12/2026) sans les poser. Un mesh est « posé par le générateur » si le source d'un
# lieu le cite, OU (07/12/2026, donjon de la salle des Échos) si un lieu le pose par la boîte à
# outils : par son identifiant de catalogue (Place(w, "identifiant", …)) ou par un outil
# composé ou un kit d'ambiance qui pose toujours les mêmes meshes (TOOL_MESHES), ou par une liste
# d'objets de kit écrite dans le lieu (tb::KitItem nom[] = { … }). docs/world/BOITE_A_OUTILS.md §10.
TOOLBOX = os.path.join(REPO, "tools", "world_gen", "lib", "Toolbox.cpp")
# Outil composé -> meshes qu'il pose (à tenir aligné sur Toolbox.cpp).
TOOL_MESHES = {
    "PlaceLever": ["Lever_Floor_1_Base", "Lever_Floor_1_Arm"],
    "PlaceGate": ["Portcullis_1"],
    "PlaceTrapdoor": ["Trapdoor_Floor_1_Base", "Trapdoor_Floor_1_Leaf"],
    "PlaceLootChest": ["Chest_Locked_1_Base", "Chest_Locked_1_Lid"],
    "PlaceStairFlight": ["Stairs_Exterior_Straight"],
    # Kits d'ambiance (10/12/2026) : meshes de toutes les occupations de cellule.
    "GeoleCellKit": ["Prison_Cot_1", "Straw_Pile_1", "Bucket_Slop_1", "Shackle_Block_1", "Ball_Chain_1",
                     "Skeleton_Lying_1", "Skeleton_Chained_1"],
    "QuestionPostKit": ["Iron_Maiden_1", "Torture_Table_1", "Brazier_Irons_1", "Torture_Rack_1"],
    "CryptKit": ["Sarcophagus_1", "Coffin_Wood_1", "Skull_Pile_1", "Candle_Cluster_1", "Skull_Candle_1", "Bones_Scatter_1"],
    "LaboratoryKit": ["Athanor_1", "Bellows_1", "Specimen_Tank_1", "Crucible_Stand_1", "Mortar_Pestle_1", "Herb_Rack_1",
                      "Alchemy_Table_1", "Lectern_Grimoire_1", "Reagent_Crate_1"],
    "TempleKit": ["Idol_Stone_1", "Magic_Brazier_1", "Ritual_Banner_1", "Offering_Bowl_1", "Incense_Burner_1",
                  "Candle_Cluster_1", "Ritual_Circle_1"],
    "CaveKit": ["Mushroom_Giant_1", "Mushroom_Glow_Cluster_1", "Boulder_Moss_1", "Cave_Column_Broken_1", "Cave_Pool_1",
                "Nest_Giant_1", "Rubble_Small_1", "Stalactite_1", "Stalactite_Cluster_1", "Roots_Hanging_1"],
    "BarracksKit": ["Weapon_Rack_Floor_1", "Shield_Stack_1", "Spear_Bundle_1", "War_Standard_1", "War_Table_1",
                    "Arrow_Barrel_1", "Archery_Target_1", "Bed_Pallet_1"],
}
GEN_SOURCES = [p for p in glob.glob(os.path.join(REPO, "tools", "world_gen", "lib", "*.cpp"))
               if os.path.basename(p) != "Toolbox.cpp"] + \
    [os.path.join(REPO, "src", "shared", "world", "instances", "ForestMask.h"),
     os.path.join(REPO, "game", "data", "buildings", "templates", "maison.json")]


def toolbox_meshes(code):
    """Meshes posés par la boîte à outils dans les sources de lieux `code`.

    Lit le catalogue de Toolbox.cpp (identifiant -> mesh), puis cherche dans `code` les
    identifiants cités dans un appel Place(…) et les outils composés appelés.
    """
    catalog = {}
    if os.path.exists(TOOLBOX):
        with open(TOOLBOX, encoding="utf-8") as f:
            for m in re.finditer(r'\{\s*"([a-z0-9_]+)"\s*,\s*"[a-z]+"\s*,\s*"([A-Za-z0-9_]+)"', f.read()):
                catalog[m.group(1)] = m.group(2)
    posed = set()
    # Un appel Place(w, "id", …) peut choisir entre deux identifiants (condition ? "a" : "b").
    for call in re.finditer(r'\bPlace\(([^;]*);', code):
        for ident in re.findall(r'"([a-z0-9_]+)"', call.group(1)):
            if ident in catalog:
                posed.add(catalog[ident])
    # Liste d'objets de kit écrite dans un lieu : tb::KitItem nom[] = { { "id", … }, … };
    for block in re.finditer(r'KitItem\s+\w+\[\]\s*=\s*\{(.*?)\};', code, re.S):
        for ident in re.findall(r'"([a-z0-9_]+)"', block.group(1)):
            if ident in catalog:
                posed.add(catalog[ident])
    for tool, meshes in TOOL_MESHES.items():
        if re.search(r'\b' + tool + r'\(', code):
            posed.update(meshes)
    return posed


def build():
    with open(os.path.join(DECOR, "decor_objects.json"), encoding="utf-8") as f:
        objets = json.load(f)["objets"]
    with open(os.path.join(DECOR, "decor_specs.json"), encoding="utf-8") as f:
        specs = json.load(f)["assets"]
    code = ""
    for p in GEN_SOURCES:
        if os.path.exists(p):
            with open(p, encoding="utf-8") as f:
                code += f.read()
    # Les meshes posés par la boîte à outils sont ajoutés au texte cherché, entre guillemets.
    code += "".join('"%s"\n' % m for m in sorted(toolbox_meshes(code)))
    fiches = []
    for o in objets:
        assets = [a for a in specs if a["num"] == o["num"]]
        if not assets:
            continue
        meshes = [a["id"] for a in assets]
        # Préfixes posés par concaténation dans le générateur (Sign_Service_<id>, Rock_Water_<n>...).
        generated = any(('"' + m + '"') in code or ('"' + m + ".gltf") in code or ("/" + m + ".gltf") in code
                        or ('"' + m.rsplit("_", 1)[0] + '_"') in code or ("/" + m.rsplit("_", 1)[0] + '_"') in code
                        for m in meshes)
        refs = []
        for a in assets:
            for r in str(a.get("ref", "")).split(" ; "):
                r = r.strip()
                if r and r not in refs:
                    refs.append(r)
        fiches.append({
            "id": "decor_%03d" % o["num"],
            "num": o["num"],
            "name": o["nom"],
            "tome": o["tome"],
            "family": assets[0]["family"],
            "meshes": meshes,
            "replaces": sorted({a["replaces"] for a in assets if a.get("replaces")}),
            "references_bd": refs,
            "placement": o.get("placement_prevu", ""),
            "generated": generated,
            "source": "[BD] T%d" % o["tome"] if o["tome"] else "Hubert, demande du propriétaire (atelier décors)",
        })
    return fiches


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    fiches = build()
    stale = []
    for path in LORES:
        with open(path, encoding="utf-8") as f:
            text = f.read()
        d = json.loads(text)
        if d.get("decors") == fiches:
            continue
        stale.append(os.path.basename(path))
        if a.check:
            continue
        before = {k: v for k, v in d.items() if k != "decors"}
        d["decors"] = fiches
        out = json.dumps(d, indent=2, ensure_ascii=False)
        after = {k: v for k, v in json.loads(out).items() if k != "decors"}
        if before != after:
            raise SystemExit("[sync_decors] modification hors de la clé decors : abandon")
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(out)
    if a.check:
        if stale:
            print("[sync_decors] lore pas à jour :", ", ".join(stale))
            sys.exit(1)
        print("[sync_decors] lore à jour (%d fiches)" % len(fiches))
        return
    print("[sync_decors] %d fiche(s) ; mis à jour : %s" % (len(fiches), ", ".join(stale) or "aucun"))


if __name__ == "__main__":
    main()
