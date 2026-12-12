-- Migration 0138 — Roadmap items v50 : cycle lunaire des huit portes de l'Oracle (livré) et
-- conditions lunaires des quêtes et des raids (décidé, chantier suivant).
-- Lore v1.0.156, docs/world/LORE_BD.md §16.82.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN
--   ('Les portes de l''Oracle suivent la lune', 'Quêtes et raids au rythme de la lune');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Les portes de l''Oracle suivent la lune' AS title,
         'Les huit grandes portes du rocher de l''Oracle ne portent plus toutes le même croissant : faites le tour du rocher et la lune grandit de porte en porte, de la nouvelle lune, toute noire, au nord jusqu''à la pleine lune au sud, puis décroît de l''autre côté.' AS description,
         'completed' AS status, 'monde' AS category, 118 AS display_order
  UNION ALL
  SELECT 'Quêtes et raids au rythme de la lune',
         'Bientôt, la phase de la lune comptera : la porte de l''Oracle qui correspond à la lune du moment brillera davantage, et certaines quêtes et certains raids ne s''ouvriront qu''à des phases précises.',
         'planned', 'monde', 119
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
