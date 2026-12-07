-- Migration 0127 — Roadmap items v40 : s'asseoir sur les chaises, bancs et tabourets
-- (boîte à outils de construction de carte, demande du propriétaire du 06/12/2026).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'S''asseoir sur les sièges';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'S''asseoir sur les sièges' AS title,
         'Les chaises, bancs, tabourets et trônes du monde sont utilisables : approchez-vous d''une place libre et appuyez sur la touche d''interaction pour vous asseoir, déplacez-vous pour vous relever. Les autres joueurs vous voient assis, et voient désormais la bonne emote quand vous en lancez une.' AS description,
         'completed' AS status, 'gameplay' AS category, 103 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
