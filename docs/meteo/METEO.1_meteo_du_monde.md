# METEO.1 — Météo du monde, vent, particules et lumière des salles closes

31/12/2026. Pluie, neige, orages, brouillard et tempêtes de sable, décidés par le
serveur et vus au même moment par tous les joueurs d'une région. Effet **visuel et
sonore uniquement** : ni le combat ni les déplacements ne changent.

## Qui décide du temps

Le shard, par **région** (`world_master.json`). `WeatherSchedule` est une fonction
pure de (région, heure réelle, saison) : rien à sauvegarder, un redémarrage ou deux
shards donnent le même temps.

- Le temps est découpé en créneaux de 50 min, décalés d'une région à l'autre. Un
  créneau contient au plus un épisode de 10 à 20 min : environ **70 % de beau temps**.
- `game/data/weather/weather_climates.json` : six climats (tempéré, forêt, montagne,
  froid, marais, aride), poids de chaque temps, vent, et région → climat. Une région
  absente du fichier prend `default_climate`.
- **Neige** : la pluie devient neige au-dessus d'une altitude (`snow_line_m`), par
  climat et par saison. Sans saison (`neutral`, réglage livré) : montagnes et pays
  froids seulement. En hiver : presque partout.
- **Déserts** (01/01/2027) : ni pluie, ni orage, ni neige, en aucune saison. Deux règles :
  les régions au climat `aride` n'ont que des tempêtes de sable ; ailleurs, le client
  n'affiche aucune précipitation quand le joueur est sur un biome de désert ou de terre
  aride (blocs de 250 m de `audio.biome_grid`), car de nombreux déserts débordent sur des
  régions tempérées (baronnie de Moork, Via Magna…). Fondu de 30 s en franchissant la
  limite, immédiat après une téléportation. `/setweather` n'y change rien.
- Pas de météo sur la Lune, dans les Enfers ni dans la zone historique.

Message `WeatherUpdate` (116, canal fiable, 8 octets) : envoyé à l'entrée en jeu, puis
seulement quand le temps de la région change (contrôle toutes les 2 s).

### Réglages du shard (`game.weather.*`, tous facultatifs)

| Clé | Défaut | Rôle |
|---|---|---|
| `slot_min` | 50 | durée d'un créneau (min) |
| `episode_min_min`, `episode_max_min` | 10, 20 | durée d'un épisode (min) |
| `season` | `neutral` | `neutral`, `spring`, `summer`, `autumn`, `winter` ou `cycle` |
| `days_per_season` | 28 | jours **du monde** par saison (avec `cycle`) |

### Commandes (maître de jeu)

- `/setweather` : temps, vent, climat et saison de la région où l'on se trouve.
- `/setweather pluie 90 20` : pluie à 90 % pendant 20 min (`clair`, `pluie`, `orage`,
  `neige`, `brouillard`, `sable`) ; `/setweather auto` rend la main au calendrier.
- `/setseason hiver` : saison du shard jusqu'au redémarrage ; `/setseason cycle`.

## Côté client

| Élément | Fichier |
|---|---|
| Fondus, sol mouillé, vent, éclairs | `render/WeatherSystem` |
| Abri : hauteur du sol, de l'eau ou du toit par case d'un mètre (64 × 64 m) | `render/WeatherShelter` |
| Dessin des gouttes, flocons, sable, éclaboussures et particules de combat | `render/WeatherFxPass`, `weather_fx.vert/.frag` |
| Particules des coups et des sorts (réserve fixe de 1 024) | `render/ParticleSystem`, `particles/combat_fx.json`, `CombatFxRules.h` |
| Assemblage dans le moteur | `app/EngineWeather.cpp` |

- La position de chaque goutte est calculée par la carte graphique, dans une boîte qui
  suit la caméra : aucune simulation côté processeur.
- Une goutte sous un toit, une tente, une voûte ou l'eau n'est pas dessinée. Le son de
  la pluie et du vent est étouffé quand le joueur est à l'abri.
- Les gouttes écrivent leur propre mouvement (`FxVelocity`), lu par l'anticrénelage
  temporel ; sinon il les effacerait.
- Le **vent** du serveur penche la pluie, agite étoffes, herbes et feuillages, et
  s'entend (`amb_wind`).
- Éclairs : un éclat doux, au plus un toutes les 12 s ; `render.weather.lightning` les coupe.

Réglages : `render.weather.enabled`, `.density` (0 à 2), `.lightning`,
`render.wind.cloth_strength`, `render.wind.foliage`, `render.combat_particles`.

## Lumière des salles closes (Oracle, Échos)

Une image HDRI du ciel n'éclaire pas une pièce sans ouverture. `InteriorProbe` calcule,
au centre de la salle, la lumière reçue des torches et des cristaux dans six directions ;
`lighting.frag` s'en sert pour l'ambiance et les reflets à la place de la lueur constante.
La sonde est **calculée à partir des lumières**, elle ne capture pas une image de la salle.

## Retiré

Les impostors octaédriques (M45.4/M45.5), jamais activés : les billboards `<mesh>_BB.gltf`
font déjà ce travail. `FXManager`, `ParticleBillboardPass` et `WeatherManager`, jamais branchés.

## Vérifié, et limites

- Tests : `weather_schedule`, `weather_system`, `weather_shelter`, `particle_system`,
  `interior_probe`, `cloth_wind`, `server_protocol`.
- `WeatherFxPass` dessinée hors écran sur une scène d'essai (GPU logiciel, couche de
  validation Vulkan) : aucune erreur, rien ne tombe sous l'auvent. **Le jeu complet n'a
  pas été vu à l'écran.**
- Neige au sol, flaques, empreintes et respiration : `METEO.2_neige_flaques_empreintes.md`.
- L'abri a une précision d'un mètre : au bord d'un toit, une goutte peut passer.

## Déploiement

**Master (migration 0161, catalogue des commandes) + shard + client**, ensemble. Monde
inchangé, rien à régénérer.
