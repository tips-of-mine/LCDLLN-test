#!/usr/bin/env python3
"""Publication du client LCDLLN (CI uniquement — docs/LAUNCHER.md, docs/VERSIONING.md).

Orchestre l'outil C++ `lcdlln_release` (stockage par empreinte) et les releases
GitHub du dépôt de distribution. Sous-commandes :

  layer    (Build Linux, push sur main) publie la couche « monde » générée
           (game/data/zones, instances, world) : seuls les objets nouveaux sont
           compressés et téléversés ;
  layer-alias (Build Linux, monde restauré du cache) recopie la couche monde du
           commit qui a généré ce monde identique sous le nom du commit courant ;
  release  (release-client.yml) assemble la version : couche binaires + données
           (artefact du job Windows « client »), couche monde (ci-dessus, sinon
           celle de la version précédente), launcher, version.txt ; calcule la
           version AAAA.MM.U.C, met à jour le journal, signe le canal test ;
  promote  (release-live.yml, déclenchement manuel) promeut une version test
           vers le canal live, sans recompilation ;
  prune    (release-prune.yml, déclenchement manuel) supprime les paquets que
           plus aucune version conservée n'utilise (simulation par défaut) ;
  selftest vérifie les fonctions pures (version, titres de PR) sans réseau.

Releases GitHub utilisées (toutes en « prerelease ») :
  store-NNN       paquets d'objets (*.pack) et manifestes (manifest-<build>.tsv) ;
  lcdlln-layers   manifestes de couche par commit (layer-gen-<sha>.tsv) ;
  lcdlln-state    état de publication (state.json), canaux par build, launchers ;
  channel-test    channel.txt + channel.txt.sig (canal test) ;
  channel-live    channel.txt + channel.txt.sig + lcdlln_launcher.exe (canal live) ;
  journal         journal-index.json, journal-AAAA-MM.json, journal-latest.json.

Dépendances : bibliothèque standard Python, `gh` (préinstallé sur les runners),
`openssl` (signature). Aucune de ces briques n'est livrée au joueur.
"""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Optional

try:
    from zoneinfo import ZoneInfo
except ImportError:  # pragma: no cover - Python < 3.9
    ZoneInfo = None  # type: ignore

# ---------------------------------------------------------------------------
# Constantes (source unique : à garder alignées avec docs/LAUNCHER.md)
# ---------------------------------------------------------------------------

#: Fichiers lus seulement par le serveur : jamais livrés au joueur (lieux secrets,
#: spawners, passages, lignes maritimes, portails, ressources de récolte).
SERVER_ONLY = [
    "secret_places.json",
    "spawners.json",
    "passages.json",
    "sea_lines.json",
    "portals.json",
    "gathering_nodes.json",
    # v1.0.146 — cartes instanciées : règles et arrivées des modèles (shard seul).
    "instance_templates.json",
    "instance_entries.json",
    # v1.0.148 — défis de saut (plongeoir de Magistrya, exploit secret) : shard seul.
    "jump_challenges.json",
    # Boîte à outils (07/12/2026) — objets à deux états et rencontres (shard seul).
    "mechanisms.json",
    "encounters.json",
    # Lot 3 (08/12/2026) — points et objets de quête (shard seul).
    "quest_spots.json",
    # Lot 3 bis (09/12/2026) — trajets d'escorte et gardes d'infiltration (shard seul).
    "quest_routes.json",
    # Lot 4 (10/12/2026) — opérations multifactions : missions, objet unique (shard seul).
    "operations.json",
    # Boîte à outils (10/12/2026) — murs invisibles vérifiés par le shard (shard seul).
    "blockers.json",
    # METEO.1 (31/12/2026) — climats et météo par région (shard seul).
    "weather_climates.json",
]

#: Fichiers de configuration : les modifications locales du joueur sont conservées.
CONFIG_PATHS = ["config.json", "config/server.ini"]

#: Domaines des titres de PR (liste fermée validée le 28/11/2026).
PLAYER_DOMAINS = ["Carte", "Monde", "Combat", "Classes", "Quêtes", "PNJ", "Interface", "Son",
                  "Graphismes", "Performance", "Portail", "Assets"]
INTERNAL_DOMAINS = ["Serveur", "Client", "Éditeur", "Refacto", "CI", "Docs", "Outils"]
ALL_DOMAINS = PLAYER_DOMAINS + INTERNAL_DOMAINS

#: Titre structuré : « [MAJ] Domaine : description (lore vX.Y.Z) (#123) ».
TITLE_RE = re.compile(r"^\s*(?P<maj>\[MAJ\]\s*)?(?P<domain>[^:\[\]]{1,30}?)\s*:\s*(?P<text>.+?)\s*$")
PR_SUFFIX_RE = re.compile(r"\s*\(#(?P<pr>\d+)\)\s*$")

#: Préfixes de la couche « monde » (sorties de tools/world_gen, non versionnées).
GEN_PREFIXES = ["game/data/zones/", "game/data/instances/", "game/data/world/"]

#: Extensions compressées avec le filtre delta 16 bits (heightmaps).
DELTA16_EXT = [".r16h"]

#: Rasters du terrain compressés par le codec Raster (Codec.h) :
#: extension → (en-tête, largeur, hauteur, canaux, octets par échantillon).
#: Un fichier dont la taille ne correspond pas exactement garde les codecs
#: génériques (aucun risque si le générateur change de résolution, seulement
#: une compression moins bonne : mettre alors cette table à jour).
RASTERS = {
    ".slap": (12, 2048, 2048, 4, 1),   # splat : 4 poids 8 bits
    ".r16h": (12, 2049, 2049, 1, 2),   # relief 16 bits
    ".grms": (12, 2048, 2048, 1, 1),   # masque d'herbe
    ".gndm": (36, 2048, 2048, 1, 1),   # masque de sol
    ".frms": (40, 1024, 1024, 1, 1),   # masque de forêt
}

#: Correctifs par blocs (A2) : fichiers d'au moins cette taille découpés en blocs
#: (couches binaires, données et monde ; jamais le launcher ni version.txt).
BLOCK_MIN_SIZE = 2 * 1024 * 1024
#: Index cumulatif des blocs publiés (release d'état), et suffixe de celui d'une couche monde.
CHUNKS_NAME = "chunks.tsv"
CHUNKS_SUFFIX = ".chunks.tsv"
CHUNKS_HEADER = "#lcdlln-chunks 1"

STATE_TAG = "lcdlln-state"
LAYERS_TAG = "lcdlln-layers"
JOURNAL_TAG = "journal"
STORE_PREFIX = "store-"
#: Une release GitHub accepte 1000 fichiers : on change de release bien avant.
STORE_MAX_ASSETS = 900
PARIS = ZoneInfo("Europe/Paris") if ZoneInfo else dt.timezone.utc

REPO_ROOT = Path(__file__).resolve().parents[2]

# ---------------------------------------------------------------------------
# Fonctions pures (testées par `selftest`)
# ---------------------------------------------------------------------------


def next_version(prev: Optional[dict], year: int, month: int, important: bool) -> tuple[int, int, int, int]:
    """Version suivante AAAA.MM.U.C (docs/VERSIONING.md).

    - premier build du mois (ou tout premier) : AAAA.MM.0.0 ;
    - mise à jour importante : U + 1, C = 0 ;
    - sinon : C + 1.
    """
    if not prev or (prev.get("year"), prev.get("month")) != (year, month):
        return (year, month, 0, 0)
    if important:
        return (year, month, int(prev["major"]) + 1, 0)
    return (year, month, int(prev["major"]), int(prev["minor"]) + 1)


def format_version(v: tuple[int, int, int, int]) -> str:
    """« 2026.11.0.3 » (mois sur deux chiffres)."""
    return f"{v[0]}.{v[1]:02d}.{v[2]}.{v[3]}"


def parse_commit_title(subject: str) -> dict:
    """Analyse un titre de commit (titre de PR fusionnée).

    Renvoie {domain, text, important, internal, pr, structured}. Un titre non
    structuré (antérieur à la règle) est classé dans le domaine « Divers ».
    """
    pr = None
    m = PR_SUFFIX_RE.search(subject)
    if m:
        pr = int(m.group("pr"))
        subject = subject[: m.start()]
    t = TITLE_RE.match(subject)
    if t:
        raw = t.group("domain").strip()
        domain = next((d for d in ALL_DOMAINS if d.lower() == raw.lower()), None)
        if domain:
            return {
                "domain": domain,
                "text": t.group("text").strip(),
                "important": bool(t.group("maj")),
                "internal": domain in INTERNAL_DOMAINS,
                "pr": pr,
                "structured": True,
            }
    important = subject.lstrip().startswith("[MAJ]")
    text = subject.replace("[MAJ]", "", 1).strip() if important else subject.strip()
    return {"domain": "Divers", "text": text, "important": important, "internal": False, "pr": pr, "structured": False}


