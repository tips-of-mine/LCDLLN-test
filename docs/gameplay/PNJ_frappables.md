# PNJ et poules frappables, quêtes une par une (02/01/2027)

## PNJ paisibles (CMB-09, CMB-10)

1. Les deux premiers coups : le PNJ s'arrête, se tourne vers le joueur et lui demande d'arrêter.
2. Au troisième coup, ou sous la moitié de sa vie : il appelle à l'aide et s'enfuit 9 s **vers le
   garde le plus proche**. Les gardes à moins de 110 m (4 au plus) accourent, s'arrêtent à 3,5 m et
   menacent pendant 20 s.
3. Au cinquième coup, ou s'il meurt : les gardes attaquent. Ils abandonnent à 150 m de leur poste.
4. Il revient après **`server.npc.respawn_seconds`** (30 par défaut).

Un garde frappé riposte aussitôt. Ni butin ni expérience. Les sorts de zone n'atteignent pas les
passants. Le premier clic sur un PNJ paisible le cible seulement, le second frappe. Sans coup pendant
25 s, il se calme et se soigne.

## Poules (CMB-11)

Une poule tuée donne un **poulet cru** (objet 6008). Près d'un feu allumé (chaudron de la place, brasero
la nuit, bûcher), à 3,5 m, la touche E le cuit en 4 s : **poulet rôti** (6009), à placer dans la ceinture,
20 % des points de vie. Cuire ne demande aucun métier (recette `roast_chicken`, « métier » `cooking`).

Les poules ont un propriétaire : l'habitant le plus proche, s'il y en a un à moins de 60 m.

| Poule tuée | Réaction |
|---|---|
| 1re | il râle |
| 2e (choix du propriétaire du jeu) | « Au voleur ! » : les gardes accourent et menacent |
| 3e et suivantes | les gardes attaquent |

Les vols sont oubliés après 10 minutes sans nouveau vol. Sans témoin, personne ne réagit.

**Limite** : la présence du feu est vérifiée par le client, le shard ne connaît pas encore les feux du
décor. Un client modifié ne gagnerait que de pouvoir cuire partout.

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
