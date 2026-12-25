#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# tools/lore/check_quest_rewards.py — barème d'expérience et d'or (QST-11, décision du
# propriétaire du 19/12/2026).
#
# Source du barème : la feuille « LCDLLN_Faction_Races_Classes » du propriétaire, onglets
# « XP & Quêtes » (courbe), « Quêtes par niveau » (nombre de quêtes) et « Récompenses »
# (formules ci-dessous). Ce script refait le calcul et vérifie les fichiers du jeu :
#
#   - courbe : game/data/gameplay/character_stats.json, XP du niveau = base × niveau^facteur ;
#   - quêtes (game/data/quests/quest_definitions.json) :
#       XP = 80 % × XP du niveau × poids ÷ 34,5 × multiplicateur
#            (poids : principale 3, secondaire 2, ambiance 1 ; 34,5 = poids moyen d'un niveau,
#             750/350/500 quêtes par classe sur 100 niveaux ; multiplicateur : donjon 3,
#             groupe 1,5, journalière 0,5) ;
#       or (pb) = 13,89 × 1,1406^niveau × part (principale 1, secondaire 0,6, ambiance 0,25)
#             × multiplicateur — une principale paie 1 pa au niveau 15 et 1 po au niveau 50 ;
#       niveau de la quête = `minLevel` (1 si absent) ;
#   - créatures (game/data/creatures/archetypes.json), pour tout archétype à xpReward > 0 :
#       XP = 20 % × XP du niveau ÷ 30 victimes × rang, rang = PV ÷ (40 × niveau + 20) arrondi,
#       borné à [1 ; 10], 0,5 pour une petite bête (rapport < 0,5).
#
# Le type et le multiplicateur de chaque quête ne sont pas dans quest_definitions.json : ils
# sont listés dans QUESTS ci-dessous (même table que l'onglet « Récompenses »). Une quête
# ajoutée doit y figurer, sinon le contrôle échoue.
#
# Lancement : python3 tools/lore/check_quest_rewards.py   (Python standard, aucune écriture)

import json
import os
import sys
from decimal import Decimal, ROUND_HALF_UP

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STATS = os.path.join(REPO, "game", "data", "gameplay", "character_stats.json")
QUEST_FILE = os.path.join(REPO, "game", "data", "quests", "quest_definitions.json")
ARCHETYPES = os.path.join(REPO, "game", "data", "creatures", "archetypes.json")

SHARE = 0.8            # part de l'XP d'un niveau gagnée par les quêtes
WEIGHT_AVG = 34.5      # (750 × 3 + 350 × 2 + 500 × 1) / 100
KILLS_PER_LEVEL = 30   # victimes de créatures par niveau
WEIGHTS = {"P": 3, "S": 2, "A": 1}
GOLD_PART = {"P": 1.0, "S": 0.6, "A": 0.25}
GOLD_GROWTH = 100 ** (1 / 35)          # 1 pa au niveau 15, 1 po au niveau 50
GOLD_AT_0 = 100 / GOLD_GROWTH ** 15

