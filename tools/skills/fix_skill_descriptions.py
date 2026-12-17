#!/usr/bin/env python3
"""Accents des descriptions de techniques (17/12/2026).

Les descriptions de game/data/gameplay/class_skills/*.json étaient écrites sans accents
(« Posture Defensive : reduit les degats subis... ») alors que les noms sont accentués.
Ce script réécrit chaque description : début = nom exact de la technique (espaces doubles
réduits), suite = texte corrigé mot à mot. Le reste du fichier n'est pas touché (mise en
forme conservée). Idempotent.

Usage : python3 tools/skills/fix_skill_descriptions.py [--check]
  --check  n'écrit rien ; code 1 si une description est encore à corriger.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SKILLS = ROOT / "game/data/gameplay/class_skills"

# Mots tels qu'ils apparaissent dans la suite des descriptions -> forme correcte.
WORDS = {
    "allie": "allié", "allies": "alliés", "ameliore": "améliore", "ancetres": "ancêtres",
    "brule": "brûle", "cone": "cône", "decoche": "décoche", "declenche": "déclenche",
    "degat": "dégât", "degats": "dégâts", "deploie": "déploie", "detecte": "détecté",
    "deverse": "déverse", "discretion": "discrétion", "ecailles": "écailles", "ecrase": "écrase",
    "empoisonnees": "empoisonnées", "energie": "énergie", "erige": "érige", "etend": "étend", "execute": "exécute",
    "fleche": "flèche", "fleches": "flèches", "grace": "grâce", "guerisseuse": "guérisseuse",
    "impregne": "imprégné", "isolee": "isolée", "lumiere": "lumière", "maitrise": "maîtrise",
    "marquee": "marquée", "mobilite": "mobilité", "pieges": "pièges", "precise": "précise",
    "presents": "présents", "priere": "prière", "protege": "protège", "reduit": "réduit",
    "reduits": "réduits", "refection": "réfection", "regenerateur": "régénérateur", "regenere": "régénère", "regenerer": "régénérer",
    "repand": "répand", "reparatrice": "réparatrice", "resistant": "résistant", "sacree": "sacrée",
    "tenebreuse": "ténébreuse", "transfere": "transfère", "tres": "très", "vitalite": "vitalité",
}


def fix_tail(text: str) -> str:
    """Corrige les mots connus, sans toucher aux autres."""
    out = re.sub(r"[a-zA-Z]+", lambda m: WORDS.get(m.group(0), m.group(0)), text)
    # « a » préposition : seuls cas présents dans les textes.
    return out.replace("grâce a ", "grâce à ").replace("dégâts a ", "dégâts à ")


def fix_description(name: str, description: str) -> str:
    """Description corrigée d'une technique ; inchangée si elle n'a pas la forme « Nom : texte »."""
    if " : " not in description:
        return fix_tail(description)
    tail = description.split(" : ", 1)[1]
    return f"{re.sub(r' +', ' ', name)} : {fix_tail(tail)}"


def main() -> int:
    check = "--check" in sys.argv[1:]
    pending = 0
    for path in sorted(SKILLS.glob("*.json")):
        raw = path.read_text(encoding="utf-8")
        out = raw
        for skill in json.loads(raw)["skills"]:
            old = skill["description"]
            new = fix_description(skill["name"], old)
            if new == old:
                continue
            needle = json.dumps(old, ensure_ascii=False)
            if needle not in out:
                needle = json.dumps(old)  # fichier écrit avec des échappements \\uXXXX
            if needle not in out and json.dumps(new, ensure_ascii=False) in out:
                continue  # même texte déjà remplacé pour une autre technique
            # L'espacement après les deux-points varie selon le générateur du fichier.
            pattern = re.compile(r'("description":\s*)' + re.escape(needle))
            replacement = json.dumps(new, ensure_ascii=False)
            out, count = pattern.subn(lambda m: m.group(1) + replacement, out)
            if count == 0:
                print(f"[ERREUR] description introuvable : {path.name} {skill['id']}", file=sys.stderr)
                return 2
            pending += 1
        if json.loads(out).keys() != json.loads(raw).keys():
            print(f"[ERREUR] structure modifiée : {path}", file=sys.stderr)
            return 2
        if not check and out != raw:
            path.write_text(out, encoding="utf-8")
    print(f"{pending} description(s) {'à corriger' if check else 'corrigée(s)'}")
    return 1 if (check and pending) else 0


if __name__ == "__main__":
    sys.exit(main())
