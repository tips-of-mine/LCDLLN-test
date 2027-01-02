-- Migration 0164 — Roadmap items v75 : METEO.3, CMB-09 / CMB-10, QST-20 (livrés).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('Brumes du matin et lacs de forêt', 'Frapper un innocent a un prix', 'Des quêtes confiées l''une après l''autre');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Brumes du matin et lacs de forêt' AS title,
         'Trois brouillards différents : une brume au ras du sol à l''aube, des nappes qui dérivent, un brouillard épais. Au lever du jour, une fine brume monte des lacs entourés d''arbres.' AS description,
         'completed' AS status, 'monde' AS category, 209 AS display_order
  UNION ALL
  SELECT 'Frapper un innocent a un prix',
         'Habitants, marchands et poules peuvent être frappés. Ils demandent d''abord d''arrêter, puis s''enfuient. Si l''un d''eux meurt, les gardes s''en prennent au coupable.',
         'completed', 'gameplay', 210
  UNION ALL
  SELECT 'Des quêtes confiées l''une après l''autre',
         'Chaque personnage confie ses quêtes dans l''ordre : la suivante s''ouvre quand la précédente est rendue. Celles qui attendent restent visibles en gris.',
         'completed', 'gameplay', 211
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