# quête → (type, multiplicateur) ; le niveau est le `minLevel` du fichier.
QUESTS = {
    "kill_10_boars": ("P", 1), "hunt_collect_enter": ("S", 1), "report_to_guard": ("A", 1),
    "orhendal_sacs": ("A", 1), "orhendal_chaudron": ("S", 1), "orhendal_traces": ("S", 1),
    "orhendal_vieux_male": ("P", 1), "orhendal_ronde": ("P", 1), "orhendal_fumee": ("P", 1),
    "wolf_cull": ("S", 1), "spider_silk": ("S", 1), "alpha_trophy": ("P", 1),
    "bandit_menace": ("P", 1), "bandit_leader": ("P", 1), "stag_offering": ("A", 1),
    "elfes_accueil": ("A", 1), "elfes_chasse": ("P", 1), "elfes_epreuve": ("P", 1),
    "orcs_accueil": ("A", 1), "orcs_chasse": ("P", 1), "orcs_epreuve": ("P", 1),
    "nains_accueil": ("A", 1), "nains_chasse": ("P", 1), "nains_epreuve": ("P", 1),
    "demons_accueil": ("A", 1), "demons_chasse": ("P", 1), "demons_epreuve": ("P", 1),
    "oracle_appel": ("A", 1), "oracle_echos": ("P", 3),
    "lune_accueil": ("A", 1), "lune_vers": ("P", 1), "lune_mere": ("P", 1),
    "lune_incursion": ("P", 1.5),
    "epreuve_reperage": ("S", 1), "epreuve_indices": ("S", 1), "epreuve_reserve": ("S", 1),
    "epreuve_maitrise": ("P", 1), "epreuve_course": ("A", 1), "epreuve_fosse": ("S", 1),
    "epreuve_autel": ("P", 1.5), "epreuve_serment_ombre": ("A", 1),
    "epreuve_serment_lumiere": ("A", 1), "epreuve_escorte": ("S", 1), "epreuve_ombre": ("S", 1),
    "epreuve_reliquaire_aube": ("S", 0.5), "epreuve_reliquaire_crepuscule": ("S", 0.5),
    "epreuve_reliquaire_veille": ("S", 0.5),
}


def rnd(x):
    """Arrondi au plus proche, demi vers le haut (comme ARRONDI de la feuille)."""
    return int(Decimal(repr(x)).quantize(Decimal("1"), rounding=ROUND_HALF_UP))


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def main():
    stats = load(STATS)
    base, factor = stats["xp"]["base"], stats["xp"]["factor"]
    level_max = stats.get("level_max", 100)

    def xp_level(level):
        return rnd(base * level ** factor)

    errors = []
    for q in load(QUEST_FILE)["quests"]:
        qid = q["id"]
        if qid not in QUESTS:
            errors.append(f"quête {qid} : absente du barème (type et multiplicateur à ajouter)")
            continue
        kind, mult = QUESTS[qid]
        level = q.get("minLevel", 1)
        if not 1 <= level < level_max:
            errors.append(f"quête {qid} : minLevel {level} hors de 1..{level_max - 1}")
            continue
        want_xp = max(1, rnd(SHARE * xp_level(level) * WEIGHTS[kind] / WEIGHT_AVG * mult))
        want_gold = max(1, rnd(rnd(GOLD_AT_0 * GOLD_GROWTH ** level) * GOLD_PART[kind] * mult))
        got = q.get("rewards", {})
        if got.get("xp") != want_xp or got.get("gold") != want_gold:
            errors.append(f"quête {qid} (niv. {level}, {kind} ×{mult}) : xp {got.get('xp')} / or "
                          f"{got.get('gold')}, barème {want_xp} / {want_gold}")
    for qid in QUESTS:
        if qid not in {q["id"] for q in load(QUEST_FILE)["quests"]}:
            errors.append(f"barème : quête {qid} inconnue de quest_definitions.json")

    for a in load(ARCHETYPES)["archetypes"]:
        if a.get("xpReward", 0) <= 0:
            continue
        level, hp = a["level"], a["stats"]["hp"]
        ratio = hp / (40 * level + 20)
        rank = 0.5 if ratio < 0.5 else max(1, min(10, rnd(ratio)))
        want = max(1, rnd(max(1, rnd((1 - SHARE) * xp_level(level) / KILLS_PER_LEVEL)) * rank))
        if a["xpReward"] != want:
            errors.append(f"créature {a['id']} {a['name']} (niv. {level}) : xpReward {a['xpReward']}, "
                          f"barème {want}")

    if errors:
        print("check_quest_rewards : écarts au barème")
        for e in errors:
            print("  " + e)
        return 1
    print(f"check_quest_rewards : {len(QUESTS)} quêtes et créatures conformes au barème")
    return 0


if __name__ == "__main__":
    sys.exit(main())
