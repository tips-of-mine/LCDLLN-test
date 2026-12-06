-- Migration 0122 — Roadmap items v37 : vortex de portail (entrées de quête et de raid)
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Vortex des portails de quête et de raid';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Vortex des portails de quête et de raid' AS title,
         'Un tourbillon lumineux tourne devant chaque entrée de quête ou de raid : bleu pour une quête, violet pour un raid. Il brille quand vous remplissez les conditions pour entrer et reste terne sinon. Le même vortex marque la sortie, à l''intérieur, si vous repartez sans avoir terminé.' AS description,
         'completed' AS status, 'gameplay' AS category, 100 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
