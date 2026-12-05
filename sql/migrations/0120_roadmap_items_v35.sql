-- Migration 0120 — Roadmap items v35 : salles de quête accessibles sans nombre minimal de joueurs
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Salles de quête ouvertes à tous';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Salles de quête ouvertes à tous' AS title,
         'Une salle de quête s''ouvre dès que vous avez la quête et ses conditions remplies, seul ou en groupe : le nombre de joueurs n''est plus jamais exigé. La salle des Échos de l''Oracle en profite la première.' AS description,
         'completed' AS status, 'gameplay' AS category, 98 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
