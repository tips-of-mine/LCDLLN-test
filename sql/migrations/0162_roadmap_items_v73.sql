-- Migration 0162 — Roadmap items v73 : METEO.1 (livré). Aucune pluie ni neige sur les déserts.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Des déserts toujours secs';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Des déserts toujours secs' AS title,
         'Ni pluie, ni orage, ni neige sur le sable, en aucune saison : dans les déserts, seules les tempêtes de sable viennent troubler le ciel.' AS description,
         'completed' AS status, 'monde' AS category, 206 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
