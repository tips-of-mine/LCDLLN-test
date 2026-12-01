# CI GitHub Actions — compilation par périmètre

Optimisations décidées le 28/11/2026 (lots LAUNCHER.1 à LAUNCHER.9). Constat de
départ : 2 à 5 h par build, causées surtout par un paquet client de 22 Go
(51 Go décompressés) envoyé à chaque push, la régénération du monde sous Windows,
l'absence de cache de compilation et de cache vcpkg sous Linux.

## 1. Workflows

| Workflow | Déclenchement | Rôle |
|---|---|---|
| `build-linux.yml` | push main/develop, PR, manuel | Compilation + ctest, génération du monde, bundle Docker, couche monde du launcher (push main) — contrôle requis `build-linux` |
| `build-windows.yml` | push main/develop, PR, manuel | Jobs client (jeu + launcher), éditeur, serveur ; agrégateur — contrôle requis `build-windows` |
| `release-client.yml` | fin de Build Linux et Build Windows sur push main, manuel | Publication canal test (docs/LAUNCHER.md) |
| `release-live.yml` | manuel | Promotion vers le canal live |
| `release-prune.yml` | manuel | Nettoyage du stockage du launcher (simulation par défaut, docs/LAUNCHER.md §4.6) |
| `pr-title.yml` | PR | Titre structuré (docs/VERSIONING.md) |
| `trivy.yml` | push, PR, hebdomadaire | Analyse de sécurité |
| Autres (`lore-city-services`, `assets-trees`, `decor-assets`, `audio-gen`, `skill-icons`, `graphify`) | inchangés (déjà filtrés par chemins) | |

## 2. Détection du périmètre

`.github/scripts/detect-changes.sh` compare le commit au précédent (push) ou à la
base de la PR, et produit :

| Indicateur | Fichiers |
|---|---|
| `build` | tout sauf `docs/`, `*.md`, `tickets/`, `web-portal/`, `legacy/`, `tools/lore/` et les workflows non liés au build |
| `common` | `src/shared/`, CMake, `CMakePresets.json`, `vcpkg.json`, `cmake/`, `external/`, workflows de build, `.github/scripts/` → client + éditeur + serveur |
| `client` | `src/client/`, `src/launcher/`, `game/data/`, `config.json`, `config/`, compilation des shaders |
| `editor` | `src/world_editor/`, `src/client/`, `tools/zone_builder/`, `tools/world_gen/` |
| `server` | `src/masterd/`, `src/shardd/`, `sql/`, `deploy/`, `scripts/`, `config*`, outils serveur, `tools/release/` |
| `world` | `tools/world_gen/`, `tools/zone_builder/`, `src/shared/{world,core,routine,platform}/`, `src/client/world/terrain/`, `game/data/{world,buildings,meshes/props,zones,instances}/` |
| `data` | `game/data/` |

En cas de doute (déclenchement manuel, nouvelle branche, historique illisible) :
tout est reconstruit.

Conséquences :

