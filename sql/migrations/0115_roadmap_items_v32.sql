-- Migration 0115 — Roadmap items v32 : images dans les actualités
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé.
--  - Jusqu'à 4 images par actualité, en vignettes sur le portail et dans le launcher.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Des images dans les actualités';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Des images dans les actualités' AS title,
         'Les actualités de l''équipe peuvent montrer jusqu''à quatre images, en vignettes sur le portail et dans le launcher ; un clic les affiche en grand.' AS description,
         'completed' AS status, 'portail' AS category, 93 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
