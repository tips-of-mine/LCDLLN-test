# Icônes des exécutables — provenance et licence

## [DÉCISION] (29/11/2026) — icônes du jeu et du launcher générées par IA

Le propriétaire du projet a validé une exception à la règle « textures créées ou CC0 » :
les icônes de `lcdlln.exe` et de `lcdlln_launcher.exe` sont des images générées par IA
(Stable Diffusion XL), retenues telles quelles, sans retouche. L'exception vaut pour ces
deux icônes uniquement.

| Fichier | Exécutable | Visuel | Source 1024 px |
|---|---|---|---|
| `lcdlln_client.ico`, `app/icon.ico`, `app/icon_*.png` | `lcdlln.exe` | Démon ailé à contre-jour devant un halo, sur un pinacle | `sources/lcdlln_client_1024.png` |
| `lcdlln_launcher.ico` | `lcdlln_launcher.exe` | Sceau-médaillon de grimoire (cuir violet, bronze, gemme) | `sources/lcdlln_launcher_1024.png` |
| `lcdlln_world_editor.ico` | `lcdlln_world_editor.exe` | Grille et cadre (dessin vectoriel) | générée par `tools/gen_exe_icons.ps1` |

## Génération

- Modèle : `sd_xl_base_1.0` (Stability AI), licence **CreativeML Open RAIL++-M** —
  https://huggingface.co/stabilityai/stable-diffusion-xl-base-1.0/blob/main/LICENSE.md
  (l'usage, y compris commercial, des images produites est permis, sous réserve des
  restrictions d'usage de la licence).
- Outil : ComfyUI 0.46.2, 1024 × 1024, 30 pas, CFG 7, échantillonneur `dpmpp_2m`, planificateur `karras`.
- Aucune planche, aucun scan ni aucun nom d'auteur de la BD n'a servi d'entrée.
- Prompt négatif commun : `text, letters, words, runes text, watermark, logo, signature, frame,
  border, blurry, low poly, cartoon, anime, monochrome, neon, oversaturated, sci-fi, photo,
  cluttered, multiple objects, candles, full moon, yellow moon`.
- Suffixe commun du prompt : `digital painting, fantasy game app icon, centered single subject,
  bold simple silhouette, readable at small size, uncluttered background, dark fantasy but not
  gloomy, natural muted colors, painterly realistic`.

| Icône | Seed | Prompt (avant le suffixe commun) |
|---|---|---|
| Jeu | 7165 | `silhouette of a winged demon with curved horns perched on a gothic spire, wings spread wide, in front of a total solar eclipse: black disc surrounded by a bright golden corona ring, twilight indigo and amber sky` |
| Launcher | 7139 | `ancient closed grimoire seen from the front, slightly tilted, thick dark leather cover with bronze corner guards and iron clasps, large glowing violet runic seal in the center of the cover, soft violet glow, warm amber rim light, plain dark indigo background, seal shaped like a crescent moon` |

Le rendu peut varier selon la version de ComfyUI et le GPU : les sources 1024 px versionnées
font foi. Leurs métadonnées ComfyUI ont été retirées.

## Régénérer les .ico depuis les sources

Tailles embarquées : 16, 32, 48, 64 et 256 px (réduction Lanczos depuis la source 1024 px).
Ne pas lancer `tools/gen_exe_icons.ps1` pour ces deux icônes : il ne produit plus que celle
de l'éditeur.
