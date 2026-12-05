-- Migration 0121 — Roadmap items v36 : cristaux translucides (matériaux transmissifs)
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Cristaux translucides';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Cristaux translucides' AS title,
         'Les cristaux de l''Oracle laissent voir ce qui se trouve derrière eux, déformé et teinté de bleu, comme un vrai cristal. Le même rendu servira aux donjons, grottes et autres décors de cristal ou de glace.' AS description,
         'completed' AS status, 'graphics' AS category, 99 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
