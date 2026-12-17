-- Migration 0147 — Roadmap items v59 : corrections du 17/12/2026 (soir, livré).
-- Titre du jeu de nouveau dans sa police d'origine ; fumée du puits de l'Oracle rendue comme
-- une vraie fumée (cœur dense, bords transparents) au lieu de tubes blancs.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé ;
-- mise à jour gardée par l'ancienne description pour ne pas écraser une modification faite
-- depuis /admin/roadmap.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Titre du jeu dans sa police d''origine';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Titre du jeu dans sa police d''origine' AS title,
         'Le titre « Les Chroniques de la Lune Noire » des écrans de connexion retrouve sa police gothique d''origine ; le reste de l''interface garde la nouvelle police.' AS description,
         'completed' AS status, 'ui' AS category, 144 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

UPDATE roadmap_items
SET description = 'Une fumée douce monte du grand trou au centre du dais, dans la salle de l''Oracle : dense au cœur, elle se fond dans l''air sur ses bords.'
WHERE title = 'Fumée du puits de l''Oracle'
  AND description = 'Une fumée translucide monte du grand trou au centre du dais, dans la salle de l''Oracle.';

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