def title_is_valid(title: str) -> bool:
    """Contrôle d'un titre de PR (workflow pr-title.yml)."""
    note = parse_commit_title(title)
    return note["structured"] and len(note["text"]) >= 5


def sanitize_news(text: str) -> str:
    """Texte d'actualité sur une ligne, sans séparateur du fichier de canal."""
    return re.sub(r"[\r\n\t|]", " ", text).strip()


def serialize_channel(info: dict) -> str:
    """Même format que SerializeChannel (src/launcher/core/Formats.cpp)."""
    keys = ["format", "channel", "version", "build", "commit", "published", "manifest_url", "manifest_sha256",
            "manifest_size", "launcher_build", "launcher_sha256", "launcher_size", "launcher_pack_url",
            "launcher_offset", "launcher_csize", "launcher_codec", "status_url"]
    lines = ["#lcdlln-channel 1"]
    for k in keys:
        lines.append(f"{k}={info.get(k, '')}")
    if info.get("news_url"):
        # Clé additive (format=1 inchangé) : un ancien launcher l'ignore.
        lines.append(f"news_url={info['news_url']}")
    for n in info.get("news", [])[:5]:
        lines.append("news=" + "|".join(sanitize_news(str(n[f])) for f in ("version", "date", "domain", "text")))
    return "\n".join(lines) + "\n"


def parse_manifest(text: str) -> tuple[dict, list[list[str]]]:
    """Manifeste TSV → (en-têtes, lignes). Format : src/launcher/core/Formats.h."""
    headers: dict = {}
    rows: list[list[str]] = []
    for line in text.splitlines():
        if not line:
            continue
        if line.startswith("#"):
            if line.startswith("#base_url "):
                headers["base_url"] = line[10:]
            elif line.startswith("#version "):
                headers["version"] = line[9:]
            elif line.startswith("#build "):
                headers["build"] = line[7:]
            continue
        cols = line.split("\t")
        while len(cols) < 8:
            cols.append("")
        # 9e colonne (somme des blocs) seulement pour les recettes `k`.
        rows.append(cols[:9] if "k" in cols[7] and len(cols) > 8 else cols[:8])
    return headers, rows


def merge_chunk_indexes(texts: list[str]) -> str:
    """Fusionne des index de blocs (`#lcdlln-chunks 1`) : union par empreinte, premier vu gardé.

    Un bloc publié ne bouge jamais (paquets conservés) : l'union est sûre, même si
    plusieurs publications concurrentes ont ajouté le même bloc à des endroits différents.
    """
    seen: dict[str, str] = {}
    for text in texts:
        for line in text.splitlines():
            if not line or line.startswith("#"):
                continue
            sha = line.split("\t", 1)[0]
            if len(sha) == 64 and sha not in seen:
                seen[sha] = line
    return CHUNKS_HEADER + "\n" + "".join(seen[k] + "\n" for k in sorted(seen))


def merge_layers(base_rows: list[list[str]], layers: dict[str, list[list[str]]]) -> list[list[str]]:
    """Fusionne la version précédente et les couches reconstruites.

    Chaque entrée porte la lettre de sa couche dans ses drapeaux (b binaires,
    d données, g monde, v version). Une couche présente remplace TOUTES les
    entrées de la base portant sa lettre ; une couche absente garde celles de la
    version précédente. En cas de collision de chemin, l'ordre b, d, g, v
    s'applique (la dernière gagne).
    """
    result: dict[str, list[str]] = {}
    for row in base_rows:
        flags = row[7]
        if any(letter in flags for letter in layers):
            continue
        result[row[0]] = row
    for letter in "bdgv":
        for row in layers.get(letter, []):
            result[row[0]] = row
    return [result[p] for p in sorted(result)]


def kept_builds(builds: list[int], test_build: int, live_build: int, keep: int) -> set[int]:
    """Builds conservés par `prune` : canaux test et live, plus les `keep` builds précédant le build test.

    Un build plus récent que le build test n'existe pas (le build test est toujours le dernier
    publié) ; s'il apparaissait, il serait conservé par prudence.
    """
    kept = {b for b in (test_build, live_build) if b > 0}
    older = sorted((b for b in builds if b < test_build), reverse=True)
    kept.update(older[:max(keep, 0)])
    kept.update(b for b in builds if b > test_build)
    return kept


def merge_spans(items: list[tuple[int, int]], max_gap: int, max_span: int) -> list[tuple[int, int]]:
    """Regroupe des plages (début, longueur) d'un même paquet en lectures HTTP contiguës.

    Deux plages séparées de moins de `max_gap` octets sont lues ensemble, sans dépasser
    `max_span` octets par lecture (une plage plus longue reste seule). Renvoie (début, fin exclue).
    """
    spans: list[tuple[int, int]] = []
    for off, size in sorted(items):
        end = off + size
        if spans and off - spans[-1][1] <= max_gap and end - spans[-1][0] <= max_span:
            spans[-1] = (spans[-1][0], max(spans[-1][1], end))
        else:
            spans.append((off, end))
    return spans


def parse_recipe_blocks(text: str) -> list[list[str]]:
    """Blocs d'une recette `#lcdlln-recipe 1` → lignes d'index (empreinte, taille, paquet, position, csize, codec).

    Lève ValueError si la recette est mal formée : `prune` ne supprime rien sur une lecture douteuse.
    """
    lines = text.splitlines()
    if not lines or lines[0] != "#lcdlln-recipe 1":
        raise ValueError("en-tête de recette absent")
    out = []
    for line in lines[1:]:
        if not line:
            continue
        c = line.split("\t")
        if len(c) != 6 or len(c[1]) != 64 or not c[2].startswith(STORE_PREFIX):
            raise ValueError(f"ligne de recette invalide : {line[:80]}")
        out.append([c[1], c[0], c[2], c[3], c[4], c[5]])
    if not out:
        raise ValueError("recette vide")
    return out


def filter_chunk_index(text: str, kept_packs: set[str], fresh: list[list[str]]) -> str:
    """Index de blocs après `prune` : blocs des recettes conservées d'abord, puis anciennes entrées
    dont le paquet est conservé.

    Les recettes conservées passent en premier : un bloc republié (recompression) garde ainsi
    l'emplacement encore téléchargeable plutôt que celui d'un paquet supprimé.
    """
    fresh_text = CHUNKS_HEADER + "\n" + "".join("\t".join(r) + "\n" for r in fresh)
    old = [line for line in text.splitlines()
           if line and not line.startswith("#") and len(line.split("\t")) > 2 and line.split("\t")[2] in kept_packs]
    return merge_chunk_indexes([fresh_text, CHUNKS_HEADER + "\n" + "".join(x + "\n" for x in old)])


