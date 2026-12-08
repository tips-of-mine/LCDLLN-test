#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# tools/lore/sync_quests.py — recopie le TYPE des quêtes du lore vers les quêtes jouables
# (lot 3 de l'atelier du 08/12/2026, docs/world/QUETES.md §9).
#
# Chaîne : lore (legacy/world-builder-html/lune-noire-data.json, `quests[]`) → ce script →
# game/data/quests/quest_definitions.json, clé `kind` → shard (QuestRuntime) → journal du client.
#
# Règles :
#   - Correspondance : la quête jouable `<id>` est liée à la fiche du lore `quest_<id>`. Une
#     quête jouable sans fiche n'est pas touchée (son `kind` éventuel est écrit à la main).
#   - Type déduit de la fiche, dans cet ordre : environnement « donjon » → dungeon ; catégorie
#     « histoire_principale » → main ; catégorie « faction » → faction ; genre « group » ou plus
#     d'un joueur → group ; répétable → periodic ; sinon secondary (valeur par défaut du shard :
#     aucune ligne écrite).
#   - Les FACTIONS de la fiche (`for_factions`) ne sont PAS recopiées : restreindre une quête
#     déjà jouable changerait le jeu pour les personnages en place. Le script liste les quêtes
#     concernées ; la clé `factions` s'écrit à la main, sur décision du propriétaire.
#   - Édition CHIRURGICALE du texte : une ligne `"kind": "…",` placée juste après la ligne
#     `"id"` de la quête ; le reste du fichier est conservé octet pour octet.
#
# Lancement : python3 tools/lore/sync_quests.py [--check]
#   --check : n'écrit rien, sort en erreur (code 1) si le fichier n'est pas à jour.

import argparse
import json
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LORE = os.path.join(REPO, "legacy", "world-builder-html", "lune-noire-data.json")
QUESTS = os.path.join(REPO, "game", "data", "quests", "quest_definitions.json")

# Faction du lore → faction de jeu (game/data/races/factions.json). Même table, inversée, que
# tools/lore/sync_levels.py ; sert seulement au rapport des factions non appliquées.
FACTIONS = {
    "chevaliers_de_la_lumiere": "lumiere",
    "chevaliers_de_la_justice": "justice",
    "faction_black_moon": "lune_noire",
    "dzorak_orcs": "dzorak",
    "faction_legion_infernale": "legion",
    "faction_dragon_knights": "dragons",
    "maison_du_serpent": "serpent",
    "faction_dwarves": "naine",
    "faction_hauts_elfes": "elfe",
    "faction_legions_imperiales": "empire_hynn",
    "faction_empire": "empire_hynn",
}


def kind_of(fiche):
    """Type de quête jouable déduit d'une fiche de quête du lore."""
    if fiche.get("environnement") == "donjon":
        return "dungeon"
    if fiche.get("category") == "histoire_principale":
        return "main"
    if fiche.get("category") == "faction":
        return "faction"
    try:
        players = int(fiche.get("min_players") or 1)
    except (TypeError, ValueError):
        players = 1
    if fiche.get("quest_kind") == "group" or players > 1:
        return "group"
    if fiche.get("repeatable"):
        return "periodic"
    return "secondary"


def build():
    """Rend (texte à jour, texte actuel, rapport) pour quest_definitions.json."""
    with open(LORE, encoding="utf-8") as f:
        lore = {q["id"]: q for q in json.load(f).get("quests", [])}
    with open(QUESTS, encoding="utf-8") as f:
        current = f.read()
    ids = [q["id"] for q in json.loads(current)["quests"]]

    text = current
    linked, unlinked, factions = [], [], []
    for quest_id in ids:
        fiche = lore.get("quest_" + quest_id)
        if fiche is None:
            unlinked.append(quest_id)
            continue
        kind = kind_of(fiche)
        linked.append((quest_id, kind))
        # Ligne "id" de la quête, puis sa ligne "kind" si elle existe déjà juste après.
        pattern = re.compile(
            r'(?P<id>^(?P<indent>[ \t]*)"id": "' + re.escape(quest_id) + r'",[ \t]*\r?\n)'
            r'(?P<kind>[ \t]*"kind": "[a-z_]*",[ \t]*\r?\n)?', re.M)
        match = pattern.search(text)
        if match is None:
            raise SystemExit("sync_quests: ligne \"id\" introuvable pour la quête '%s'" % quest_id)
        line = "" if kind == "secondary" else '%s"kind": "%s",\n' % (match.group("indent"), kind)
        text = text[:match.start()] + match.group("id") + line + text[match.end():]
        wanted = sorted({FACTIONS[f] for f in fiche.get("for_factions") or [] if f in FACTIONS})
        unknown = sorted(f for f in fiche.get("for_factions") or [] if f not in FACTIONS)
        if wanted or unknown:
            factions.append((quest_id, wanted, unknown))
    json.loads(text)  # garde-fou : le fichier reste un JSON valide
    return text, current, (linked, unlinked, factions)


def main():
    parser = argparse.ArgumentParser(description="Recopie le type des quêtes du lore vers les quêtes jouables.")
    parser.add_argument("--check", action="store_true", help="n'écrit rien ; code 1 si le fichier n'est pas à jour")
    args = parser.parse_args()

    text, current, (linked, unlinked, factions) = build()
    played = {q["id"]: q for q in json.loads(text)["quests"]}
    print("sync_quests: %d quête(s) jouable(s) liée(s) au lore, %d sans fiche" % (len(linked), len(unlinked)))
    for quest_id, kind in linked:
        print("  %-24s %s" % (quest_id, kind))
    for quest_id, wanted, unknown in factions:
        have = sorted(played[quest_id].get("factions") or [])
        if have != wanted or unknown:
            print("  [à décider] %s : le lore la réserve à %s%s ; quête jouable : %s"
                  % (quest_id, ", ".join(wanted) or "—",
                     (" (factions du lore sans équivalent en jeu : %s)" % ", ".join(unknown)) if unknown else "",
                     ", ".join(have) or "ouverte à tous"))

    if text == current:
        print("sync_quests: quest_definitions.json à jour")
        return 0
    if args.check:
        print("sync_quests: quest_definitions.json n'est PAS à jour — lancer python3 tools/lore/sync_quests.py")
        return 1
    with open(QUESTS, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    print("sync_quests: quest_definitions.json mis à jour")
    return 0


if __name__ == "__main__":
    sys.exit(main())
