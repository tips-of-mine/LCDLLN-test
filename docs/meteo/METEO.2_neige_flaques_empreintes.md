# METEO.2 — Neige au sol, flaques, empreintes et respiration

01/01/2027, après la séance de jeu du même jour (`claude/playtest.md`, MET-01 à MET-11, FX-06).
Complète `METEO.1_meteo_du_monde.md`. Effet **visuel uniquement**, côté client.

## Ce que voit le joueur

- **Neige** : des plaques, puis sol, toits, arbres et herbes blancs en 100 s environ ; fonte en
  4 min, trois fois plus vite sous la pluie. Au-dessus de la limite de neige, toute averse blanchit
  la montagne. Rien sous un toit, dans une salle close, ni sur les personnages et les animaux.
- **Empreintes** : chaque joueur, PNJ et animal à moins de 30 m laisse ses pas dans la neige. Elles
  durent **25 s** (effacement sur les 10 dernières).
- **Respiration** : buée toutes les 3 s environ, joueurs, PNJ et animaux, tant qu'il neige.
- **Pluie** : flaques qui s'étendent avec l'averse, reflètent le décor et rétrécissent en séchant.
- **Orage** : ciel gris sombre, ombres presque effacées, éclairs visibles en plein jour.
- **Nuit** : pluie et neige visibles, ciel couvert (ni lune ni étoiles).
- **Brouillard et sable** : portée de vue de 50 m et 42 m à pleine force (avant : 90 m et 70 m).

## Comment

| Élément | Fichier |
|---|---|
| Manteau de neige (accumulation, fonte) | `render/WeatherSystem` (`SnowCoverAll`, `SnowCoverHigh`) |
| Empreintes, rangées par case d'un mètre | `render/SnowTracks` |
| Neige, flaques, ciel couvert | `lighting.frag` (binding 13, tampon de stockage `WeatherGround`) |
| Reflets des flaques, sol mouillé | `ssr.frag` |
| Respiration | effet `breath` de `particles/combat_fx.json` |
| Ciel couvert, soleil caché, empreintes et souffle des entités | `app/EngineWeather.cpp` |

- **Alpha de la scène** : `lighting.frag` y écrit ce que `ssr.frag` doit savoir. Entre 0 et 1,
  exposition à la pluie ; entre 1 et 2, flaque ; négatif, neige. Sans météo : 1, comme avant.
- **Abri** : la grille de METEO.1 (64 × 64 m) sert aussi à la neige et aux flaques. Au-delà de 32 m
  de la caméra, tout est considéré dehors.

## Corrections

- **Saccades** : la grille des abris se recalculait d'un bloc toutes les 2 s, ou tous les 4 m. Le
  calcul avance maintenant par morceaux de 0,4 ms au plus par image. Le journal du client note les
  images longues : `[Perf] saccade : … (meteo … ms)`.
- **Couleurs fluo** : le reflet mouillé (gris) remplaçait le reflet sec (bleu) couleur par couleur,
  ce qui ôtait du bleu et ajoutait du rouge et du vert. La correction garde maintenant la teinte.
- **Étincelles** : à 60 % de la hauteur de la cible, et non plus à une hauteur fixe.
- `/setweather` affiche le nom accentué du climat (champ `label`).

## Vérifié, et limites

- Tests : `snow_tracks`, `weather_system`, `weather_shelter`, `particle_system`, `natural_rendering`.
- Éclairage, reflets et précipitations dessinés hors écran sur une scène d'essai (GPU logiciel,
  validation Vulkan sans erreur). **Pas encore vu dans le jeu complet.**
- Les empreintes sont propres à chaque client. Suivre quelqu'un à la trace pour une mission
  demandera des traces tenues par le serveur.
- La neige n'a pas d'épaisseur : le relief du sol ne change pas.
- Depuis un désert, une plaine enneigée voisine perd sa neige en même temps que le joueur y entre.

## Déploiement

**Master (migration 0163, roadmap) + shard (nom des climats) + client.** Monde inchangé.
