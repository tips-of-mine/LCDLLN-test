-- Migration 0153 — Roadmap items v65 : corrections du playtest du 20/12/2026 (livré).
-- Localités éclairées la nuit, poteaux indicateurs lisibles, animaux qui chassent ou fuient en
-- groupe, poules dans les basses-cours, effet de soin des potions, mini-carte qui tourne avec
-- le personnage, mer et falaises de craie retravaillées.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Hameaux, villages et villes éclairés la nuit', 'Poteaux indicateurs lisibles',
--   'Animaux en groupe', 'Effet de soin des potions', 'Mini-carte orientée comme le personnage',
--   'Mer et falaises plus réalistes');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Hameaux, villages et villes éclairés la nuit' AS title,
         'La nuit, des torches brûlent à la porte des maisons, des braseros bordent les places, le feu crépite sous le chaudron des hameaux, et des torches balisent les chemins aux abords des localités.' AS description,
         'completed' AS status, 'monde' AS category, 170 AS display_order
  UNION ALL
  SELECT 'Poteaux indicateurs lisibles',
         'Chaque poteau indicateur porte une lanterne allumée la nuit ; en s''approchant, on lit le nom de la destination de chaque flèche et sa distance.',
         'completed', 'monde', 171
  UNION ALL
  SELECT 'Animaux en groupe',
         'Attaquez un sanglier ou un loup : ses congénères proches viennent l''aider, ou fuient avec lui si vous êtes bien plus fort qu''eux. Lapins et cerfs détalent. Et les poulaillers ont enfin leurs poules.',
         'completed', 'gameplay', 172
  UNION ALL
  SELECT 'Effet de soin des potions',
         'Boire une potion de soin fait monter un halo vert autour du personnage et affiche les points de vie rendus.',
         'completed', 'graphismes', 173
  UNION ALL
  SELECT 'Mini-carte orientée comme le personnage',
         'La mini-carte tourne avec votre regard : votre flèche reste pointée vers le haut, un repère « N » indique le nord.',
         'completed', 'ui', 174
  UNION ALL
  SELECT 'Mer et falaises plus réalistes',
         'La mer fonce avec la profondeur, ses vagues ne dessinent plus de rayures, l''horizon se détache du ciel et le soleil scintille sur la houle ; les falaises de craie ont leur grain, leurs strates et leurs lits de silex.',
         'completed', 'graphismes', 175
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
