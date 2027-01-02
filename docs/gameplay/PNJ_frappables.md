# PNJ et poules frappables, quêtes une par une (02/01/2027)

## PNJ paisibles (CMB-09, CMB-10)

1. Les deux premiers coups : le PNJ s'arrête, se tourne vers le joueur et lui demande d'arrêter.
2. Au troisième coup, ou sous la moitié de sa vie : il appelle à l'aide et s'enfuit 9 s.
3. S'il meurt : les gardes à moins de 45 m (4 au plus) attaquent le joueur. Ils abandonnent à 60 m.
4. Il revient après **`server.npc.respawn_seconds`** (30 par défaut).

Un garde frappé riposte aussitôt. Ni butin ni expérience. Les sorts de zone n'atteignent pas les
passants. Le premier clic sur un PNJ paisible le cible seulement, le second frappe. Sans coup pendant
25 s, il se calme et se soigne. Une poule tuée n'alerte personne.

| Clé du shard | Défaut | Rôle |
|---|---|---|
| `server.npc.respawn_seconds` | 30 | délai de retour (s), à augmenter quand le jeu avancera |
| `server.npc.guard_damage_share` | 0.07 | part des points de vie du joueur ôtée par un coup de garde |

Données (`creatures/archetypes.json`, bloc `behavior`) : `mortal`, `guard`. Habitants et marchands :
90 points de vie ; gardes : 300 (500 auparavant, sans effet puisqu'ils étaient intouchables).

**Limite** : les personnages fixes nommés (Marn, Ysmar Hautvent…) sont posés dans le décor du client,
le shard ne les connaît pas : ils restent intouchables. Les rendre vivants demande de régénérer le
monde ; prévu avec les panneaux des hors-la-loi.

Les gardes des villes-tours ne quittent pas leur palier (altitude réelle).

## Quêtes une par une (QST-20)

Règle valable pour **tous** les donneurs (`QuestRuntime::IsHeldByGiverQueue`, autorité du shard) :
une seule quête ouverte par PNJ, dans l'ordre de `quest_definitions.json`. Les suivantes restent
visibles en gris (« terminez d'abord la précédente ») et s'ouvrent quand la quête est rendue.

- Une quête impossible à prendre (niveau, faction, prérequis, échec définitif) ne retient pas la suite.
- Quêtes de groupe, de donjon, de raid, périodiques et d'évènement : hors de la file.
- Un joueur qui a déjà plusieurs quêtes du même PNJ les garde.
