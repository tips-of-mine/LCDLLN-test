#!/usr/bin/env bash
# Empreinte des entrées du générateur de monde (docs/CI.md §3, « Monde en cache »).
#
# Le générateur est déterministe : deux commits dont les entrées sont identiques
# produisent exactement le même monde. L'empreinte couvre :
#  - le CODE réellement compilé dans lcdlln_world_gen : sources et en-têtes relevés
#    par le compilateur (`ninja -t deps` sur les objets de la cible), donc complet
#    par construction (un en-tête ajouté plus tard est pris en compte de lui-même) ;
#  - les OPTIONS de compilation (`ninja -t commands`) et la version du compilateur ;
#  - les DONNÉES : tous les fichiers suivis de game/data, sauf les dossiers que le
#    générateur ne lit jamais (DENY, ci-dessous), plus tout fichier cité par un
#    world_master.json (imports : quêtes, zones, modèles…), même dans DENY.
# Garde-fou : si le code du générateur cite un dossier de DENY, l'empreinte échoue
# (il faut alors retirer ce dossier de DENY).
#
# Usage : world-key.sh <dossier de build Ninja où lcdlln_world_gen est compilé>
# Sortie : 40 caractères hexadécimaux sur la sortie standard.
set -euo pipefail

BUILD="${1:?usage : world-key.sh <dossier de build Ninja>}"
ROOT="$(git rev-parse --show-toplevel)"
BUILD_ABS="$(realpath -m "$BUILD")"
TARGET=lcdlln_world_gen

# Dossiers de game/data jamais lus par le générateur (vérifié par le garde-fou).
DENY='icons|shaders|ui|localization|email|fonts|themes|hud|animations|particles|editor|world_editor|logs|placeholders|persistence|auction|crafting|textures|gameplay|configuration|skills|settings|lights|collision|fx|assets|gathering|creatures|loot|weather'

# 1) Commandes de compilation de la cible et objets produits.
CMDS=$(ninja -C "$BUILD" -t commands "$TARGET" | grep -E ' -c ' || true)
[ -n "$CMDS" ] || { echo "world-key : aucune commande de compilation pour $TARGET (cible compilée ?)" >&2; exit 1; }
mapfile -t OBJS < <(printf '%s\n' "$CMDS" | grep -oE ' -o [^ ]+' | awk '{print $2}' | sort -u)

# 2) Fichiers du code : sources + en-têtes relevés par le compilateur.
DEPS=$(ninja -C "$BUILD" -t deps "${OBJS[@]}")
NOBJ=$(printf '%s\n' "$DEPS" | grep -cE '^[^ ].*: #deps [0-9]+' || true)
[ "$NOBJ" -eq "${#OBJS[@]}" ] || { echo "world-key : dépendances absentes ($NOBJ/${#OBJS[@]} objets) : compiler $TARGET d'abord" >&2; exit 1; }
mapfile -t CODE < <(printf '%s\n' "$DEPS" | awk '/^ /{print $1}' | while read -r f; do
  r=$(realpath -m "$f")
  case "$r" in "$ROOT"/*) echo "${r#"$ROOT"/}" ;; esac
done | sort -u)

# Garde-fou : le code du projet (fichiers suivis ; pas les bibliothèques tierces du
# dossier de build, comme spdlog) ne doit citer aucun dossier exclu des données.
mapfile -t OWN < <(cd "$ROOT" && git ls-files -- "${CODE[@]}")
BAD=$(cd "$ROOT" && [ "${#OWN[@]}" -gt 0 ] && grep -lE "\"($DENY)/" "${OWN[@]}" 2>/dev/null || true)
if [ -n "$BAD" ]; then
  echo "world-key : le générateur cite un dossier exclu de l'empreinte (DENY) dans :" >&2
  printf '  %s\n' $BAD >&2
  exit 1
fi

# 3) Données : game/data suivi hors DENY, plus les imports cités par les world_master.
mapfile -t DATA < <(cd "$ROOT" && {
  git ls-files game/data | grep -vE "^game/data/($DENY)/"
  grep -ohE '"[A-Za-z0-9_][A-Za-z0-9_./-]*\.[A-Za-z0-9]+"' game/data/world/*/world_master.json 2>/dev/null \
    | tr -d '"' | while read -r p; do git ls-files --error-unmatch "game/data/$p" 2>/dev/null || true; done
} | sort -u)

# Empreinte d'un fichier : objet git s'il est suivi et inchangé, sinon son contenu
# (en-têtes générés et dépendances vcpkg du dossier de build).
fingerprint() {
  local f
  for f in "$@"; do
    printf '%s %s\n' "$f" "$(sha256sum "$ROOT/$f" | cut -c1-64)"
  done
}

{
  echo "world-key 2"
  "${CXX:-g++}" --version | head -1
  printf '%s\n' "$CMDS" | sed "s#$BUILD_ABS#<build>#g; s#$ROOT#<src>#g"
  (cd "$ROOT" && git ls-files -s -- "${CODE[@]}" "${DATA[@]}")
  # Fichiers du code hors dépôt suivi (générés, vcpkg) : par contenu.
  mapfile -t UNTRACKED < <(cd "$ROOT" && comm -23 <(printf '%s\n' "${CODE[@]}") <(git ls-files -- "${CODE[@]}" | sort -u))
  [ "${#UNTRACKED[@]}" -eq 0 ] || fingerprint "${UNTRACKED[@]}"
} | sha256sum | cut -c1-40
