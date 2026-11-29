#!/usr/bin/env bash
# CI par périmètre (LAUNCHER.6, docs/CI.md) — détecte ce que touche un push ou une PR.
#
# Écrit dans $GITHUB_OUTPUT (valeurs true/false) :
#   build   : quelque chose à compiler (faux si seuls docs, lore HTML, portail, tickets… changent)
#   common  : socle partagé (src/shared, CMake, vcpkg, workflows de build) → toutes les cibles
#   client  : jeu Windows (client, launcher, shaders, données du jeu)
#   editor  : éditeur de monde + constructeur de carte
#   server  : serveur (masterd/shardd), SQL, déploiement Docker
#   world   : entrées du générateur de monde (world_gen, zone_builder, masters, gabarits)
#   data    : données du jeu (game/data)
#
# Entrées (environnement) : EVENT_NAME, BASE_SHA (PR), BEFORE_SHA (push), HEAD_SHA.
# Tout est vrai pour workflow_dispatch, une nouvelle branche ou un historique illisible :
# en cas de doute on reconstruit tout (jamais de build manquant).
set -euo pipefail

out="${GITHUB_OUTPUT:-/dev/stdout}"
all_true() {
  for k in build common client editor server world data; do echo "$k=true" >> "$out"; done
  echo "[detect] reconstruction complète ($1)"
  exit 0
}

case "${EVENT_NAME:-}" in
  pull_request) range_base="${BASE_SHA:-}" ;;
  push) range_base="${BEFORE_SHA:-}" ;;
  *) all_true "événement ${EVENT_NAME:-inconnu}" ;;
esac
if [ -z "$range_base" ] || [ "$range_base" = "0000000000000000000000000000000000000000" ]; then
  all_true "pas de commit de référence"
fi
if ! git cat-file -e "$range_base^{commit}" 2>/dev/null; then
  all_true "commit de référence absent de l'historique"
fi
if [ "${EVENT_NAME}" = "pull_request" ]; then
  base=$(git merge-base "$range_base" "${HEAD_SHA}" 2>/dev/null || echo "$range_base")
else
  base="$range_base"
fi
files=$(git diff --name-only "$base" "${HEAD_SHA}")
echo "[detect] $(printf '%s\n' "$files" | grep -c . || true) fichier(s) modifié(s) depuis ${base:0:12}"

# match <regex> : vrai si au moins un fichier modifié correspond.
match() { printf '%s\n' "$files" | grep -Eq "$1"; }

ignored='^(docs/|tickets/|web-portal/|legacy/|tools/lore/|\.github/ISSUE_TEMPLATE/)|\.md$|^LICENSE|^\.gitattributes$'
build=false
if printf '%s\n' "$files" | grep -Ev "$ignored" | grep -Ev '^\.github/workflows/(lore-city-services|assets-trees|decor-assets|audio-gen|skill-icons|graphify|trivy|pr-title|release-client|release-live)\.yml$' | grep -q .; then
  build=true
fi
common=false;  match '^(CMakeLists\.txt|CMakePresets\.json|vcpkg\.json|cmake/|external/|src/shared/|src/CMakeLists\.txt|\.github/workflows/build-(linux|windows)\.yml|\.github/scripts/)' && common=true
client=false;  match '^(src/client/|src/launcher/|game/data/|tools/compile_game_shaders\.ps1|config\.json|config/)' && client=true
editor=false;  match '^(src/world_editor/|src/client/|tools/zone_builder/|tools/world_gen/)' && editor=true
server=false;  match '^(src/masterd/|src/shardd/|sql/|deploy/|scripts/|config/|config\.json|tools/(migration_checksum|hlod_builder|gen_terrain_placeholders|load_tester|impostor_builder|release)/)' && server=true
world=false;   match '^(tools/world_gen/|tools/zone_builder/|src/shared/world/|src/shared/core/|src/shared/routine/|src/shared/platform/|src/client/world/terrain/|game/data/world/|game/data/buildings/|game/data/meshes/props/|game/data/zones/|game/data/instances/)' && world=true
data=false;    match '^game/data/' && data=true
if [ "$common" = true ]; then client=true; editor=true; server=true; fi

for k in build common client editor server world data; do
  v="${!k}"
  echo "$k=$v" >> "$out"
  echo "[detect] $k=$v"
done
