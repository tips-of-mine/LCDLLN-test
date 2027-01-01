-- Migration 0163 — Roadmap items v74 : METEO.2 (livré). Neige au sol, empreintes, respiration,
-- flaques et orages sombres.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('Le monde sous la neige', 'Flaques et ciels d''orage');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Le monde sous la neige' AS title,
         'La neige tient au sol, sur les toits et dans les arbres : des plaques d''abord, puis tout le décor. Chacun y laisse ses empreintes quelques secondes, et le souffle des vivants se voit dans le froid.' AS description,
         'completed' AS status, 'monde' AS category, 207 AS display_order
  UNION ALL
  SELECT 'Flaques et ciels d''orage',
         'Sous la pluie, des flaques se forment et reflètent le décor. L''orage assombrit vraiment le ciel, le brouillard et les tempêtes de sable bouchent la vue, et la pluie se voit aussi la nuit.',
         'completed', 'monde', 208
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