| Changement | Linux | Windows |
|---|---|---|
| Docs, portail, lore HTML | rien (vert immédiat) | rien |
| Lore → `world_master.json` | générateur seul (≈ 40 fichiers, sans moteur) + génération + contrôles | client (données) |
| Client seul | compilation (ccache) + ctest | client + éditeur |
| Serveur seul | compilation + ctest + monde (en cache) + bundle | serveur |
| `src/shared/` | tout | tout |
| Push sur main | compilation + monde (en cache si ses entrées n'ont pas changé) + bundle + couche monde | selon périmètre |

Une modification de `src/shared/core/Log.h` (incluse par 552 fichiers) recompile
toujours presque tout : le découpage d'`engine_core` a été refusé (décision Q10).

## 3. Caches

- **vcpkg** : épinglé sur le même commit sous Linux et Windows
  (`VCPKG_COMMIT`) ; archives binaires en cache (Linux : nouveau ; Windows : clé
  incluant le commit).
- **ccache** (Linux) et **sccache** (Windows, un cache par job, 1,5 Go) : seuls les
  fichiers dont la source ou un en-tête inclus change sont recompilés.
- Windows passe du générateur Visual Studio au preset **`windows-ninja-release`**
  (Ninja + MSVC, condition de sccache). Avec sccache, la CMake compile en `/Z7`
  au lieu de `/Zi` (le `.pdb` final reste produit par le linker).
- Cache GitHub : 10 Go gratuits par dépôt, éviction des entrées les moins
  récemment utilisées ; les 22 Go du monde ne peuvent pas y tenir (d'où la couche
  monde du launcher, dédupliquée par empreinte).
- **Monde en cache** : le générateur est déterministe, ses sorties ne dépendent
  que de ses entrées. `.github/scripts/world-key.sh` calcule leur empreinte :
  - le code réellement compilé dans `lcdlln_world_gen` (sources et en-têtes relevés
    par le compilateur, `ninja -t deps`), ses options de compilation et la version
    du compilateur ;
  - les données : tout `game/data` suivi, sauf les dossiers que le générateur ne
    lit jamais (`DENY` : icônes, interface, sons d'interface, traductions…), plus
    tout fichier cité par un `world_master.json`. Si le code du générateur cite un
    dossier de `DENY`, le calcul échoue (garde-fou).

  Si un monde de même empreinte a déjà été généré sur main :
  - Build Linux restaure ses sorties (mêmes exclusions que le bundle Docker :
    rasters de terrain et instances des cellules, réservés au client ; ≈ 1,5 Go au
    lieu de 9,4 Go, le cache GitHub étant limité à 10 Go par dépôt) au lieu de les
    régénérer (≈ 2 h 30 de gagnées) ;
  - `publish.py layer-alias` reprend la couche monde du launcher du commit qui
    l'a générée (aucun objet recompressé ni republié, ≈ 30 min de gagnées).

  Le cache n'est écrit que sur main, après la publication de la couche monde :
  un monde en cache a toujours sa couche publiée, et les PR n'évincent pas les
  caches de main. Sur une PR ou develop, le cache de main est lu. Pour forcer une
  régénération : *Actions → Build Linux → Run workflow*, case « regen_world » (ou
  « repack_world », qui recompresse en plus toute la couche monde du launcher,
  docs/LAUNCHER.md §4.4) ; le
  monde régénéré est enregistré sous une entrée plus récente, qui remplace
  l'ancienne (la restauration prend la plus récente de l'empreinte).
  Un nouveau dossier de données lu par le générateur doit être retiré de `DENY`
  dans `world-key.sh` (le garde-fou le signale s'il est cité dans le code).

## 4. Contrôles requis (protection de main)

`build-linux` et `build-windows` rendent **toujours** un statut : le job
`build-linux` s'exécute à chaque fois (étapes conditionnelles), l'agrégateur
`build-windows` est vert si chaque job a réussi ou a été ignoré faute de
changement. Les noms ne doivent pas changer.

Une PR `develop → main` n'est pas recompilée (son commit a déjà été compilé par le
push sur develop, décision N11). Sur une PR, un nouveau push annule le build en cours.

## 5. Ce qui n'a pas été fait (et pourquoi)

- **Option `LCDLLN_BUILD_TESTS`** : les jobs Windows ne compilent déjà que des
  cibles nommées (les ~120 tests ne sont jamais construits sous Windows) ; envelopper
  les ~120 blocs de tests de la CMake n'aurait réduit que la configuration, pour un
  risque de régression non nul.
- **Runner auto-hébergé** (Q9) et **découpage d'`engine_core`** (Q10) : refusés.

## 6. Mesurer

Comparer dans l'onglet Actions la durée d'un run avant / après ; les étapes
« Build » affichent les statistiques ccache / sccache (taux de réussite du cache).
