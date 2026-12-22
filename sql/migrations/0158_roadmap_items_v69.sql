-- Migration 0158 — Roadmap items v69 : retours du playtest du 22/12/2026 (livré). Feyhin Lokcthat
-- sur un plateau aux rues de maisons mitoyennes, autel du Mont des Neuf Pics, salle de l'Oracle où
-- l'œil s'habitue à la lumière, panneaux de direction en bois.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Feyhin Lokcthat sur son plateau', 'L''autel des Neuf Pics', 'Entrer dans la salle de l''Oracle',
--   'Des panneaux de direction en bois');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Feyhin Lokcthat sur son plateau' AS title,
         'Toute la cité des gladiateurs est posée sur un plateau aux bords abrupts : des rues de maisons serrées les unes contre les autres courent entre le colisée et la cathédrale, et l''eau coule de nouveau sous le long pont.' AS description,
         'completed' AS status, 'monde' AS category, 189 AS display_order
  UNION ALL
  SELECT 'L''autel des Neuf Pics',
         'Au cœur du Mont des Neuf Pics, un pic central se dresse au milieu de neuf massifs de basalte noir ; un escalier taillé dans la roche mène à l''autel et au monolithe des Grands Vents, tout en haut.',
         'completed', 'monde', 190
  UNION ALL
  SELECT 'Entrer dans la salle de l''Oracle',
         'Vue depuis le seuil, la salle de l''Oracle est plongée dans la pénombre ; en entrant, les yeux s''habituent peu à peu. La nuit, c''est l''inverse : la salle éclairée éblouit avant de s''adoucir.',
         'completed', 'graphismes', 191
  UNION ALL
  SELECT 'Des panneaux de direction en bois',
         'Les noms des destinations s''affichent sur de vraies planches de bois taillées en flèche, avec leurs clous et leurs lettres gravées.',
         'completed', 'ui', 192
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
