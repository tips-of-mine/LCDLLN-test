-- Migration 0152 — Roadmap items v64 : corrections du playtest du 19/12/2026 (livré).
-- Sangliers en groupes autour des villes de départ humaines, titres des personnages sur une
-- seconde ligne, eau des fontaines plus visible, feux du camp de l'Oracle visibles de loin.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Hardes de sangliers autour des villes de départ', 'Titres des personnages sous leur nom',
--   'Fontaines et feux de camp plus visibles');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Hardes de sangliers autour des villes de départ' AS title,
         'Deux ou trois hardes de huit à douze sangliers se partagent un même coin de campagne près des villes de départ humaines, et reviennent vite : de quoi chasser à plusieurs sans attendre.' AS description,
         'completed' AS status, 'monde' AS category, 167 AS display_order
  UNION ALL
  SELECT 'Titres des personnages sous leur nom',
         'Le titre d''un personnage (capitaine, doyen, garde…) s''affiche désormais sur une seconde ligne, sous son nom.',
         'completed', 'ui', 168
  UNION ALL
  SELECT 'Fontaines et feux de camp plus visibles',
         'L''eau des fontaines se distingue mieux, et les feux du camp de l''Oracle se voient de loin la nuit.',
         'completed', 'graphismes', 169
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
