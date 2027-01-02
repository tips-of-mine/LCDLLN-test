# METEO.3 — Brouillards, brume des lacs, flaques et ciel d'orage (02/01/2027)

## Ce que voit le joueur

- **Brume du matin** (5 h à 9 h) : basse, au ras du sol, ciel dégagé au-dessus. Elle apparaît quand
  le temps est au brouillard, et environ un matin de beau temps sur deux (plus légère).
- **Nappes** : hors du matin, un brouillard faible ou moyen forme des bancs séparés par de l'air
  clair, qui dérivent avec le vent.
- **Brouillard épais** : hors du matin, intensité de 72 % et plus. Irrégulier, portée de vue courte.
- **Lacs de forêt** : de 5 h à 8 h environ (7 minutes réelles), une nappe de brume se lève sur l'eau.
  Seulement si le lac est en forêt ET entouré d'arbres ; au printemps, en automne et tant que le jeu
  n'a pas de saisons ; ni sous la pluie ou la neige, ni par vent fort.
- Le personnage suivi n'est plus grisé (rien à moins de 5 à 7 m de la caméra).
- Les flaques apparaissent enfin en jeu ; le ciel d'orage de nuit est gris sombre, plus bleu vif.

## Essais en jeu

| But | Commandes |
|---|---|
| Brume du matin | `/settime 06:30` puis `/setweather brouillard 80 20` |
| Nappes | `/settime 14:00` puis `/setweather brouillard 50 20` |
| Brouillard épais | `/settime 14:00` puis `/setweather brouillard 100 20` |
| Lac de forêt | `/settime 06:30`, temps clair, au bord d'un lac en forêt |

## Technique

- Type de brouillard : `FogTypeFor(heure, intensité)` dans `WeatherSystem`. Les deux valeurs viennent
  du serveur : même brouillard pour tous les joueurs d'une région, sans changer le protocole.
- `lighting.frag`, `GroundMist` : marche en 9 pas, seulement s'il y a de la brume. Paramètres dans
  l'en-tête « météo au sol » (128 octets, `SnowTracks.h`).
- Lacs : `IsForestLake` sonde le tour en 24 points (3/4 en biome de forêt, 2/3 avec un arbre à 15 m).
  Le lac retenu (le plus proche, à moins de 150 m) est décrit par son centre et 32 distances de rive.
- **METEO.4** (02/01/2027) — `weather_fx.frag`, mode 5 : voile plein écran dessiné après l'eau, seulement
  s'il y a un lac embrumé ou du sable. Il remplace les volutes en particules, qui se voyaient comme
  des boules. Brume du lac : 16 pas dans la couche d'air de 5 m au-dessus de l'eau.
- **Flaques (MET-02)** : `terrain.frag` ajoutait la normale de détail au relief sans la passer dans le
  repère du monde ; un sol plat était éclairé comme penché à 45°, et les flaques exigent un sol plat.
  `triplanarNormal` corrige cela. Conséquence : l'éclairage du sol change légèrement partout.
- **Ciel d'orage (MET-13)** : `clouds.frag` éclairait les nuages de nuit d'un bleu fixe.

## Tempête de sable (METEO.4)

Demande du 02/01/2027 : « on aurait dit de la pluie ». Les grains étaient des traits de 10 à 28 cm.

- Grains ronds qui tourbillonnent, 16 000 au lieu de 9 000.
- Rideaux de poussière de plusieurs mètres, poussés par le vent (14 pas, 110 m).
- Filets de sable qui courent sur le sol, jusqu'à 48 m.
- Le sens du vent est figé au début de la tempête : sinon tout le motif pivoterait.
- Rien sous un toit ou une tente (carte des abris), ni dans une salle close comme celle de l'Oracle.
- Essai : `/tp 2000 0 1500` puis `/setweather sable 100 20`.

La zone claire autour du personnage (brouillard épais, sable) n'a plus de bord net (MET-14,
`lighting.frag`).

## Saccades (MET-01), deux causes

1. `TerrainCollider::QueryWater` parcourait tous les lacs et rivières du monde à chaque appel
   (environ 2 ms, et jusqu'à 47 ms par image sous la pluie). Boîtes englobantes par lac et par
   tronçon de 16 segments, refaites par `BindWater` à chaque changement de la scène d'eau.
2. Journal du 02/01/2027 : 550 secondes sur 1 036 avec saccades n'avaient aucun calcul de météo. La
   présentation rend des pas de 1 puis 31 ms alors que l'écran tourne à 60 images par seconde ; le
   lissage prenait chaque pas de 31 ms pour un vrai à-coup. Il porte maintenant sur 12 images, et un
   à-coup doit dépasser 60 ms (`render.dt_smoothing_frames`, 0 = brut).
   Le journal `[Perf] saccade` mesure désormais la durée réelle.