def selftest() -> int:
    """Tests des fonctions pures (exécutés par build-linux)."""
    failures = []

    def check(cond: bool, msg: str) -> None:
        if not cond:
            failures.append(msg)

    check(next_version(None, 2026, 11, False) == (2026, 11, 0, 0), "premier build")
    prev = {"year": 2026, "month": 11, "major": 0, "minor": 3}
    check(next_version(prev, 2026, 11, False) == (2026, 11, 0, 4), "correction")
    check(next_version(prev, 2026, 11, True) == (2026, 11, 1, 0), "mise à jour importante")
    check(next_version(prev, 2026, 12, True) == (2026, 12, 0, 0), "changement de mois")
    check(format_version((2027, 1, 101, 12)) == "2027.01.101.12", "format")
    n = parse_commit_title("[MAJ] Carte : Lhynn et l'Oracle (lore v1.0.145) (#1183)")
    check(n["domain"] == "Carte" and n["important"] and n["pr"] == 1183 and not n["internal"]
          and n["text"] == "Lhynn et l'Oracle (lore v1.0.145)", "titre structuré important")
    n = parse_commit_title("CI : graphe Graphify (#1135)")
    check(n["domain"] == "CI" and n["internal"] and not n["important"], "titre interne")
    n = parse_commit_title("éditeur : outil de pinceau")
    check(n["domain"] == "Éditeur", "domaine insensible à la casse")
    n = parse_commit_title("SND.2c — Volume des pas abaissé (#1175)")
    check(n["domain"] == "Divers" and not n["structured"], "titre historique non structuré")
    check(title_is_valid("[MAJ] Interface : launcher de mise à jour"), "titre valide")
    check(not title_is_valid("Launcher : mise à jour"), "domaine hors liste refusé")
    check(not title_is_valid("Carte :"), "texte vide refusé")
    ch = serialize_channel({"format": 1, "channel": "test", "news": [
        {"version": "2026.11.0.3", "date": "2026-11-28", "domain": "Carte", "text": "a|b\nc"}]})
    check("news=2026.11.0.3|2026-11-28|Carte|a b c" in ch and ch.startswith("#lcdlln-channel 1\n"), "canal")
    check("news_url=" not in ch, "canal : pas de news_url vide")
    check("news_url=https://p/api/news?format=tsv\n" in serialize_channel({"format": 1, "news_url": "https://p/api/news?format=tsv"}),
          "canal : adresse des actualités")
    base = [["a.exe", "1", "x" * 64, "p", "0", "1", "0", "b"],
            ["game/data/x", "1", "y" * 64, "p", "1", "1", "0", "d"],
            ["game/data/zones/c/h.r16h", "1", "z" * 64, "p", "2", "1", "3", "g"],
            ["version.txt", "1", "w" * 64, "p", "3", "1", "0", "v"]]
    merged = merge_layers(base, {"v": [["version.txt", "2", "v" * 64, "q", "0", "2", "0", "v"]],
                                 "b": [["a.exe", "2", "e" * 64, "q", "2", "2", "1", "b"]]})
    paths = {r[0]: r for r in merged}
    check(paths["a.exe"][2] == "e" * 64 and paths["version.txt"][1] == "2", "couches remplacées")
    check(paths["game/data/zones/c/h.r16h"][2] == "z" * 64 and "game/data/x" in paths, "couches absentes conservées")
    _, krows = parse_manifest("#lcdlln-manifest 1\na\t5\t" + "a" * 64 + "\tp\t0\t9\t0\tgk\t42\nb\t1\t" + "b" * 64
                              + "\tp\t9\t1\t0\tg\n")
    check(krows[0][7:] == ["gk", "42"] and len(krows[1]) == 8, "manifeste : colonne des blocs conservée")
    merged_idx = merge_chunk_indexes([CHUNKS_HEADER + "\n" + "c" * 64 + "\t1\tp\t0\t1\t0\n",
                                      CHUNKS_HEADER + "\n" + "c" * 64 + "\t1\tq\t5\t1\t0\n" + "d" * 64 + "\t2\tq\t6\t2\t1\n"])
    check(merged_idx.splitlines() == [CHUNKS_HEADER, "c" * 64 + "\t1\tp\t0\t1\t0", "d" * 64 + "\t2\tq\t6\t2\t1"],
          "index de blocs : union, premier emplacement gardé")
    check(kept_builds([1, 2, 3, 4, 5, 6, 7], 7, 7, 3) == {4, 5, 6, 7}, "rétention : 3 builds précédents")
    check(kept_builds([1, 2, 3, 4, 5, 6, 7], 7, 2, 3) == {2, 4, 5, 6, 7}, "rétention : build live ancien gardé")
    check(kept_builds([5, 6, 7], 7, 7, 0) == {7}, "rétention : seulement le build en ligne")
    check(merge_spans([(100, 10), (0, 10), (5000, 10)], 1000, 4096) == [(0, 110), (5000, 5010)],
          "lectures de recettes regroupées")
    check(merge_spans([(0, 10), (20, 5000)], 1000, 4096) == [(0, 10), (20, 5020)], "lecture plafonnée")
    rb = parse_recipe_blocks("#lcdlln-recipe 1\n5\t" + "a" * 64 + "\tstore-001/x.pack\t0\t3\t2\n")
    check(rb == [["a" * 64, "5", "store-001/x.pack", "0", "3", "2"]], "recette analysée")
    try:
        parse_recipe_blocks("pas une recette")
        check(False, "recette invalide refusée")
    except ValueError:
        pass
    idx = filter_chunk_index(CHUNKS_HEADER + "\n" + "a" * 64 + "\t5\tstore-001/old.pack\t0\t3\t2\n"
                             + "b" * 64 + "\t1\tstore-001/x.pack\t9\t1\t0\n"
                             + "c" * 64 + "\t1\tstore-001/old.pack\t9\t1\t0\n", {"store-001/x.pack"}, rb)
    check(idx.splitlines() == [CHUNKS_HEADER, "a" * 64 + "\t5\tstore-001/x.pack\t0\t3\t2",
                               "b" * 64 + "\t1\tstore-001/x.pack\t9\t1\t0"], "index de blocs nettoyé")
    # Ordre des publications (clone éventuellement superficiel : parent testé s'il existe).
    head = git("rev-parse", "HEAD")
    check(not is_same_or_older(head, ""), "aucune version publiée")
    check(is_same_or_older(head, head), "même commit déjà publié")
    parent = run(["git", "rev-parse", "--verify", "-q", "HEAD~1"], check=False, capture=True).stdout.strip()
    if parent:
        check(is_same_or_older(parent, head), "commit plus ancien refusé")
        check(not is_same_or_older(head, parent), "commit plus récent accepté")
        layers_names = [f"layer-gen-{parent}.tsv", f"layer-gen-{head}.tsv", "layer-gen-x.tsv"]
        check(latest_ancestor_layer(layers_names, head) == f"layer-gen-{head}.tsv", "couche monde la plus récente")
        check(latest_ancestor_layer([f"layer-gen-{head}.tsv"], parent) == "", "couche monde d'un commit futur écartée")
    if failures:
        for f in failures:
            print(f"[FAIL] {f}", file=sys.stderr)
        return 1
    print("publish.py selftest OK")
    return 0


# ---------------------------------------------------------------------------
# Accès au dépôt et à GitHub
# ---------------------------------------------------------------------------


def run(cmd: list[str], check: bool = True, capture: bool = False, cwd: Optional[Path] = None) -> subprocess.CompletedProcess:
    """Exécute une commande ; sortie capturée si demandé (jamais de secret en argument)."""
    return subprocess.run(cmd, check=check, cwd=str(cwd or REPO_ROOT), text=True,
                          stdout=subprocess.PIPE if capture else None, stderr=subprocess.PIPE if capture else None)


def git(*args: str) -> str:
    return run(["git", *args], capture=True).stdout.strip()


def is_same_or_older(sha: str, published: str) -> bool:
    """Vrai si `sha` est le commit déjà publié ou l'un de ses ancêtres.

    Deux pushes rapprochés sur main peuvent finir leurs builds dans le désordre :
    sans ce contrôle, le run du commit le plus ancien republierait un contenu
    périmé par-dessus le plus récent. Commit publié inconnu de l'historique local
    (clone partiel, historique réécrit) : on ne bloque pas, avec un avertissement.
    """
    if not published:
        return False
    if sha == published:
        return True
    res = run(["git", "merge-base", "--is-ancestor", sha, published], check=False, capture=True)
    if res.returncode == 0:
        return True
    if res.returncode != 1:
        print(f"::warning::Commit publié {published[:12]} introuvable localement : ordre non vérifié.")
    return False


def latest_ancestor_layer(names: list[str], sha: str) -> str:
    """Nom de la couche monde (`layer-gen-<commit>.tsv`) du commit ancêtre le plus récent de `sha`.

    Chaîne vide si aucune. Les commits inconnus de l'historique local sont écartés.
    """
    best = ""
    for name in names:
        m = re.fullmatch(r"layer-gen-([0-9a-f]{40})\.tsv", name)
        if not m or not is_same_or_older(m.group(1), sha):
            continue
        if not best or is_same_or_older(best[len("layer-gen-"):-4], m.group(1)):
            best = name
    return best


