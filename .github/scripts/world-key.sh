#!/usr/bin/env bash
# Empreinte des entrées du générateur de monde (docs/CI.md §3, « Monde en cache »).
#
# Le générateur est déterministe : deux commits dont les entrées sont identiques
# produisent exactement le même monde. L'empreinte couvre, au commit courant :
#  - les sources du générateur et tout ce qu'il compile (tools/world_gen,
#    tools/zone_builder, src/shared/{world,core,routine,platform},
#    src/client/world/terrain) ;
#  - les données qu'il lit (game/data/{world,buildings,meshes/props,zones,instances},
#    fichiers suivis seulement : les sorties générées ne sont pas versionnées) ;
#  - la version du compilateur (une mise à jour de l'image du runner régénère une fois).
# Prudente par construction : un dossier entier compte dès qu'un de ses fichiers
# peut être lu. Toute nouvelle entrée du générateur doit être ajoutée ici ET au
# périmètre `world` de detect-changes.sh.
#
# Sortie : 40 caractères hexadécimaux sur la sortie standard.
set -euo pipefail

PATHS=(
  tools/world_gen tools/zone_builder
  src/shared/world src/shared/core src/shared/routine src/shared/platform
  src/client/world/terrain
  game/data/world game/data/buildings game/data/meshes/props game/data/zones game/data/instances
)

{
  echo "world-key 1"
  "${CXX:-g++}" --version | head -1
  git ls-tree -r HEAD -- "${PATHS[@]}"
} | sha256sum | cut -c1-40
