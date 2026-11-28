-- Migration 0108 — Roadmap items v27 : launcher, mises à jour automatiques, journal des versions
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé.
-- Le launcher est livré mais n'est actif qu'une fois la clé de signature des canaux
-- installée (docs/LAUNCHER.md §Mise en service) : statut « en cours ».
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('Un launcher pour installer et mettre à jour le jeu',
--   'Le journal des versions');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Un launcher pour installer et mettre à jour le jeu' AS title,
         'Un petit programme, téléchargeable depuis le portail, installe le jeu puis le tient à jour tout seul : il ne télécharge que les fichiers qui ont changé depuis la dernière version, vérifie chacun d''eux, reprend un téléchargement interrompu et peut réparer une installation abîmée. Il affiche les dernières nouveautés et l''état du serveur (en ligne, hors ligne, maintenance), et se met à jour lui-même avant le jeu.' AS description,
         'in_progress' AS status, 'infrastructure' AS category, 88 AS display_order
  UNION ALL
  SELECT 'Le journal des versions',
         'Chaque version du jeu porte un numéro automatique « année.mois.mise à jour.correction ». Toutes les modifications publiées sont listées mois par mois dans le journal de la roadmap, et les cinq dernières nouveautés apparaissent sur l''accueil du portail et dans le launcher.',
         'completed', 'portail', 89
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