def pubkey_hex(key_pem: str, work: Path) -> str:
    """Clé publique X‖Y (128 caractères hex) de la clé privée ECDSA P-256, comme build-windows.yml."""
    key = work / "pub-check.pem"
    key.write_text(key_pem, encoding="utf-8")
    os.chmod(key, 0o600)
    try:
        der = subprocess.run(["openssl", "ec", "-in", str(key), "-pubout", "-outform", "DER"],
                             check=True, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout
    finally:
        key.unlink(missing_ok=True)
    return der[-64:].hex()


def launcher_has_key(exe: Path, key_pem: str, work: Path) -> bool:
    """Vrai si le launcher embarque la clé publique du secret (chaîne hex compilée par CMake)."""
    return pubkey_hex(key_pem, work).encode("ascii") in exe.read_bytes()


class GitHub:
    """Petites opérations de release via `gh` (jeton GH_TOKEN de la CI)."""

    def __init__(self, repo: str):
        self.repo = repo

    def release_exists(self, tag: str) -> bool:
        return run(["gh", "release", "view", tag, "-R", self.repo, "--json", "tagName"], check=False,
                   capture=True).returncode == 0

    def ensure_release(self, tag: str, title: str, notes: str) -> None:
        if not self.release_exists(tag):
            run(["gh", "release", "create", tag, "-R", self.repo, "--prerelease", "--title", title, "--notes", notes,
                 "--target", os.environ.get("GITHUB_SHA", "main")])

    def assets(self, tag: str) -> list[str]:
        r = run(["gh", "release", "view", tag, "-R", self.repo, "--json", "assets", "-q", ".assets[].name"],
                check=False, capture=True)
        return [a for a in r.stdout.splitlines() if a] if r.returncode == 0 else []

    def download(self, tag: str, name: str, dest: Path) -> Optional[Path]:
        dest.mkdir(parents=True, exist_ok=True)
        r = run(["gh", "release", "download", tag, "-R", self.repo, "-p", name, "-D", str(dest), "--clobber"],
                check=False, capture=True)
        path = dest / name
        return path if r.returncode == 0 and path.exists() else None

    def upload(self, tag: str, paths: list[Path]) -> None:
        # Par lots : une commande par fichier volumineux reste lisible dans les journaux.
        for p in paths:
            run(["gh", "release", "upload", tag, str(p), "-R", self.repo, "--clobber"])

    def url(self, tag: str, name: str) -> str:
        return f"https://github.com/{self.repo}/releases/download/{tag}/{name}"


def load_state(gh: GitHub, work: Path) -> dict:
    """État de publication (state.json de la release lcdlln-state) ; vide au premier passage."""
    p = gh.download(STATE_TAG, "state.json", work / "state")
    return json.loads(p.read_text(encoding="utf-8")) if p else {}


def save_state(gh: GitHub, work: Path, state: dict) -> None:
    gh.ensure_release(STATE_TAG, "Publication du client : état", "État interne de la publication (ne pas supprimer).")
    p = work / "state.json"
    p.write_text(json.dumps(state, indent=2, ensure_ascii=False), encoding="utf-8")
    gh.upload(STATE_TAG, [p])


def base_manifest(gh: GitHub, state: dict, work: Path) -> Optional[Path]:
    """Manifeste de la dernière version publiée (objets réutilisables)."""
    m = state.get("manifest")
    return gh.download(m["tag"], m["name"], work / "base") if m else None


def pick_store_tag(gh: GitHub, state: dict) -> str:
    """Release de stockage courante, ou la suivante si elle approche 1000 fichiers."""
    tag = state.get("store_tag") or f"{STORE_PREFIX}001"
    if len(gh.assets(tag)) >= STORE_MAX_ASSETS:
        tag = f"{STORE_PREFIX}{int(tag[len(STORE_PREFIX):]) + 1:03d}"
    gh.ensure_release(tag, f"Stockage du client ({tag})",
                      "Paquets d'objets du launcher (ne pas supprimer : référencés par les manifestes).")
    return tag


def load_chunks(gh: GitHub, work: Path) -> Optional[Path]:
    """Index cumulatif des blocs publiés (release d'état) ; None au premier passage."""
    return gh.download(STATE_TAG, CHUNKS_NAME, work / "chunks")


def pack_layer(tool: Path, gh: GitHub, store_tag: str, kind: str, sha: str, root: Path, prefix: str,
               files: Optional[list[str]], base: Optional[Path], flags: str, work: Path,
               config_paths: Optional[list[str]] = None, chunks: Optional[Path] = None,
               blocks: bool = True) -> list[list[str]]:
    """Construit une couche avec lcdlln_release et téléverse ses nouveaux paquets.

    \\param chunks Index des blocs déjà publiés (réutilisés sans être republiés).
    \\param blocks False pour une couche jamais découpée (launcher, version.txt) ; sinon
                  l'index des nouveaux blocs est écrit dans `layer-<kind>-<sha>.chunks.tsv`.
    """
    out_dir = work / f"pack-{kind}"
    shutil.rmtree(out_dir, ignore_errors=True)
    out_dir.mkdir(parents=True)
    layer = work / f"layer-{kind}-{sha}.tsv"
    # Nom de paquet unique par passage : un paquet publié n'est jamais réécrit
    # (`--clobber`), même si la même couche est republiée pour le même commit
    # (relance, recompression) — les manifestes existants y pointent toujours.
    stamp = dt.datetime.now(dt.timezone.utc).strftime("%Y%m%d%H%M%S")
    cmd = [str(tool), "pack", "--root", str(root), "--pack-dir", str(out_dir),
           "--pack-name", f"{store_tag}/{kind}-{sha[:12]}-{stamp}", "--out", str(layer), "--flags", flags]
    if prefix:
        cmd += ["--prefix", prefix]
    if files is not None:
        lst = work / f"list-{kind}.txt"
        lst.write_text("\n".join(files) + "\n", encoding="utf-8")
        cmd += ["--list", str(lst)]
    if base:
        cmd += ["--base", str(base)]
    for name in SERVER_ONLY:
        cmd += ["--exclude-name", name]
    for ext in DELTA16_EXT:
        cmd += ["--delta16-ext", ext]
    for c in config_paths or []:
        cmd += ["--config-path", c]
    for ext, (hdr, w, h, c, b) in RASTERS.items():
        cmd += ["--raster", f"{ext}:{hdr}:{w}:{h}:{c}:{b}"]
    if blocks:
        cmd += ["--block-min-size", str(BLOCK_MIN_SIZE), "--chunks-out", str(layer.with_name(layer.stem + CHUNKS_SUFFIX))]
        if chunks:
            cmd += ["--chunks", str(chunks)]
    run(cmd)
    run([str(tool), "verify", "--manifest", str(layer), "--pack-root", str(out_dir), "--only-local"])
    packs = sorted((out_dir / store_tag).glob("*.pack")) if (out_dir / store_tag).exists() else []
    if packs:
        gh.upload(store_tag, packs)
    _, rows = parse_manifest(layer.read_text(encoding="utf-8"))
    for row in rows:
        if any(row[0].endswith("/" + n) or row[0] == n for n in SERVER_ONLY):
            raise SystemExit(f"[publish] fichier serveur dans la couche {kind} : {row[0]}")
    return rows


# ---------------------------------------------------------------------------
# Sous-commandes
# ---------------------------------------------------------------------------


def cmd_layer(args: argparse.Namespace) -> int:
    """Couche « monde » (Build Linux) : sorties de world_gen + fichiers suivis qu'il a modifiés."""
    gh = GitHub(args.repo)
    work = Path(tempfile.mkdtemp(prefix="lcdlln-layer-"))
    state = load_state(gh, work)
    root = REPO_ROOT / "game" / "data"
    others = git("ls-files", "--others", "game/data").splitlines()
    modified = git("ls-files", "-m", "game/data").splitlines()
    files = sorted({p for p in others + modified if any(p.startswith(x) for x in GEN_PREFIXES)})
    if not files:
        print("[publish] aucune sortie de world_gen : couche monde non publiée")
        return 0
    rel = [p[len("game/data/"):] for p in files]
    store_tag = pick_store_tag(gh, state)
    # --repack : rien n'est repris des versions publiées (nouveaux codecs appliqués à
    # tout le monde, pour les nouvelles installations) ; les anciens paquets restent.
    base = None if args.repack else base_manifest(gh, state, work)
    chunks = None if args.repack else load_chunks(gh, work)
    rows = pack_layer(Path(args.tool), gh, store_tag, "gen", args.sha, root, "game/data/", rel,
                      base, "g", work, chunks=chunks)
    gh.ensure_release(LAYERS_TAG, "Publication du client : couches", "Manifestes de couche par commit (internes).")
    # Index des nouveaux blocs d'abord : `release` le fusionne dans l'index cumulatif.
    gh.upload(LAYERS_TAG, [work / f"layer-gen-{args.sha}{CHUNKS_SUFFIX}", work / f"layer-gen-{args.sha}.tsv"])
    # La release de stockage choisie est mémorisée par `release` (state.json).
    print(f"[publish] couche monde publiée ({len(rows)} fichiers, release {store_tag})")
    return 0


def cmd_layer_alias(args: argparse.Namespace) -> int:
    """Couche « monde » d'un commit dont le monde a été restauré du cache (Build Linux).

    Le générateur est déterministe : même empreinte d'entrées (world-key.sh) = même
    monde. La couche du commit qui l'a généré est donc recopiée sous le nom du commit
    courant, avec son index de blocs, sans rien recompresser ni republier.
    """
    gh = GitHub(args.repo)
    work = Path(tempfile.mkdtemp(prefix="lcdlln-alias-"))
    src = gh.download(LAYERS_TAG, f"layer-gen-{args.source}.tsv", work / "src")
    if not src:
        raise SystemExit(f"[publish] couche monde du commit {args.source[:12]} absente : relancez Build Linux "
                         "(Run workflow, « regen_world » coché) pour régénérer le monde")
    dst = work / f"layer-gen-{args.sha}.tsv"
    shutil.copyfile(src, dst)
    chunks_dst = work / f"layer-gen-{args.sha}{CHUNKS_SUFFIX}"
    chunks_src = gh.download(LAYERS_TAG, f"layer-gen-{args.source}{CHUNKS_SUFFIX}", work / "src")
    if chunks_src:
        shutil.copyfile(chunks_src, chunks_dst)
    else:
        chunks_dst.write_text(CHUNKS_HEADER + "\n", encoding="utf-8")
    gh.upload(LAYERS_TAG, [chunks_dst, dst])
    print(f"[publish] couche monde reprise de {args.source[:12]} pour {args.sha[:12]}")
    return 0


def important_markers() -> dict:
    """Marqueurs de compatibilité lus dans le dépôt (critères « mise à jour importante »)."""
    proto = 0
    sp = (REPO_ROOT / "src/shared/network/ServerProtocol.h").read_text(encoding="utf-8")
    m = re.search(r"kProtocolVersion\s*=\s*(\d+)", sp)
    if m:
        proto = int(m.group(1))
    migrations = sorted(p.name for p in (REPO_ROOT / "sql/migrations").glob("*.sql"))
    formats = []
    for d in ["src/shared/world", "src/client/world", "tools/zone_builder/lib", "tools/world_gen/lib"]:
        for f in sorted((REPO_ROOT / d).rglob("*.h")) if (REPO_ROOT / d).exists() else []:
            for fm in re.finditer(r"\b(k\w*Version)\s*=\s*(\d+)", f.read_text(encoding="utf-8", errors="replace")):
                formats.append(f"{f.relative_to(REPO_ROOT).as_posix()}:{fm.group(1)}={fm.group(2)}")
    lore = ""
    lore_path = REPO_ROOT / "legacy/world-builder-html/lune-noire-data.json"
    if lore_path.exists():
        lore = json.loads(lore_path.read_text(encoding="utf-8")).get("meta", {}).get("version", "")
    return {
        "protocol_version": proto,
        "migrations": len(migrations),
        "last_migration": migrations[-1] if migrations else "",
        "formats_hash": hashlib.sha256("\n".join(formats).encode()).hexdigest(),
        "lore_version": lore,
    }


def is_important(prev_markers: dict, markers: dict, notes: list[dict]) -> list[str]:
    """Raisons d'une mise à jour importante (liste vide = correction)."""
    reasons = []
    if not prev_markers:
        return reasons
    if prev_markers.get("protocol_version") != markers["protocol_version"]:
        reasons.append("protocole réseau")
    if prev_markers.get("last_migration") != markers["last_migration"]:
        reasons.append("migration de base de données")
    if prev_markers.get("formats_hash") != markers["formats_hash"]:
        reasons.append("format binaire")
    pl, nl = prev_markers.get("lore_version", ""), markers["lore_version"]
    if pl and nl and pl.split(".")[:2] != nl.split(".")[:2]:
        reasons.append("version mineure du lore")
    if any(n["important"] for n in notes):
        reasons.append("titre [MAJ]")
    return reasons


def collect_notes(prev_commit: str, sha: str) -> list[dict]:
    """Une note par commit depuis la version précédente (titres de PR fusionnées)."""
    rng = f"{prev_commit}..{sha}" if prev_commit and run(["git", "cat-file", "-e", prev_commit], check=False,
                                                          capture=True).returncode == 0 else f"-1 {sha}"
    out = git("log", "--no-merges", "--format=%s", *rng.split())
    return [parse_commit_title(s) for s in out.splitlines() if s.strip()]


def update_journal(gh: GitHub, work: Path, entry: dict, latest: list[dict]) -> None:
    """Ajoute la version au journal du mois et réécrit les 5 dernières nouveautés."""
    gh.ensure_release(JOURNAL_TAG, "Journal des versions", "Journal automatique des versions du client (portail, launcher).")
    month = entry["date"][:7]
    jdir = work / "journal"
    idx_path = gh.download(JOURNAL_TAG, "journal-index.json", jdir)
    index = json.loads(idx_path.read_text(encoding="utf-8")) if idx_path else {"months": []}
    if month not in index["months"]:
        index["months"].append(month)
    mpath = gh.download(JOURNAL_TAG, f"journal-{month}.json", jdir)
    mdata = json.loads(mpath.read_text(encoding="utf-8")) if mpath else {"month": month, "entries": []}
    mdata["entries"] = [e for e in mdata["entries"] if e.get("build") != entry["build"]] + [entry]
    files = {
        "journal-index.json": index,
        f"journal-{month}.json": mdata,
        "journal-latest.json": {"items": latest[:5]},
    }
    out = []
    for name, data in files.items():
        p = jdir / name
        p.write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8")
        out.append(p)
    gh.upload(JOURNAL_TAG, out)


def sign(path: Path, key_pem: str) -> Path:
    """Signe un fichier (ECDSA P-256, SHA-256, DER) et vérifie la signature produite."""
    with tempfile.TemporaryDirectory() as d:
        key = Path(d) / "key.pem"
        key.write_text(key_pem, encoding="utf-8")
        os.chmod(key, 0o600)
        sig = path.with_name(path.name + ".sig")
        run(["openssl", "dgst", "-sha256", "-sign", str(key), "-out", str(sig), str(path)], capture=True)
        pub = Path(d) / "pub.pem"
        run(["openssl", "ec", "-in", str(key), "-pubout", "-out", str(pub)], capture=True)
        run(["openssl", "dgst", "-sha256", "-verify", str(pub), "-signature", str(sig), str(path)], capture=True)
    return sig


def cmd_release(args: argparse.Namespace) -> int:
    """Assemble, versionne, signe et publie une version sur le canal test."""
    key_pem = os.environ.get("LCDLLN_RELEASE_SIGNING_KEY", "")
    if "PRIVATE KEY" not in key_pem:
        print("::warning::Secret LCDLLN_RELEASE_SIGNING_KEY absent : publication ignorée (docs/LAUNCHER.md §Mise en service).")
        return 0
    gh = GitHub(args.repo)
    work = Path(tempfile.mkdtemp(prefix="lcdlln-release-"))
    state = load_state(gh, work)
    if is_same_or_older(args.sha, state.get("commit", "")):
        print(f"[publish] {args.sha[:12]} déjà publié ou antérieur à la version en ligne "
              f"({state.get('commit', '')[:12]}, build {state.get('build')}) : rien à faire.")
        return 0
    tool = Path(args.tool)
    base = base_manifest(gh, state, work)
    _, base_rows = parse_manifest(base.read_text(encoding="utf-8")) if base else ({}, [])
    store_tag = pick_store_tag(gh, state)
    layers: dict[str, list[list[str]]] = {}
    chunks = load_chunks(gh, work)
    chunk_texts = [chunks.read_text(encoding="utf-8")] if chunks else []

    # Binaires + données versionnées : artefact du job Windows « client » (absent si
    # ce job a été ignoré faute de changement → couches de la version précédente).
    artifact = Path(args.artifact) if args.artifact else None
    launcher_exe = None
    if artifact and (artifact / "lcdlln.exe").exists():
        launcher_exe = artifact / "lcdlln_launcher.exe"
        # Un launcher compilé sans la clé publique (build antérieur au secret) ne
        # vérifierait aucun canal : jamais publié. Premier passage → rien n'est publié.
        if launcher_exe.exists() and not launcher_has_key(launcher_exe, key_pem, work):
            if not state.get("launcher"):
                print("::warning::Launcher de l'artefact compilé sans la clé de signature : relancez "
                      "Build Windows sur main (Run workflow) pour publier (docs/LAUNCHER.md §8).")
                return 0
            print("::warning::Launcher de l'artefact compilé sans la clé de signature : launcher non republié.")
            launcher_exe = None
        root_files = sorted(p.relative_to(artifact).as_posix() for p in artifact.rglob("*")
                            if p.is_file() and not p.relative_to(artifact).as_posix().startswith("game/")
                            and p.name != "lcdlln_launcher.exe")
        layers["b"] = pack_layer(tool, gh, store_tag, "bin", args.sha, artifact, "", root_files, base, "b", work,
                                 CONFIG_PATHS, chunks=chunks)
        chunk_texts.append((work / f"layer-bin-{args.sha}{CHUNKS_SUFFIX}").read_text(encoding="utf-8"))
        if (artifact / "game" / "data").exists():
            layers["d"] = pack_layer(tool, gh, store_tag, "data", args.sha, artifact / "game" / "data", "game/data/",
                                     None, base, "d", work, chunks=chunks)
            chunk_texts.append((work / f"layer-data-{args.sha}{CHUNKS_SUFFIX}").read_text(encoding="utf-8"))
    elif not base_rows:
        # Cas normal tant que le job « client » est ignoré (aucun changement client) : pas d'erreur.
        print("::warning::Première publication sans artefact client : relancez Build Windows sur main "
              "(Run workflow) pour publier (docs/LAUNCHER.md §8).")
        return 0

    # Monde : couche publiée par Build Linux pour ce commit, sinon celle de la version
    # précédente ; au premier passage, la plus récente couche d'un commit ancêtre (le monde
    # n'est régénéré que lorsque son périmètre change).
    gen = gh.download(LAYERS_TAG, f"layer-gen-{args.sha}.tsv", work / "layers")
    if not gen and not any("g" in r[7] for r in base_rows):
        name = latest_ancestor_layer(gh.assets(LAYERS_TAG), args.sha)
        gen = gh.download(LAYERS_TAG, name, work / "layers") if name else None
        if gen:
            print(f"[publish] couche monde reprise de {name}")
    if gen:
        _, layers["g"] = parse_manifest(gen.read_text(encoding="utf-8"))
        gen_chunks = gh.download(LAYERS_TAG, gen.name[:-len(".tsv")] + CHUNKS_SUFFIX, work / "layers")
        if gen_chunks:
            chunk_texts.append(gen_chunks.read_text(encoding="utf-8"))
    elif not any("g" in r[7] for r in base_rows):
        raise SystemExit("[publish] aucune couche monde disponible : relancez Build Linux sur main.")

    # Version.
    now = dt.datetime.now(PARIS)
    notes = collect_notes(state.get("commit", ""), args.sha)
    markers = important_markers()
    reasons = is_important(state.get("markers", {}), markers, notes)
    version = next_version(state.get("version_parts"), now.year, now.month, bool(reasons))
    build = int(state.get("build", 0)) + 1
    vtext = format_version(version)
    vdir = work / "version"
    vdir.mkdir(exist_ok=True)
    (vdir / "version.txt").write_text(
        f"version={vtext}\nbuild={build}\ncommit={args.sha}\ndate={now.date().isoformat()}\n", encoding="utf-8")
    layers["v"] = pack_layer(tool, gh, store_tag, "version", args.sha, vdir, "", ["version.txt"], None, "v", work,
                             blocks=False)

    # Launcher : republié seulement si ses sources ont changé (binaire non reproductible).
    launcher = dict(state.get("launcher", {}))
    tree_r = run(["git", "rev-parse", f"{args.sha}:src/launcher"], check=False, capture=True)
    tree = tree_r.stdout.strip() if tree_r.returncode == 0 else "absent"
    if launcher_exe and launcher_exe.exists() and launcher.get("tree") != tree:
        ldir = work / "launcher"
        ldir.mkdir(exist_ok=True)
        shutil.copy2(launcher_exe, ldir / "lcdlln_launcher.exe")
        rows = pack_layer(tool, gh, store_tag, "launcher", args.sha, ldir, "", ["lcdlln_launcher.exe"], None, "l", work,
                          blocks=False)
        r = rows[0]
        lbuild = int(launcher.get("build", 0)) + 1
        asset = ldir / f"lcdlln_launcher-L{lbuild}.exe"
        shutil.copy2(launcher_exe, asset)
        gh.ensure_release(STATE_TAG, "Publication du client : état", "État interne de la publication (ne pas supprimer).")
        gh.upload(STATE_TAG, [asset])
        launcher = {"build": lbuild, "tree": tree, "sha256": r[2], "size": int(r[1]), "pack": r[3], "offset": int(r[4]),
                    "csize": int(r[5]), "codec": int(r[6]), "asset": asset.name}

    # Manifeste final.
    rows = merge_layers(base_rows, layers)
    base_url = f"https://github.com/{args.repo}/releases/download/"
    mtext = f"#lcdlln-manifest 1\n#base_url {base_url}\n#version {vtext}\n#build {build}\n" + "".join(
        "\t".join(r) + "\n" for r in rows)
    mname = f"manifest-{build}.tsv"
    mpath = work / mname
    mpath.write_bytes(mtext.encode("utf-8"))
    gh.upload(store_tag, [mpath])

    # Journal et actualités (5 dernières notes visibles par les joueurs).
    date = now.date().isoformat()
    player = [{"version": vtext, "date": date, "domain": n["domain"], "text": n["text"]} for n in notes if not n["internal"]]
    latest = (player + state.get("latest_notes", []))[:5]
    entry = {"version": vtext, "build": build, "date": date, "channel": "test", "commit": args.sha,
             "important_reasons": reasons,
             "notes": [{k: n[k] for k in ("domain", "text", "important", "internal", "pr")} for n in notes]}
    update_journal(gh, work, entry, latest)

    # Canal test signé + modèle conservé pour la promotion live.
    lpack = launcher.get("pack", "")
    channel = {
        "format": 1, "channel": "test", "version": vtext, "build": build, "commit": args.sha,
        "published": now.isoformat(timespec="seconds"), "manifest_url": gh.url(store_tag, mname),
        "manifest_sha256": hashlib.sha256(mtext.encode("utf-8")).hexdigest(), "manifest_size": len(mtext.encode("utf-8")),
        "launcher_build": launcher.get("build", 0), "launcher_sha256": launcher.get("sha256", ""),
        "launcher_size": launcher.get("size", 0), "launcher_pack_url": base_url + lpack if lpack else "",
        "launcher_offset": launcher.get("offset", 0), "launcher_csize": launcher.get("csize", 0),
        "launcher_codec": launcher.get("codec", 0), "status_url": args.status_url, "news_url": args.news_url, "news": latest,
    }
    cdir = work / "channel"
    cdir.mkdir(exist_ok=True)
    template = cdir / f"channel-build-{build}.json"
    template.write_text(json.dumps(channel, indent=2, ensure_ascii=False), encoding="utf-8")
    ctext = cdir / "channel.txt"
    ctext.write_text(serialize_channel(channel), encoding="utf-8")
    sig = sign(ctext, key_pem)
    gh.ensure_release("channel-test", "Canal test", "Canal test du launcher (réservé à l'équipe).")
    gh.upload("channel-test", [ctext, sig])

    builds = state.get("builds", {})
    builds[str(build)] = {"version": vtext, "commit": args.sha, "date": date, "template": template.name,
                          "launcher_asset": launcher.get("asset", "")}
    gh.ensure_release(STATE_TAG, "Publication du client : état", "État interne de la publication (ne pas supprimer).")
    gh.upload(STATE_TAG, [template])
    state.update({
        "format": 1, "build": build, "version": vtext, "version_parts": {
            "year": version[0], "month": version[1], "major": version[2], "minor": version[3]},
        "commit": args.sha, "date": date, "store_tag": store_tag, "manifest": {"tag": store_tag, "name": mname},
        "markers": markers, "launcher": launcher, "latest_notes": latest,
        "builds": {k: builds[k] for k in sorted(builds, key=int)[-40:]},
    })
    # Index cumulatif des blocs (avant l'état : un état publié ne référence jamais un index absent).
    if len(chunk_texts) > (1 if chunks else 0):
        cpath = work / CHUNKS_NAME
        cpath.write_text(merge_chunk_indexes(chunk_texts), encoding="utf-8")
        gh.upload(STATE_TAG, [cpath])
    save_state(gh, work, state)
    why = ", ".join(reasons) if reasons else "correction"
    print(f"[publish] version {vtext} (build {build}, {why}) publiée sur le canal test : {len(rows)} fichiers")
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as s:
            s.write(f"### Version {vtext} (build {build}) publiée sur le canal test\n\nType : {why}\n\n")
            for n in notes:
                s.write(f"- {'**[MAJ]** ' if n['important'] else ''}{n['domain']} : {n['text']}\n")
    return 0


def cmd_promote(args: argparse.Namespace) -> int:
    """Promeut une version du canal test vers le canal live (sans recompilation)."""
    key_pem = os.environ.get("LCDLLN_RELEASE_SIGNING_KEY", "")
    if "PRIVATE KEY" not in key_pem:
        raise SystemExit("Secret LCDLLN_RELEASE_SIGNING_KEY absent : promotion impossible.")
    gh = GitHub(args.repo)
    work = Path(tempfile.mkdtemp(prefix="lcdlln-promote-"))
    state = load_state(gh, work)
    build = str(state.get("build")) if args.build in ("", "latest") else str(int(args.build))
    record = state.get("builds", {}).get(build)
    if not record:
        raise SystemExit(f"Build {build} inconnu (builds conservés : {', '.join(state.get('builds', {}))}).")
    tpl = gh.download(STATE_TAG, record["template"], work)
    if not tpl:
        raise SystemExit("Modèle de canal introuvable.")
    channel = json.loads(tpl.read_text(encoding="utf-8"))
    channel["channel"] = "live"
    channel["published"] = dt.datetime.now(PARIS).isoformat(timespec="seconds")
    ctext = work / "channel.txt"
    ctext.write_text(serialize_channel(channel), encoding="utf-8")
    sig = sign(ctext, key_pem)
    gh.ensure_release("channel-live", "Les Chroniques de la Lune Noire",
                      "Téléchargez lcdlln_launcher.exe : il installe puis met à jour le jeu.")
    uploads = [ctext, sig]
    # Launcher de premier téléchargement (lien du portail) : celui publié avec ce build.
    asset = record.get("launcher_asset") or state.get("launcher", {}).get("asset", "")
    if asset:
        exe = gh.download(STATE_TAG, asset, work / "launcher")
        if exe:
            fixed = work / "lcdlln_launcher.exe"
            shutil.copy2(exe, fixed)
            uploads.append(fixed)
    gh.upload("channel-live", uploads)
    # Journal : la version est marquée « live ».
    month = record.get("date", "")[:7] or channel.get("published", "")[:7]
    jdir = work / "journal"
    mpath = gh.download(JOURNAL_TAG, f"journal-{month}.json", jdir)
    if mpath:
        data = json.loads(mpath.read_text(encoding="utf-8"))
        for e in data.get("entries", []):
            if str(e.get("build")) == build:
                e["channel"] = "live"
        mpath.write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8")
        gh.upload(JOURNAL_TAG, [mpath])
    state["live_build"] = int(build)
    save_state(gh, work, state)
    print(f"[publish] version {record['version']} (build {build}) publiée sur le canal live")
    return 0


#: Workflows qui publient des paquets ou lisent l'index des blocs : `prune` ne tourne pas en même temps.
PUBLISH_WORKFLOWS = ["build-linux.yml", "release-client.yml", "release-live.yml"]


def busy_publishers(repo: str) -> list[str]:
    """Runs de publication en cours ou en attente sur main (hors run courant)."""
    own = os.environ.get("GITHUB_RUN_ID", "")
    busy = []
    for wf in PUBLISH_WORKFLOWS:
        for status in ("in_progress", "queued", "waiting", "pending", "requested"):
            r = run(["gh", "api", f"repos/{repo}/actions/workflows/{wf}/runs?status={status}&branch=main&per_page=50",
                     "--jq", ".workflow_runs[] | [.id, .name] | @tsv"], check=False, capture=True)
            if r.returncode != 0:
                raise SystemExit(f"[prune] état des runs {wf} illisible : arrêt par prudence.")
            for line in r.stdout.splitlines():
                rid, _, name = line.partition("\t")
                if rid and rid != own:
                    busy.append(f"{name} (run {rid}, {status})")
    return busy


def release_assets(repo: str, tag: str) -> dict[str, int]:
    """Fichiers d'une release → taille en octets (liste paginée, sans limite de nombre)."""
    rid = run(["gh", "api", f"repos/{repo}/releases/tags/{tag}", "--jq", ".id"], capture=True).stdout.strip()
    out = run(["gh", "api", "--paginate", f"repos/{repo}/releases/{rid}/assets?per_page=100",
               "--jq", ".[] | [.name, .size] | @tsv"], capture=True).stdout
    sizes = {}
    for line in out.splitlines():
        name, _, size = line.partition("\t")
        if name:
            sizes[name] = int(size)
    return sizes


def fetch_range(url: str, start: int, end: int) -> bytes:
    """Octets [start, end) d'un fichier de release public (requête HTTP Range, 3 essais)."""
    import urllib.request

    last = ""
    for attempt in range(3):
        try:
            req = urllib.request.Request(url, headers={"Range": f"bytes={start}-{end - 1}",
                                                       "User-Agent": "lcdlln-prune"})
            with urllib.request.urlopen(req, timeout=120) as resp:
                data = resp.read()
                if resp.status == 206 and len(data) == end - start:
                    return data
                last = f"réponse {resp.status}, {len(data)} octets au lieu de {end - start}"
        except OSError as e:  # URLError, timeout, coupure
            last = str(e)
    raise SystemExit(f"[prune] lecture impossible de {url} [{start}, {end}) : {last}")


def recipe_blocks(base_url: str, recipes: set[tuple[str, int, int]]) -> dict[tuple[str, int, int], list[list[str]]]:
    """Lit les recettes de blocs (stockées sans compression dans les paquets) par lectures groupées.

    \\param recipes Ensemble (paquet, position, taille) des recettes à lire.
    """
    by_pack: dict[str, list[tuple[int, int]]] = {}
    for pack, off, size in recipes:
        by_pack.setdefault(pack, []).append((off, size))
    out: dict[tuple[str, int, int], list[list[str]]] = {}
    for pack, items in sorted(by_pack.items()):
        for start, end in merge_spans(items, 1 << 20, 64 << 20):
            data = fetch_range(base_url + pack, start, end)
            for off, size in items:
                if start <= off and off + size <= end:
                    text = data[off - start:off - start + size].decode("utf-8")
                    try:
                        out[(pack, off, size)] = parse_recipe_blocks(text)
                    except ValueError as e:
                        raise SystemExit(f"[prune] recette illisible ({pack} @ {off}) : {e}")
    return out


def manifest_refs(rows: list[list[str]], recipes: dict[tuple[str, int, int], list[list[str]]]) -> set[str]:
    """Paquets nécessaires à un manifeste : ses objets et, pour les entrées `k`, les blocs de leurs recettes."""
    packs = set()
    for r in rows:
        packs.add(r[3])
        if "k" in r[7]:
            packs.update(b[2] for b in recipes[(r[3], int(r[4]), int(r[5]))])
    return packs


def recipe_keys(rows: list[list[str]]) -> set[tuple[str, int, int]]:
    return {(r[3], int(r[4]), int(r[5])) for r in rows if "k" in r[7]}


def cmd_prune(args: argparse.Namespace) -> int:
    """Supprime les paquets que plus aucune version conservée n'utilise (déclenchement manuel).

    Conservés : builds des canaux test et live + `--keep` builds précédents (retour arrière
    possible par promote), couches monde encore utilisables et couches pas encore publiées.
    Sans `--apply`, n'affiche que le bilan. L'index des blocs et l'état sont réécrits avant
    toute suppression : une publication ultérieure ne référence jamais un paquet supprimé.
    """
    gh = GitHub(args.repo)
    work = Path(tempfile.mkdtemp(prefix="lcdlln-prune-"))
    busy = busy_publishers(args.repo)
    if busy:
        raise SystemExit("[prune] publication en cours, relancez plus tard : " + "; ".join(busy))
    state = load_state(gh, work)
    if not state.get("build"):
        raise SystemExit("[prune] aucune version publiée.")
    base_url = f"https://github.com/{args.repo}/releases/download/"
    records = state.get("builds", {})
    older = sorted(int(b) for b in records if int(b) < int(state["build"]))
    if args.keep > len(older) and older and older[0] > 1:
        # L'état ne garde que les 40 derniers builds : au-delà, les plus anciens sont déjà sans trace.
        raise SystemExit(f"[prune] keep={args.keep} dépasse l'historique conservé ({len(older)} build(s) "
                         f"précédent(s), depuis le build {older[0]}) : choisissez au plus {len(older)}.")
    keep = kept_builds([int(b) for b in records], int(state["build"]), int(state.get("live_build", 0)), args.keep)
    missing = [b for b in keep if str(b) not in records]
    if missing:
        raise SystemExit(f"[prune] builds conservés sans trace dans l'état : {missing} — arrêt.")

    # 1. Manifestes et launchers des builds conservés.
    manifests: dict[int, list[list[str]]] = {}
    kept_packs: set[str] = set()
    for b in sorted(keep):
        tpl = gh.download(STATE_TAG, records[str(b)]["template"], work / "templates")
        if not tpl:
            raise SystemExit(f"[prune] modèle de canal du build {b} introuvable — arrêt.")
        channel = json.loads(tpl.read_text(encoding="utf-8"))
        tag, name = channel["manifest_url"][len(base_url):].split("/", 1)
        m = gh.download(tag, name, work / "manifests")
        if not m:
            raise SystemExit(f"[prune] manifeste du build {b} introuvable — arrêt.")
        manifests[b] = parse_manifest(m.read_text(encoding="utf-8"))[1]
        if channel.get("launcher_pack_url", "").startswith(base_url):
            kept_packs.add(channel["launcher_pack_url"][len(base_url):])
    if state.get("launcher", {}).get("pack"):
        kept_packs.add(state["launcher"]["pack"])

    # 2. Couches monde : celles d'un commit pas encore publié sont toujours conservées.
    layers: dict[str, list[list[str]]] = {}
    for name in gh.assets(LAYERS_TAG):
        if re.fullmatch(r"layer-gen-[0-9a-f]{40}\.tsv", name):
            p = gh.download(LAYERS_TAG, name, work / "layers")
            if not p:
                raise SystemExit(f"[prune] couche {name} illisible — arrêt.")
            layers[name] = parse_manifest(p.read_text(encoding="utf-8"))[1]

    keys: set[tuple[str, int, int]] = set()
    for rows in list(manifests.values()) + list(layers.values()):
        keys |= recipe_keys(rows)
    print(f"[prune] lecture de {len(keys)} recette(s) de blocs…")
    recipes = recipe_blocks(base_url, keys)
    for rows in manifests.values():
        kept_packs |= manifest_refs(rows, recipes)
    published = state.get("commit", "")
    kept_layers, dropped_layers = [], []
    for name, rows in sorted(layers.items()):
        refs = manifest_refs(rows, recipes)
        if not is_same_or_older(name[len("layer-gen-"):-4], published):
            kept_packs |= refs
            kept_layers.append(name)
    for name, rows in sorted(layers.items()):
        if name in kept_layers:
            continue
        (kept_layers if manifest_refs(rows, recipes) <= kept_packs else dropped_layers).append(name)

    # 3. Inventaire du stockage.
    tags = [t for t in run(["gh", "api", "--paginate", f"repos/{args.repo}/releases?per_page=100",
                            "--jq", ".[].tag_name"], capture=True).stdout.split() if t.startswith(STORE_PREFIX)]
    packs: dict[str, int] = {}
    old_manifests: list[tuple[str, str]] = []
    for tag in tags:
        for name, size in release_assets(args.repo, tag).items():
            if name.endswith(".pack"):
                packs[f"{tag}/{name}"] = size
            mm = re.fullmatch(r"manifest-(\d+)\.tsv", name)
            if mm and int(mm.group(1)) not in keep:
                old_manifests.append((tag, name))
    absent = sorted(kept_packs - set(packs))
    if absent:
        print(f"::warning::Paquets référencés mais absents du stockage : {', '.join(absent[:5])}")
    drop_packs = sorted(set(packs) - kept_packs)
    state_assets = gh.assets(STATE_TAG)
    kept_templates = {records[str(b)]["template"] for b in keep}
    kept_launchers = {records[str(b)].get("launcher_asset", "") for b in keep} | {state.get("launcher", {}).get("asset", "")}
    drop_state = sorted(a for a in state_assets
                        if (re.fullmatch(r"channel-build-\d+\.json", a) and a not in kept_templates)
                        or (re.fullmatch(r"lcdlln_launcher-L\d+\.exe", a) and a not in kept_launchers))

    gb = 1e9
    freed = sum(packs[p] for p in drop_packs)
    kept_size = sum(packs.get(p, 0) for p in kept_packs)
    report = [
        f"Builds conservés : {', '.join(str(b) for b in sorted(keep))} (test {state['build']}, "
        f"live {state.get('live_build', '-')}, {min(args.keep, len(older))} précédent(s))",
        f"Paquets conservés : {len(kept_packs & set(packs))} ({kept_size / gb:.2f} Go)",
        f"Paquets supprimés : {len(drop_packs)} ({freed / gb:.2f} Go)",
        f"Couches monde : {len(kept_layers)} conservée(s), {len(dropped_layers)} supprimée(s)",
        f"Manifestes supprimés : {len(old_manifests)} ; fichiers d'état supprimés : {len(drop_state)}",
    ]
    for line in report:
        print(f"[prune] {line}")
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as s:
            s.write(f"### Nettoyage du stockage{'' if args.apply else ' (simulation)'}\n\n")
            s.write("".join(f"- {line}\n" for line in report) + "\n")
    if not args.apply:
        print("[prune] simulation : rien n'a été supprimé (relancer avec « apply » coché).")
        return 0

    # 4. Index des blocs et état d'abord (jamais de référence vers un paquet supprimé)…
    if busy_publishers(args.repo):
        raise SystemExit("[prune] une publication a démarré pendant l'analyse : rien n'a été supprimé, relancez.")
    fresh = []
    for key in sorted(recipes):
        if all(b[2] in kept_packs for b in recipes[key]):
            fresh.extend(recipes[key])
    chunks = load_chunks(gh, work)
    cpath = work / CHUNKS_NAME
    cpath.write_text(filter_chunk_index(chunks.read_text(encoding="utf-8") if chunks else "", kept_packs, fresh),
                     encoding="utf-8")
    gh.upload(STATE_TAG, [cpath])
    state["builds"] = {k: v for k, v in records.items() if int(k) in keep}
    save_state(gh, work, state)

    # 5. …puis suppressions : couches, modèles, manifestes, paquets.
    def delete(tag: str, name: str) -> None:
        run(["gh", "release", "delete-asset", tag, name, "-R", args.repo, "-y"])

    layer_assets = set(gh.assets(LAYERS_TAG))
    for name in dropped_layers:
        delete(LAYERS_TAG, name)
        if name[:-4] + CHUNKS_SUFFIX in layer_assets:
            delete(LAYERS_TAG, name[:-4] + CHUNKS_SUFFIX)
    for name in drop_state:
        delete(STATE_TAG, name)
    for tag, name in old_manifests:
        delete(tag, name)
    for p in drop_packs:
        tag, name = p.split("/", 1)
        delete(tag, name)
    print(f"[prune] terminé : {freed / gb:.2f} Go libérés.")
    return 0


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    repo = os.environ.get("GITHUB_REPOSITORY", "tips-of-mine/LCDLLN-test")

    pl = sub.add_parser("layer", help="publie la couche monde (Build Linux)")
    pl.add_argument("--sha", required=True)
    pl.add_argument("--tool", required=True, help="chemin de lcdlln_release")
    pl.add_argument("--repo", default=repo)
    pl.add_argument("--repack", action="store_true",
                    help="recompresse tout le monde (aucune reprise des objets publiés)")

    pa = sub.add_parser("layer-alias", help="reprend la couche monde d'un commit au monde identique (cache)")
    pa.add_argument("--sha", required=True, help="commit courant")
    pa.add_argument("--source", required=True, help="commit qui a généré ce monde")
    pa.add_argument("--repo", default=repo)

    pr = sub.add_parser("release", help="publie une version sur le canal test")
    pr.add_argument("--sha", required=True)
    pr.add_argument("--tool", required=True)
    pr.add_argument("--artifact", default="", help="dossier de l'artefact windows-client-<sha>")
    pr.add_argument("--status-url", default="")
    pr.add_argument("--news-url", default="", help="actualités du portail (#lcdlln-news 1) ; vide = onglet absent")
    pr.add_argument("--summary", default=os.environ.get("GITHUB_STEP_SUMMARY", ""))
    pr.add_argument("--repo", default=repo)

    pp = sub.add_parser("promote", help="promeut une version test vers le canal live")
    pp.add_argument("--build", default="latest")
    pp.add_argument("--repo", default=repo)

    pn = sub.add_parser("prune", help="supprime les paquets que plus aucune version conservée n'utilise")
    pn.add_argument("--keep", type=int, default=3, help="builds conservés en plus des canaux test et live")
    pn.add_argument("--apply", action="store_true", help="supprime réellement (sinon simulation)")
    pn.add_argument("--summary", default=os.environ.get("GITHUB_STEP_SUMMARY", ""))
    pn.add_argument("--repo", default=repo)

    pt = sub.add_parser("check-title", help="contrôle un titre de PR")
    pt.add_argument("title")

    sub.add_parser("selftest", help="tests des fonctions pures")

    args = p.parse_args()
    if args.cmd == "layer":
        return cmd_layer(args)
    if args.cmd == "layer-alias":
        return cmd_layer_alias(args)
    if args.cmd == "release":
        return cmd_release(args)
    if args.cmd == "promote":
        return cmd_promote(args)
    if args.cmd == "prune":
        return cmd_prune(args)
    if args.cmd == "check-title":
        if title_is_valid(args.title):
            print("Titre conforme.")
            return 0
        print("::error::Titre de PR non conforme. Format : « [MAJ] Domaine : description » ([MAJ] facultatif).\n"
              f"Domaines visibles des joueurs : {', '.join(PLAYER_DOMAINS)}.\n"
              f"Domaines internes : {', '.join(INTERNAL_DOMAINS)}.")
        return 1
    return selftest()


if __name__ == "__main__":
    sys.exit(main())
