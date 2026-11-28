# Versions du jeu, titres de PR et journal

Règles entièrement automatiques (décisions du propriétaire du 28/11/2026). Mise en
œuvre : `tools/release/publish.py` (`next_version`, `is_important`,
`parse_commit_title`), lancé par `release-client.yml`.

## 1. Format `AAAA.MM.U.C`

| Partie | Signification |
|---|---|
| `AAAA` | Année de publication (heure de Paris) |
| `MM` | Mois sur deux chiffres (`01` … `12`) |
| `U` | Mises à jour importantes du mois (0, 1, 2 … 101 …) |
| `C` | Corrections et ajustements depuis la dernière mise à jour importante |

Règles, à chaque publication sur le canal test :

1. premier build du mois : `AAAA.MM.0.0` (les compteurs repartent de 0 chaque mois,
   comme le journal) ;
2. mise à jour importante : `U + 1`, `C = 0` ;
3. sinon : `C + 1`.

Exemple : `2026.11.0.3` → correction → `2026.11.0.4` → nouveau protocole →
`2026.11.1.0` → premier build de décembre → `2026.12.0.0`.

Le canal live reprend le numéro du build test promu (pas de nouveau numéro) : le
canal live peut donc sauter des numéros. Un entier interne `build` (1, 2, 3 …)
identifie chaque publication ; il est écrit dans `version.txt` et envoyé au Master.

La version du lore (`meta.version`, ex. `1.0.145`) est indépendante.

## 2. Mise à jour importante

Une publication est importante si l'un de ces critères est vrai depuis la version
précédente :

| Critère | Détection |
|---|---|
| Protocole réseau | `kProtocolVersion` (`src/shared/network/ServerProtocol.h`) modifié |
| Base de données | nouvelle migration dans `sql/migrations/` |
| Format binaire | une constante `k…Version = N` modifiée dans `src/shared/world`, `src/client/world`, `tools/zone_builder/lib`, `tools/world_gen/lib` |
| Lore | version mineure du lore modifiée (`1.0.x` → `1.1.0`) |
| Titre | un commit publié commence par `[MAJ]` |

Les raisons retenues sont inscrites dans le journal (`important_reasons`).

## 3. Titres de PR structurés

Le titre de la PR devient le message du commit fusionné : il alimente les notes de
version, le journal et les actualités du launcher. Format contrôlé par le workflow
`pr-title.yml` :

```
[MAJ] Domaine : description (lore vX.Y.Z)
```

- `[MAJ]` facultatif : force une mise à jour importante ;
- domaine pris dans la liste fermée ci-dessous (casse indifférente) ;
- description écrite pour un joueur quand le domaine est visible.

| Visibles des joueurs | Internes |
|---|---|
| Carte, Monde, Combat, Classes, Quêtes, PNJ, Interface, Son, Graphismes, Performance, Portail, Assets | Serveur, Client, Éditeur, Refacto, CI, Docs, Outils |

Les titres antérieurs à la règle sont classés « Divers ».

## 4. Journal des versions

Fichiers JSON de la release `journal` (écrits par la CI, lus par le portail et le
launcher) :

- `journal-AAAA-MM.json` : chaque version du mois et **toutes** ses modifications
  (internes comprises, avec le badge « interne ») : suivi global, page `/roadmap`
  (section « Journal de … », un onglet par mois) ;
- `journal-latest.json` : les 5 dernières modifications visibles par les joueurs,
  affichées sur l'accueil du portail et dans le launcher (même contenu) ;
- `journal-index.json` : mois disponibles.

La table `roadmap_items` (prévisions) reste alimentée par une migration dans chaque
PR visible (règle CLAUDE.md, décision du 28/11/2026) : le journal s'y ajoute, il ne
la remplace pas.
